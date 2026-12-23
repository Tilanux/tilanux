// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "tilanux/accounts/AccountValidation.h"

#include "base/File.h"
#include "base/Strings.h"

#include <optional>
#include <vector>

namespace strings = tilanux::base::strings;

namespace tilanux::accounts {

static bool isLowerAlnum(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}

// The format and length alone, without reading the databases.
static UserNameProblem formatProblem(std::string_view name)
{
    if (name.empty())
        return UserNameProblem::Empty;
    if (name.size() > kMaximumUserNameLength)
        return UserNameProblem::TooLong;
    if (!(name.front() >= 'a' && name.front() <= 'z') && name.front() != '_')
        return UserNameProblem::InvalidStart;
    for (const char c : name) {
        if (!isLowerAlnum(c) && c != '_' && c != '-')
            return UserNameProblem::InvalidCharacters;
    }
    return UserNameProblem::None;
}

// Whether the passwd or group file lists the name with a system ID: below
// 1000, 65534, or not a number. An unreadable file lists every name.
static bool listsSystemEntry(const std::string& path, std::string_view name)
{
    const std::optional<std::string> database = base::file::read(path);
    if (!database)
        return true;
    for (const std::string_view line : strings::splitViews(*database, '\n')) {
        const std::vector<std::string_view> fields = strings::splitViews(line, ':');
        if (fields.size() < 3 || fields[0] != name)
            continue;
        const std::optional<unsigned> id = strings::toNumber<unsigned>(fields[2]);
        return !id || *id < 1000 || *id == 65534;
    }
    return false;
}

UserNameProblem checkNewUserName(std::string_view name, const AccountDatabase& database)
{
    if (const UserNameProblem problem = formatProblem(name); problem != UserNameProblem::None)
        return problem;
    // base-passwd's superuser and unprivileged account, even where a
    // database lacks them.
    if (name == "root" || name == "nobody" || listsSystemEntry(database.passwd, name)
        || listsSystemEntry(database.group, name))
        return UserNameProblem::Reserved;
    return UserNameProblem::None;
}

PasswordProblem checkNewPassword(std::string_view password)
{
    if (password.empty())
        return PasswordProblem::Empty;
    if (password.find('\0') != std::string_view::npos)
        return PasswordProblem::NullCharacter;
    return PasswordProblem::None;
}

PasswordProblem checkOfflineInstallationPassword(std::string_view password)
{
    if (const PasswordProblem problem = checkNewPassword(password); problem != PasswordProblem::None)
        return problem;
    if (password.find_first_of(":\r\n") != std::string_view::npos)
        return PasswordProblem::OfflineInstallationSeparator;
    return PasswordProblem::None;
}

bool isValidHostName(std::string_view name)
{
    if (name.empty() || name.size() > 63 || name.front() == '-' || name.back() == '-')
        return false;
    for (const char c : name) {
        if (!isLowerAlnum(strings::toAsciiLower(c)) && c != '-')
            return false;
    }
    return true;
}

std::string suggestedUserName(std::string_view fullName)
{
    const std::vector<std::string> words = strings::splitWhitespace(fullName);
    if (words.empty())
        return {};
    std::string name;
    for (const char c : words.front()) {
        const char lower = strings::toAsciiLower(c);
        if (!isLowerAlnum(lower))
            return {};
        name += lower;
    }
    return formatProblem(name) == UserNameProblem::None ? name : std::string();
}

std::string suggestedHostName(std::string_view userName)
{
    if (userName.empty())
        return {};
    std::string name;
    for (const char c : userName) {
        if (isLowerAlnum(c) || c == '-')
            name += c;
    }
    while (!name.empty() && name.front() == '-')
        name.erase(0, 1);
    if (name.empty())
        return {};
    name = name.substr(0, 60);
    return name + "-pc";
}

} // namespace tilanux::accounts
