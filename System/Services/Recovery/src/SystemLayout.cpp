// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "SystemLayout.h"

#include "RecoveryConfiguration.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <linux/btrfs.h>
#include <optional>
#include <sys/ioctl.h>
#include <unistd.h>
#include <utility>

namespace tilanux::recovery {
namespace {

constexpr char kMountInfoPath[] = "/proc/self/mountinfo";
constexpr char kSnapshotDirectory[] = "/timeshift-btrfs/snapshots/";

bool isDigits(std::string_view text)
{
    if (text.empty())
        return false;
    for (const char c : text) {
        if (c < '0' || c > '9')
            return false;
    }
    return true;
}

// mountinfo writes space, tab, newline and backslash in paths as \ooo.
std::optional<std::string> unescape(std::string_view field)
{
    std::string text;
    text.reserve(field.size());
    for (size_t i = 0; i < field.size(); ++i) {
        if (field[i] != '\\') {
            text.push_back(field[i]);
            continue;
        }
        if (i + 3 >= field.size())
            return std::nullopt;
        int value = 0;
        for (size_t digit = 1; digit <= 3; ++digit) {
            const char c = field[i + digit];
            if (c < '0' || c > '7')
                return std::nullopt;
            value = value * 8 + (c - '0');
        }
        if (value > 0xff)
            return std::nullopt;
        text.push_back(static_cast<char>(value));
        i += 3;
    }
    return text;
}

std::vector<std::string_view> splitFields(std::string_view line)
{
    std::vector<std::string_view> fields;
    while (!line.empty()) {
        const auto end = line.find(' ');
        fields.push_back(line.substr(0, end));
        if (end == std::string_view::npos)
            break;
        line.remove_prefix(end + 1);
    }
    return fields;
}

bool isDeviceNumber(std::string_view text)
{
    const auto colon = text.find(':');
    return colon != std::string_view::npos && isDigits(text.substr(0, colon)) && isDigits(text.substr(colon + 1));
}

// The mount a path resolves to: of several mounts on one point, the last
// one listed is on top.
const MountEntry* visibleMount(const std::vector<MountEntry>& mounts, std::string_view mountPoint)
{
    const MountEntry* visible = nullptr;
    for (const MountEntry& mount : mounts) {
        if (mount.mountPoint == mountPoint)
            visible = &mount;
    }
    return visible;
}

LayoutAssessment unsupported(RunningRoot root, std::string reason)
{
    return {LayoutSupport::Unsupported, std::move(reason), root};
}

std::string formatUuid(const unsigned char (&bytes)[BTRFS_FSID_SIZE])
{
    static_assert(BTRFS_FSID_SIZE == 16);
    char text[37];
    std::snprintf(text, sizeof(text),
                  "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                  bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5], bytes[6], bytes[7],
                  bytes[8], bytes[9], bytes[10], bytes[11], bytes[12], bytes[13], bytes[14], bytes[15]);
    return text;
}

// The Btrfs file system UUID (what blkid reports, and Timeshift selects its
// device by) of the file system holding the root directory.
Outcome<std::string> rootFileSystemUuid()
{
    const int fd = ::open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0)
        return Failure{std::string("cannot open the root directory: ") + std::strerror(errno)};
    btrfs_ioctl_fs_info_args info{};
    const int result = ::ioctl(fd, BTRFS_IOC_FS_INFO, &info);
    const int error = errno;
    ::close(fd);
    if (result != 0)
        return Failure{std::string("cannot read the root Btrfs file system's UUID: ") + std::strerror(error)};
    return formatUuid(info.fsid);
}

} // namespace

Outcome<std::vector<MountEntry>> parseMountInfo(std::string_view text)
{
    std::vector<MountEntry> mounts;
    size_t lineNumber = 0;
    while (!text.empty()) {
        const auto end = text.find('\n');
        const std::string_view line = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        ++lineNumber;
        if (line.empty())
            continue;
        const std::string where = "mountinfo line " + std::to_string(lineNumber);

        // id parent major:minor root mount-point options [optional...] - type source super-options
        const std::vector<std::string_view> fields = splitFields(line);
        size_t separator = 6;
        while (separator < fields.size() && fields[separator] != "-")
            ++separator;
        if (fields.size() < 10 || separator + 3 >= fields.size())
            return Failure{where + " is malformed"};
        if (!isDigits(fields[0]) || !isDigits(fields[1]) || !isDeviceNumber(fields[2]))
            return Failure{where + " is malformed"};

        auto root = unescape(fields[3]);
        auto mountPoint = unescape(fields[4]);
        auto source = unescape(fields[separator + 2]);
        if (!root || !mountPoint || !source || fields[separator + 1].empty())
            return Failure{where + " is malformed"};
        mounts.push_back(MountEntry{std::move(*root), std::move(*mountPoint),
                                    std::string(fields[separator + 1]), std::move(*source)});
    }
    return mounts;
}

LayoutAssessment assessLayout(const std::vector<MountEntry>& mounts)
{
    const MountEntry* root = visibleMount(mounts, "/");
    if (!root)
        return unsupported(RunningRoot::Other, "The root mount is not visible.");
    if (root->fileSystemType != "btrfs")
        return unsupported(RunningRoot::Other,
                           "The root file system is " + singleLine(root->fileSystemType) + ", not Btrfs.");
    if (root->root.find(kSnapshotDirectory) != std::string::npos)
        return unsupported(RunningRoot::TimeshiftSnapshot,
                           "The system is running from a Timeshift snapshot, not from the @ subvolume.");
    if (root->root == "/")
        return unsupported(RunningRoot::Other,
                           "The root file system is the top level of its Btrfs file system, not the @ subvolume.");
    if (root->root != "/@")
        return unsupported(RunningRoot::Other, "The root file system is the Btrfs subvolume "
                                                   + singleLine(root->root.substr(1)) + ", not @.");

    for (const char* separate : {"/boot", "/usr", "/var", "/opt"}) {
        if (visibleMount(mounts, separate))
            return unsupported(RunningRoot::AtSubvolume, std::string(separate)
                                                             + " is a separate mount, which a snapshot of @ would "
                                                               "not contain.");
    }

    const MountEntry* home = visibleMount(mounts, "/home");
    const bool homeInsideRoot = !home
        || (home->fileSystemType == "btrfs" && home->source == root->source
            && (home->root == "/@" || home->root.starts_with("/@/")));
    if (homeInsideRoot)
        return unsupported(RunningRoot::AtSubvolume,
                           "/home is part of @, so restoring a snapshot would also roll back the home directories.");

    return {LayoutSupport::Supported, "The root file system is the Btrfs subvolume @, and /home is outside it.",
            RunningRoot::AtSubvolume};
}

Outcome<SystemLayout> inspectSystemLayout()
{
    std::ifstream in(kMountInfoPath, std::ios::binary);
    if (!in)
        return Failure{std::string("cannot read ") + kMountInfoPath + " (is /proc mounted?)"};
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad())
        return Failure{std::string("cannot read ") + kMountInfoPath};
    auto mounts = parseMountInfo(text);
    if (!mounts)
        return Failure{std::string(kMountInfoPath) + ": " + mounts.error()};

    SystemLayout layout;
    layout.assessment = assessLayout(mounts.value());
    if (layout.assessment.support == LayoutSupport::Supported) {
        auto uuid = rootFileSystemUuid();
        if (!uuid)
            return Failure{uuid.error()};
        layout.rootFileSystemUuid = std::move(uuid).value();
    }
    return layout;
}

} // namespace tilanux::recovery
