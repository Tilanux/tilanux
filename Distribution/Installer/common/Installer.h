// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace installer {

// A login name useradd takes with its default rules, lower case only.
bool isValidUserName(std::string_view name);
// One label of a host name: letters, digits and inner hyphens.
bool isValidHostName(std::string_view name);
// A locale the system can generate in UTF-8, as the SUPPORTED file lists it,
// such as "de_DE.UTF-8".
bool isValidLocale(const std::string& locale, const std::string& supported = "/usr/share/i18n/SUPPORTED");
// A plain file name.
bool isValidPictureName(std::string_view name);
// An Area/Location name below `zoneinfo` that names a zone file.
bool isValidTimeZone(const std::string& zone, const std::string& zoneinfo = "/usr/share/zoneinfo");
// The first word of the full name in lower case, when it is plain ASCII;
// empty otherwise.
std::string suggestedUserName(std::string_view fullName);
std::string suggestedHostName(std::string_view userName);

} // namespace installer
