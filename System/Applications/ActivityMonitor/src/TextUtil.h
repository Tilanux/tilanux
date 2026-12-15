// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <string_view>

// UTF-8 text compared as Unicode case folding does.
namespace textutil {

std::string stateName(const std::string& state);
std::string helperName(const std::string& type);

// Without white space at either end, by Unicode's definition.
std::string trimmed(std::string_view text);
// Whether the text contains the other one, ignoring case.
bool containsIgnoringCase(std::string_view text, std::string_view part);

} // namespace textutil
