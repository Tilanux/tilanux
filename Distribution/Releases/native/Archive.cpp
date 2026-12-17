// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Release.h"

#include <archive.h>
#include <archive_entry.h>
#include <fcntl.h>
#include <locale.h>
#include <unordered_map>

namespace tilanux::installation {
namespace {
// PAX pathnames and link names are UTF-8. Keep conversion local to the
// archive worker, including in a minimal Recovery with the C locale.
class ArchiveLocale {
public:
    ArchiveLocale()
    {
        require(locale && previous, "UTF-8 archive locale unavailable");
    }
    ~ArchiveLocale()
    {
        uselocale(previous);
        freelocale(locale);
    }
    ArchiveLocale(const ArchiveLocale &) = delete;
    ArchiveLocale &operator=(const ArchiveLocale &) = delete;
private:
    locale_t locale = newlocale(LC_CTYPE_MASK, "C.UTF-8", nullptr);
    locale_t previous = locale ? uselocale(locale) : nullptr;
};

std::string relativeName(const char *raw)
{
    require(raw && *raw, "Missing archive path");
    std::string name(raw);
    require(name.size() < 4096 && name.starts_with("./"), "Absolute or unqualified archive path");
    if (name == "./")
        return ".";
    name.erase(0, 2);
    if (name.ends_with('/'))
        name.pop_back();
    const Path path(name);
    require(!name.empty() && path.is_relative() && path.generic_string() == name, "Archive path escape");
    for (const auto &item : path)
        require(item != "." && item != ".." && !item.empty(), "Archive path traversal");
    for (auto separate : {"dev/", "proc/", "sys/", "run/", "home/", "boot/efi/", "var/lib/tilanux-recovery/"})
        require(!name.starts_with(separate), "Archive crosses a separate mount");
    return name;
}
} // namespace

void systemArchive(const Release &release, const Path &source, const Path &root, std::stop_token cancel)
{
    const Handle file(source / "system.tar.zst", O_RDONLY);
    const auto &artifact = release["system.tar.zst"];
    if (!root.empty()) {
        require(digest(file.fd, artifact.size, cancel) == artifact.hash, "System changed before extraction");
        require(fs::canonical(root) == root && fs::is_empty(root / "lost+found")
                && std::distance(fs::directory_iterator(root), fs::directory_iterator{}) == 1,
                "Extraction requires a new System volume");
        // Only this already verified descriptor is inherited as tar's stdin.
        run({"/usr/bin/tar", "--restrict", "--extract", "--zstd", "--numeric-owner", "--same-owner",
             "--same-permissions", "--acls", "--xattrs", "--xattrs-include=*", "--delay-directory-restore",
             "-C", root, "-f", "-"}, MiB, file.fd);
        return;
    }
    ArchiveLocale locale;
    std::unique_ptr<archive, decltype(&archive_read_free)> archive(archive_read_new(), archive_read_free);
    auto *reader = archive.get();
    require(reader && archive_read_support_filter_zstd(reader) == ARCHIVE_OK
            && archive_read_support_format_tar(reader) == ARCHIVE_OK
            && archive_read_open_fd(reader, file.fd, 128 * 1024) == ARCHIVE_OK
            && archive_filter_code(reader, 0) == ARCHIVE_FILTER_ZSTD, "Invalid System archive");

    std::unordered_map<std::string, mode_t> entries;
    uint64_t remaining = release.measurements.expandedSystem + GiB;
    archive_entry *entry = nullptr;
    int rc;
    while ((rc = archive_read_next_header(reader, &entry)) == ARCHIVE_OK) {
        require(!cancel.stop_requested(), "Cancelled before installation");
        const auto path = relativeName(archive_entry_pathname(entry));
        auto type = archive_entry_filetype(entry);
        if (const auto link = archive_entry_hardlink(entry)) {
            const auto prior = relativeName(link);
            require(entries.contains(prior) && entries.at(prior) == AE_IFREG, "Unsafe archive hard link");
            type = AE_IFREG;
        }
        require(type == AE_IFREG || type == AE_IFDIR || type == AE_IFLNK, "Unexpected archive device or special file");
        if (path != ".") {
            const auto slash = path.rfind('/');
            const auto parent = slash == std::string::npos ? "." : path.substr(0, slash);
            require(entries.contains(parent) && entries.at(parent) == AE_IFDIR, "Unsafe archive parent");
        }
        require(entries.size() < 1000000 && entries.emplace(path, type).second, "Duplicate or excessive entries");
        const auto size = archive_entry_size(entry);
        require(size >= 0 && static_cast<uint64_t>(size) <= remaining, "Archive expansion limit");
        remaining -= static_cast<uint64_t>(size);
        require(archive_read_data_skip(reader) == ARCHIVE_OK, "Incomplete archive");
    }
    if (rc != ARCHIVE_EOF)
        throw std::runtime_error("Cannot read System archive header (libarchive " + std::to_string(rc)
                                 + ", error " + std::to_string(archive_errno(reader)) + ")");
    require(archive_read_close(reader) == ARCHIVE_OK
            && entries.at(".") == AE_IFDIR && entries.at("var/lib/dpkg/status") == AE_IFREG
            && entries.at("usr/lib/tilanux/release.json") == AE_IFREG, "Incomplete System root");
}
} // namespace tilanux::installation
