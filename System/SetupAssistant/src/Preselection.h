// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "OfferedLanguages.h"
#include "tilanux/locale/KeyboardLayouts.h"

namespace tilanux::setup {

// Matching the installer's preselection hints to what the assistant offers.
// A hint only preselects: it is never applied, and a hint that names nothing
// offered preselects nothing rather than something near it.

// The offered language whose locale ("de_DE.UTF-8") or code ("de_DE") the
// hint names.
std::optional<size_t> hintedLanguage(const std::vector<OfferedLanguage>& languages, std::string_view hint);

// The catalog layout a keyboard hint names: "fr", "fr+oss" (the setup
// state's spelling) or "fr-oss" (the catalog's).
std::optional<size_t> hintedKeyboardLayout(const std::vector<locale::KeyboardLayout>& layouts,
                                           std::string_view hint);

// A catalog id's xkb layout and variant: "fr-oss" is "fr" and "oss", "us" is
// "us" and nothing. Layout names carry no "-"; variant names may.
std::pair<std::string, std::string> splitKeyboardLayoutId(std::string_view id);

} // namespace tilanux::setup
