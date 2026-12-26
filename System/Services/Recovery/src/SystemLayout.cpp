// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "SystemLayout.h"

#include "BtrfsFileSystem.h"
#include "RecoveryConfiguration.h"
#include "Timeshift.h"

#include <fstream>
#include <iterator>
#include <optional>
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

LayoutAssessment unsupported(RunningRoot root, std::string reason, std::string bootedSnapshot = {})
{
    return {LayoutSupport::Unsupported, std::move(reason), root, std::move(bootedSnapshot)};
}

// The name of the Timeshift snapshot whose @ the root mount `root` (its
// mountinfo root, "/timeshift-btrfs/snapshots/<name>/@") is; empty for any
// other path.
std::string timeshiftSnapshotName(std::string_view root)
{
    constexpr std::string_view prefix = "/timeshift-btrfs/snapshots/";
    constexpr std::string_view suffix = "/@";
    if (!root.starts_with(prefix) || !root.ends_with(suffix) || root.size() < prefix.size() + suffix.size())
        return {};
    const std::string_view name = root.substr(prefix.size(), root.size() - prefix.size() - suffix.size());
    return isSnapshotName(name) ? std::string(name) : std::string();
}

bool within(std::string_view path, std::string_view directory)
{
    return path == directory || (path.starts_with(directory) && path.size() > directory.size()
                                 && path[directory.size()] == '/');
}

// Why a snapshot of the running root, whose mount is `root`, would not be
// the whole system and nothing more; none when it would.
std::optional<std::string> wholeSystemObstacle(const std::vector<MountEntry>& mounts, const MountEntry& root)
{
    for (const char* separate : {"/boot", "/usr", "/var", "/opt"}) {
        if (visibleMount(mounts, separate))
            return std::string(separate) + " is a separate mount, which a snapshot of @ would not contain.";
    }

    // Inside @, which a restoration replaces, or inside the running root.
    const MountEntry* home = visibleMount(mounts, "/home");
    const bool homeInsideRoot = !home
        || (home->fileSystemType == "btrfs" && home->source == root.source
            && (within(home->root, "/@") || within(home->root, root.root)));
    if (homeInsideRoot)
        return std::string("/home is part of @, so restoring a snapshot would also roll back the home directories.");
    return std::nullopt;
}

using Assessor = LayoutAssessment (*)(const std::vector<MountEntry>&);

Outcome<SystemLayout> inspect(Assessor assess)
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
    layout.assessment = assess(mounts.value());
    if (layout.assessment.support == LayoutSupport::Supported) {
        auto uuid = fileSystemUuid("/");
        if (!uuid)
            return Failure{"cannot read the root Btrfs file system's UUID: " + uuid.error()};
        layout.rootFileSystemUuid = std::move(uuid).value();
        // Supported means a visible Btrfs root.
        layout.rootDevice = visibleMount(mounts.value(), "/")->source;
    }
    layout.mounts = std::move(mounts).value();
    return layout;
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
                           "The system is running from a Timeshift snapshot, not from the @ subvolume.",
                           timeshiftSnapshotName(root->root));
    if (root->root == "/")
        return unsupported(RunningRoot::Other,
                           "The root file system is the top level of its Btrfs file system, not the @ subvolume.");
    if (root->root != "/@")
        return unsupported(RunningRoot::Other, "The root file system is the Btrfs subvolume "
                                                   + singleLine(root->root.substr(1)) + ", not @.");

    if (auto obstacle = wholeSystemObstacle(mounts, *root))
        return unsupported(RunningRoot::AtSubvolume, std::move(*obstacle));

    return {LayoutSupport::Supported, "The root file system is the Btrfs subvolume @, and /home is outside it.",
            RunningRoot::AtSubvolume, {}};
}

LayoutAssessment assessRestorationLayout(const std::vector<MountEntry>& mounts)
{
    LayoutAssessment assessment = assessLayout(mounts);
    if (assessment.root != RunningRoot::TimeshiftSnapshot)
        return assessment;
    // A Timeshift snapshot's root mount is a visible Btrfs mount.
    const MountEntry& root = *visibleMount(mounts, "/");
    if (assessment.bootedSnapshot.empty())
        return unsupported(RunningRoot::TimeshiftSnapshot,
                           "The system is running from the Btrfs subvolume " + singleLine(root.root.substr(1))
                               + ", which is not the @ of a snapshot Timeshift names.");
    if (auto obstacle = wholeSystemObstacle(mounts, root))
        return unsupported(RunningRoot::TimeshiftSnapshot, std::move(*obstacle), assessment.bootedSnapshot);
    return {LayoutSupport::Supported,
            "The system is running from the Timeshift snapshot " + assessment.bootedSnapshot
                + " of the Btrfs root file system, and /home is outside @.",
            RunningRoot::TimeshiftSnapshot, assessment.bootedSnapshot};
}

const MountEntry* visibleMount(const std::vector<MountEntry>& mounts, std::string_view mountPoint)
{
    const MountEntry* visible = nullptr;
    for (const MountEntry& mount : mounts) {
        if (mount.mountPoint == mountPoint)
            visible = &mount;
    }
    return visible;
}

Outcome<SystemLayout> inspectSystemLayout()
{
    return inspect(&assessLayout);
}

Outcome<SystemLayout> inspectRestorationLayout()
{
    return inspect(&assessRestorationLayout);
}

} // namespace tilanux::recovery
