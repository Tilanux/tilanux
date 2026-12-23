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

std::optional<std::vector<std::string>> installedInTarget(InstallationCommands& commands,
                                                          const std::vector<std::string>& packages)
{
    std::vector<std::string> query {"dpkg-query", "-W", "-f", "${db:Status-Abbrev} ${Package}\\n"};
    query.insert(query.end(), packages.begin(), packages.end());
    std::string output;
    // Exit status 1: some of the names are unknown to dpkg, an answer.
    if (!commands.chrootQuery(query, &output))
        return std::nullopt;
    return installedPackages(output);
}

std::optional<std::vector<std::string>> missingPackages(InstallationCommands& commands,
                                                        const std::vector<std::string>& packages)
{
    const std::optional<std::vector<std::string>> installed = installedInTarget(commands, packages);
    if (!installed)
        return std::nullopt;
    std::vector<std::string> missing;
    for (const std::string& package : packages) {
        if (std::find(installed->begin(), installed->end(), package) == installed->end())
            missing.push_back(package);
    }
    return missing;
}

bool installPackagesFromMedium(InstallationCommands& commands, TargetMounts& mounts, const std::string& medium,
                               const std::vector<std::string>& packages)
{
    const std::string mountPoint = commands.inTarget("/run/live/medium");
    std::error_code error;
    fs::create_directories(mountPoint, error);
    if (!mounts.mount({"--bind", medium}, mountPoint))
        return false;

    const std::string release = codename(file::read(commands.inTarget("/etc/os-release")).value_or(""));
    const std::string list = "/etc/apt/sources.list.d/tilanux-installer-medium.list";
    if (release.empty()
        || !commands.writeFile(commands.inTarget(list), "deb [trusted=yes] file:/run/live/medium " + release + " main\n"))
        return commands.fail("Cannot add the live medium's packages.");
    const std::vector<std::string> onlyMedium {"-o", "Dir::Etc::SourceList=" + list, "-o", "Dir::Etc::SourceParts=-",
                                               "-o", "APT::Get::List-Cleanup=0"};

    std::vector<std::string> update {"apt-get"};
    update.insert(update.end(), onlyMedium.begin(), onlyMedium.end());
    update.push_back("update");
    std::vector<std::string> install {"apt-get"};
    install.insert(install.end(), onlyMedium.begin(), onlyMedium.end());
    install.insert(install.end(), {"--yes", "--no-install-recommends", "install"});
    install.insert(install.end(), packages.begin(), packages.end());
    const bool installed = commands.chroot(update) && commands.chroot(install);

    fs::remove(commands.inTarget(list), error);
    for (const auto& entry : fs::directory_iterator(commands.inTarget("/var/lib/apt/lists"), error)) {
        if (entry.path().filename().string().starts_with("_run_live_medium_"))
            fs::remove(entry.path(), error);
    }
    return installed;
}

std::vector<std::string> installedPackages(std::string_view dpkgQueryOutput)
{
    std::vector<std::string> packages;
    for (const std::string& line : strings::split(dpkgQueryOutput, '\n')) {
        const std::vector<std::string> fields = strings::splitWhitespace(line);
        if (fields.size() == 2 && fields[0] == "ii")
            packages.push_back(fields[1].substr(0, fields[1].find(':')));
    }
    return packages;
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
