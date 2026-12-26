// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "AptHookPayload.h"
#include "Outcome.h"

#include <functional>
#include <optional>
#include <string>
#include <sys/types.h>

namespace tilanux::recovery {

// A file as the kernel identifies it, whatever path reached it.
struct FileIdentity
{
    dev_t device = 0;
    ino_t inode = 0;

    bool operator==(const FileIdentity&) const = default;
};

// Identifies the file at an absolute path, following symbolic links. The
// hook uses stat(2); tests pass a fake.
using IdentifyFile = std::function<Outcome<FileIdentity>(const std::string& path)>;
Outcome<FileIdentity> identifyFile(const std::string& path);

// What of the hook's environment selects dpkg's target. APT starts the hook
// and dpkg from the same environment, so the hook sees what dpkg will.
struct DpkgEnvironment
{
    // DPKG_ADMINDIR: dpkg (1.20.0 and later, dpkg(1)) uses it as its
    // database directory unless --admindir or --root is given.
    std::optional<std::string> adminDirectory;

    bool operator==(const DpkgEnvironment&) const = default;
};
DpkgEnvironment dpkgEnvironment(); // this process's

enum class TransactionTarget {
    RunningSystem, // dpkg is about to change the system that is running
    OtherRoot,     // a chroot, or another root directory or dpkg database
};

struct TargetAssessment
{
    TransactionTarget target = TransactionTarget::OtherRoot;
    std::string reason; // for OtherRoot: which check showed it
};

// Whether the package transaction APT describes changes the running
// system. It does only when all of these hold:
//   - this process's root directory is PID 1's ("/" and "/proc/1/root" are
//     the same directory): APT starts the hook inside DPkg::Chroot-Directory
//     when one is set, as it starts dpkg, so this also covers that option,
//     and a chroot(8) or a container whose init is not the system's;
//   - APT's RootDir, Dir and DPkg::Chroot-Directory, where set, name "/";
//   - the dpkg database APT reads and passes to dpkg (Dir::State::status,
//     resolved as Configuration::FindFile does) is /var/lib/dpkg/status;
//   - no DPkg::Options item points dpkg at another --root or --instdir
//     than "/", or another --admindir than /var/lib/dpkg;
//   - where no DPkg::Options item sets --admindir or --root, DPKG_ADMINDIR
//     is unset or names /var/lib/dpkg.
// A path that cannot be identified, or a relative one (APT and dpkg would
// resolve it against a working directory the hook cannot know), is a
// failure: the target is then undetermined, which is not the same as
// another root.
Outcome<TargetAssessment> assessTransactionTarget(const AptHookPayload& payload, const DpkgEnvironment& environment,
                                                  const IdentifyFile& identify);

} // namespace tilanux::recovery
