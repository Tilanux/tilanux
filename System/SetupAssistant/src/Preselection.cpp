// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Preselection.h"

namespace tilanux::setup {

std::optional<size_t> hintedLanguage(const std::vector<OfferedLanguage>& languages, std::string_view hint)
{
    if (hint.empty())
        return std::nullopt;
    for (size_t i = 0; i < languages.size(); ++i) {
        if (languages[i].locale == hint || languages[i].code == hint)
            return i;
    }
    return std::nullopt;
}

std::optional<size_t> hintedKeyboardLayout(const std::vector<locale::KeyboardLayout>& layouts, std::string_view hint)
{
    if (hint.empty())
        return std::nullopt;
    std::string id(hint);
    if (const size_t plus = id.find('+'); plus != std::string::npos)
        id[plus] = '-';
    for (size_t i = 0; i < layouts.size(); ++i) {
        if (layouts[i].id == id)
            return i;
    }
    return std::nullopt;
}

std::pair<std::string, std::string> splitKeyboardLayoutId(std::string_view id)
{
    const size_t dash = id.find('-');
    if (dash == std::string_view::npos)
        return {std::string(id), {}};
    return {std::string(id.substr(0, dash)), std::string(id.substr(dash + 1))};
}

} // namespace tilanux::setup
