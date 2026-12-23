// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "AccountCreation.h"

#include "InstallationCommands.h"

#include "contracts/InstallationRequest.h"

#include "base/File.h"
#include "base/Strings.h"

#include <filesystem>
#include <optional>
#include <random>
#include <set>
#include <sys/stat.h>

namespace file = tilanux::base::file;
namespace fs = std::filesystem;
namespace strings = tilanux::base::strings;

// The pictures a new account gets one of, installed with the wallpapers.
static constexpr const char* kPresetPictures = "/usr/share/tilanux/avatars";

// GECOS fields are separated by commas and records by colons.
static std::string gecos(const std::string& fullName)
{
    std::string text;
    for (const char c : fullName) {
        if (c != ':' && c != ',' && c != '\n' && c != '\r')
            text += c;
    }
    return text;
}

// One of the presets, copied and recorded where AccountsService keeps an
// account's picture, as its SetIconFile leaves them.
static bool setAccountPicture(InstallationCommands& commands, const installer::Options& options)
{
    std::vector<fs::path> pictures;
    std::error_code error;
    for (const auto& entry : fs::directory_iterator(commands.inTarget(kPresetPictures), error)) {
        if (entry.is_regular_file(error))
            pictures.push_back(entry.path());
    }
    if (pictures.empty())
        return true;
    std::random_device device;
    std::uniform_int_distribution<size_t> pick(0, pictures.size() - 1);
    fs::path picture = pictures[pick(device)];
    // The one chosen, when the installed system has it.
    if (const fs::path chosen = fs::path(commands.inTarget(kPresetPictures)) / options.picture;
        !options.picture.empty() && fs::is_regular_file(chosen, error))
        picture = chosen;

    const std::string icons = "/var/lib/AccountsService/icons";
    const std::string users = "/var/lib/AccountsService/users";
    fs::create_directories(commands.inTarget(icons), error);
    fs::create_directories(commands.inTarget(users), error);
    ::chmod(commands.inTarget(users).c_str(), 0700);
    const std::string icon = icons + '/' + options.userName;
    if (!fs::copy_file(picture, commands.inTarget(icon), fs::copy_options::overwrite_existing, error))
        return commands.fail("Cannot set the account picture: " + error.message());
    ::chmod(commands.inTarget(icon).c_str(), 0644);
    return commands.writeFile(commands.inTarget(users + '/' + options.userName), accountsServiceUser(icon), 0600);
}

std::string accountProblem(const installer::Options& options, const tilanux::accounts::AccountDatabase& database)
{
    using tilanux::accounts::PasswordProblem;
    using tilanux::accounts::UserNameProblem;
    if (tilanux::accounts::checkNewUserName(options.userName, database) != UserNameProblem::None)
        return "Not a user name that can be used: " + options.userName;
    // createAccount hands the password to chpasswd.
    if (tilanux::accounts::checkOfflineInstallationPassword(options.password) != PasswordProblem::None)
        return "Not a password that can be set";
    if (strings::trimmed(options.fullName).empty() || !strings::isValidUtf8(options.fullName))
        return "Not a valid full name";
    return {};
}

bool createAccount(InstallationCommands& commands, const installer::Options& options)
{
    const std::optional<std::string> groupFile = file::read(commands.inTarget("/etc/group"));
    const std::vector<std::string> groups = existingGroups(groupFile.value_or(""), userGroups());
    std::vector<std::string> command {"useradd", "--create-home", "--shell", "/bin/bash", "--comment",
                                      gecos(options.fullName)};
    if (!groups.empty()) {
        command.push_back("--groups");
        command.push_back(strings::join(groups, ","));
    }
    command.push_back(options.userName);
    if (!commands.chroot(command))
        return false;
    if (!commands.chroot({"chpasswd"}, options.userName + ':' + options.password + '\n'))
        return false;
    return setAccountPicture(commands, options);
}

std::vector<std::string> existingGroups(std::string_view groupFile, const std::vector<std::string>& wanted)
{
    std::set<std::string> listed;
    for (const std::string& line : strings::split(groupFile, '\n')) {
        const size_t colon = line.find(':');
        if (colon != std::string::npos)
            listed.insert(line.substr(0, colon));
    }
    std::vector<std::string> groups;
    for (const std::string& group : wanted) {
        if (listed.contains(group))
            groups.push_back(group);
    }
    return groups;
}

std::string accountsServiceUser(const std::string& icon)
{
    return "[User]\n"
           "Icon=" + icon + "\n"
           "SystemAccount=false\n";
}

const std::vector<std::string>& userGroups()
{
    static const std::vector<std::string> groups {"sudo", "adm", "audio", "video", "plugdev", "netdev",
                                                  "bluetooth", "lpadmin", "scanner", "cdrom", "dip"};
    return groups;
}
