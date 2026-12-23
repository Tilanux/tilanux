// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "LivePackageRemoval.h"

#include "InstallationCommands.h"
#include "TargetPackages.h"

#include <filesystem>

bool removeLivePackages(InstallationCommands& commands)
{
    std::vector<std::string> query {"dpkg-query", "-W", "-f", "${db:Status-Abbrev} ${Package}\\n"};
    query.insert(query.end(), livePackages().begin(), livePackages().end());
    std::string output;
    // dpkg-query fails for the names it does not know, which most are.
    commands.chroot(query, {}, &output);
    const std::vector<std::string> installed = installedPackages(output);
    if (!installed.empty()) {
        std::vector<std::string> purge {"apt-get", "--yes", "purge"};
        purge.insert(purge.end(), installed.begin(), installed.end());
        if (!commands.chroot(purge))
            return false;
    }
    std::error_code error;
    std::filesystem::remove_all(commands.inTarget("/usr/lib/live"), error);
    return true;
}

const std::vector<std::string>& livePackages()
{
    static const std::vector<std::string> packages {
            "live-boot",   "live-boot-doc", "live-boot-initramfs-tools", "live-config", "live-config-doc",
            "live-config-systemd", "live-tools", "live-task-localisation", "live-task-recommended",
            "tilanux-installer", "calamares", "calamares-settings-debian"};
    return packages;
}
