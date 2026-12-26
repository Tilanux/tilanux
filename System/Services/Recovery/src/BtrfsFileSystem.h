// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"
#include "ScopedMount.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace tilanux::recovery {

using BtrfsUuid = std::array<unsigned char, 16>;

// The lowercase 8-4-4-4-12 form blkid and grub-probe print.
std::string formatBtrfsUuid(const BtrfsUuid& uuid);

// The UUID of the Btrfs file system holding `path`: what blkid reports,
// Timeshift selects its device by and GRUB searches for.
Outcome<std::string> fileSystemUuid(const std::string& path);

// What tells subvolumes apart, from the kernel (BTRFS_IOC_GET_SUBVOL_INFO):
// a restored @ is a new subvolume whose parent is the snapshot it was
// taken from, and an unchanged @home keeps its id and UUID.
struct SubvolumeIdentity
{
    std::uint64_t id = 0; // the subvolume's tree id, its subvolid
    BtrfsUuid uuid{};
    BtrfsUuid parentUuid{}; // the subvolume it was snapshotted from; zero when it was created empty

    bool isSnapshot() const { return parentUuid != BtrfsUuid{}; }
    bool operator==(const SubvolumeIdentity&) const = default;
};

// The subvolume whose root directory is `path`; none when nothing is at
// `path`. Anything else at `path`, a directory that is not a subvolume's
// root among it, is a failure.
Outcome<std::optional<SubvolumeIdentity>> subvolumeAt(const std::string& path);

// The top level (subvolid 5) of a Btrfs file system, the tree every
// subvolume and Timeshift's snapshots are paths of, mounted read-only,
// nosuid, nodev and noexec on a private directory in /run for as long as
// the object lives. GRUB names the files it boots by their path from this
// top level, so a GRUB path is a path below path(). Needs root and the
// private mount namespace (ScopedMount.h).
class BtrfsTopLevel
{
public:
    // Mounts the file system on `device` and confirms it is the one whose
    // UUID is `fileSystemUuid`.
    static Outcome<BtrfsTopLevel> mount(const std::string& device, std::string_view fileSystemUuid);

    const std::string& path() const { return m_directory.path(); }

private:
    BtrfsTopLevel(ScopedDirectory directory, ScopedMount mount)
        : m_directory(std::move(directory)), m_mount(std::move(mount))
    {
    }
    // In this order, so the mount goes before its directory.
    ScopedDirectory m_directory;
    ScopedMount m_mount;
};

} // namespace tilanux::recovery
