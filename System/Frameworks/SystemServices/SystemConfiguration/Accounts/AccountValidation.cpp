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

bool isSystemAccount(const std::string& name)
{
    const auto passwd = base::file::read("/etc/passwd");
    if (!passwd)
        return true;
    for (const std::string& line : strings::split(*passwd, '\n')) {
        const std::vector<std::string> fields = strings::split(line, ':');
        if (fields.size() < 3 || fields[0] != name)
            continue;
        const std::optional<unsigned> uid = strings::toNumber<unsigned>(fields[2]);
        return !uid || *uid < 1000 || *uid == 65534;
    }
    return false;
}

bool isValidPassword(std::string_view password)
{
    return !password.empty() && password.find_first_of(":\r\n") == std::string_view::npos
            && password.find('\0') == std::string_view::npos;
}

bool isValidUserName(std::string_view name)
{
    if (name.empty() || name.size() > 32)
        return false;
    if (!(name.front() >= 'a' && name.front() <= 'z') && name.front() != '_')
        return false;
    for (const char c : name) {
        if (!isLowerAlnum(c) && c != '_' && c != '-')
            return false;
    }
    return true;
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
    return isValidUserName(name) ? name : std::string();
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
