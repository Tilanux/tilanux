// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "TargetPackages.h"

#include "InstallationCommands.h"
#include "TargetMounts.h"

#include "base/File.h"
#include "base/Strings.h"

#include <algorithm>
#include <filesystem>

namespace file = tilanux::base::file;
namespace fs = std::filesystem;
namespace strings = tilanux::base::strings;

// Inside the target, on the tmpfs TargetMounts::mountChrootFileSystems()
// mounts on its /run.
static constexpr char kPoolInTarget[] = "/run/tilanux-installer/offline-pool";
static constexpr char kSourceListInTarget[] = "/run/tilanux-installer/offline-pool.list";
static constexpr char kPackageListsInTarget[] = "/run/tilanux-installer/apt-lists";

bool installFromOfflinePool(InstallationCommands& commands, TargetMounts& mounts, const std::string& pool,
                            const std::vector<std::string>& packages)
{
    if (!fs::is_directory(pool + "/dists"))
        return commands.fail("The installation medium has no boot loader packages at " + pool
                             + "; it is defective. Use another installation medium.");
    const std::string release = codename(file::read(commands.inTarget("/etc/os-release")).value_or(""));
    if (release.empty())
        return commands.fail("The installed system's /etc/os-release names no release.");

    std::error_code error;
    for (const char* directory : {kPoolInTarget, kPackageListsInTarget}) {
        fs::create_directories(commands.inTarget(directory), error);
        if (error)
            return commands.fail(std::string("Cannot create ") + directory + " in the installed system: "
                                 + error.message());
    }
    if (!commands.writeFile(commands.inTarget(kSourceListInTarget),
                            "deb [trusted=yes] file:" + std::string(kPoolInTarget) + ' ' + release + " main\n")
        || !mounts.mount({"--bind", pool}, commands.inTarget(kPoolInTarget)))
        return false;

    // The pool is apt's only source, and neither its package lists nor a
    // package cache built from them is written to the installed system.
    const std::vector<std::string> onlyPool {"-o", std::string("Dir::Etc::SourceList=") + kSourceListInTarget,
                                             "-o", "Dir::Etc::SourceParts=-",
                                             "-o", std::string("Dir::State::Lists=") + kPackageListsInTarget,
                                             "-o", "Dir::Cache::pkgcache=",
                                             "-o", "Dir::Cache::srcpkgcache="};
    std::vector<std::string> update {"apt-get"};
    update.insert(update.end(), onlyPool.begin(), onlyPool.end());
    update.push_back("update");
    std::vector<std::string> install {"apt-get"};
    install.insert(install.end(), onlyPool.begin(), onlyPool.end());
    install.insert(install.end(), {"--yes", "--no-install-recommends", "install"});
    install.insert(install.end(), packages.begin(), packages.end());
    return commands.chroot(update) && commands.chroot(install) && mounts.unmountLast();
}

std::string codename(std::string_view osRelease)
{
    for (const std::string& line : strings::split(osRelease, '\n')) {
        if (!line.starts_with("VERSION_CODENAME="))
            continue;
        std::string value = line.substr(17);
        value.erase(std::remove(value.begin(), value.end(), '"'), value.end());
        return value;
    }
    return {};
}
