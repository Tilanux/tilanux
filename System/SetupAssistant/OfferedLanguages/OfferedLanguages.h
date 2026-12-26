// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

// The offered-language catalog: the one list of the languages Tilanux offers
// when it is set up. The Setup Assistant offers them, and the image builder
// generates exactly their locales in the system payload through
// deriveLocaleGeneration() (the tilanux-setup-languages tool). Header-only
// and free of other Tilanux libraries, so any reader of the catalog parses
// it with the same strict rules.

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace tilanux::setup {

// Where the tilanux-setup-assistant package installs the catalog.
inline constexpr char kOfferedLanguagesPath[] = "/usr/share/tilanux-setup-assistant/offered-languages";

// Where Debian's locales package lists the locales glibc can generate.
inline constexpr char kSupportedLocalesPath[] = "/usr/share/i18n/SUPPORTED";

struct OfferedLanguage
{
    // The session's language setting, such as "de_DE" or "zh_Hans_CN".
    std::string code;
    // The system locale, such as "zh_CN.UTF-8".
    std::string locale;
    // In the language itself, such as "Deutsch".
    std::string name;

    bool operator==(const OfferedLanguage&) const = default;
};

// The languages a catalog lists, in its order, or why it was refused. A
// refused catalog lists nothing: a malformed file is a packaging defect and
// is never read in part.
struct OfferedLanguageCatalog
{
    std::vector<OfferedLanguage> languages;
    // "line N: reason"; empty when the catalog was read.
    std::string error;

    bool ok() const { return error.empty(); }
};

namespace offered_languages_detail {

inline bool isLower(char c) { return c >= 'a' && c <= 'z'; }
inline bool isUpper(char c) { return c >= 'A' && c <= 'Z'; }

inline bool isLanguage(std::string_view text)
{
    if (text.size() < 2 || text.size() > 3)
        return false;
    for (const char c : text) {
        if (!isLower(c))
            return false;
    }
    return true;
}

inline bool isTerritory(std::string_view text)
{
    return text.size() == 2 && isUpper(text[0]) && isUpper(text[1]);
}

inline bool isScript(std::string_view text)
{
    return text.size() == 4 && isUpper(text[0]) && isLower(text[1]) && isLower(text[2]) && isLower(text[3]);
}

// The parts of "a_B_C" at "_".
inline std::vector<std::string_view> splitAt(std::string_view text, char separator)
{
    std::vector<std::string_view> parts;
    size_t start = 0;
    while (true) {
        const size_t end = text.find(separator, start);
        parts.push_back(text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
        if (end == std::string_view::npos)
            return parts;
        start = end + 1;
    }
}

// Well-formed UTF-8 without control characters: what a list may show.
inline bool isDisplayText(std::string_view text)
{
    size_t i = 0;
    while (i < text.size()) {
        const auto byte = static_cast<unsigned char>(text[i]);
        if (byte < 0x20 || byte == 0x7F)
            return false;
        size_t length = 0;
        uint32_t point = 0;
        if (byte < 0x80) {
            ++i;
            continue;
        } else if ((byte & 0xE0) == 0xC0) {
            length = 2;
            point = byte & 0x1F;
        } else if ((byte & 0xF0) == 0xE0) {
            length = 3;
            point = byte & 0x0F;
        } else if ((byte & 0xF8) == 0xF0) {
            length = 4;
            point = byte & 0x07;
        } else {
            return false;
        }
        if (text.size() - i < length)
            return false;
        for (size_t k = 1; k < length; ++k) {
            const auto continuation = static_cast<unsigned char>(text[i + k]);
            if ((continuation & 0xC0) != 0x80)
                return false;
            point = (point << 6) | (continuation & 0x3F);
        }
        // Overlong forms, surrogates and points past Unicode are not UTF-8;
        // C1 controls are not display text.
        static constexpr uint32_t kSmallest[] = {0, 0, 0x80, 0x800, 0x10000};
        if (point < kSmallest[length] || (point >= 0xD800 && point <= 0xDFFF) || point > 0x10FFFF
            || (point >= 0x80 && point <= 0x9F))
            return false;
        i += length;
    }
    return !text.empty();
}

} // namespace offered_languages_detail

// "<language>_<TERRITORY>.UTF-8": two or three lower-case letters, two
// upper-case letters, and the UTF-8 codeset spelled as glibc's SUPPORTED
// list spells it. No modifier, no other codeset.
inline bool isWellFormedLocale(std::string_view locale)
{
    using namespace offered_languages_detail;
    constexpr std::string_view kCodeset = ".UTF-8";
    if (locale.size() <= kCodeset.size() || locale.substr(locale.size() - kCodeset.size()) != kCodeset)
        return false;
    const std::vector<std::string_view> parts = splitAt(locale.substr(0, locale.size() - kCodeset.size()), '_');
    return parts.size() == 2 && isLanguage(parts[0]) && isTerritory(parts[1]);
}

// "<language>[_<Script>]_<TERRITORY>", such as "de_DE" or "zh_Hant_TW".
inline bool isWellFormedLanguageCode(std::string_view code)
{
    using namespace offered_languages_detail;
    const std::vector<std::string_view> parts = splitAt(code, '_');
    if (parts.size() == 2)
        return isLanguage(parts[0]) && isTerritory(parts[1]);
    if (parts.size() == 3)
        return isLanguage(parts[0]) && isScript(parts[1]) && isTerritory(parts[2]);
    return false;
}

// Reads a catalog's text strictly: one language per line as code, locale
// and name separated by single tabs; "#" lines and empty lines ignored; a
// code and a locale of the same language and territory; no code or locale
// twice; at least one language. Anything else refuses the whole catalog.
inline OfferedLanguageCatalog parseOfferedLanguages(std::string_view text)
{
    using namespace offered_languages_detail;
    OfferedLanguageCatalog catalog;
    const auto refuse = [&catalog](size_t line, const std::string& reason) {
        catalog.languages.clear();
        catalog.error = "line " + std::to_string(line) + ": " + reason;
        return catalog;
    };
    std::set<std::string, std::less<>> codes;
    std::set<std::string, std::less<>> locales;
    std::vector<std::string_view> lines = splitAt(text, '\n');
    // The newline that ends the last line starts no line of its own.
    if (!lines.empty() && lines.back().empty())
        lines.pop_back();
    for (size_t index = 0; index < lines.size(); ++index) {
        const std::string_view line = lines[index];
        const size_t number = index + 1;
        if (line.empty() || line.front() == '#')
            continue;
        if (line.find('\r') != std::string_view::npos)
            return refuse(number, "a carriage return; lines end with a newline alone");
        const std::vector<std::string_view> fields = splitAt(line, '\t');
        if (fields.size() != 3)
            return refuse(number, "expected code, locale and name separated by single tabs");
        const std::string_view code = fields[0];
        const std::string_view locale = fields[1];
        const std::string_view name = fields[2];
        if (!isWellFormedLanguageCode(code))
            return refuse(number, "\"" + std::string(code) + "\" is not a language code such as de_DE");
        if (!isWellFormedLocale(locale))
            return refuse(number, "\"" + std::string(locale) + "\" is not a locale such as de_DE.UTF-8");
        const std::vector<std::string_view> codeParts = splitAt(code, '_');
        const std::vector<std::string_view> localeParts = splitAt(locale.substr(0, locale.find('.')), '_');
        if (codeParts.front() != localeParts.front() || codeParts.back() != localeParts.back())
            return refuse(number, "the code and the locale name different languages or territories");
        if (!isDisplayText(name) || name.front() == ' ' || name.back() == ' ')
            return refuse(number, "the name is empty, padded, not UTF-8 or holds a control character");
        if (!codes.emplace(code).second)
            return refuse(number, "the code " + std::string(code) + " is listed twice");
        if (!locales.emplace(locale).second)
            return refuse(number, "the locale " + std::string(locale) + " is listed twice");
        catalog.languages.push_back({std::string(code), std::string(locale), std::string(name)});
    }
    if (catalog.languages.empty())
        return refuse(lines.size(), "the catalog lists no language");
    return catalog;
}

inline OfferedLanguageCatalog readOfferedLanguages(const std::string& path = kOfferedLanguagesPath)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        OfferedLanguageCatalog catalog;
        catalog.error = "cannot read " + path;
        return catalog;
    }
    std::ostringstream text;
    text << file.rdbuf();
    if (file.bad()) {
        OfferedLanguageCatalog catalog;
        catalog.error = "cannot read " + path;
        return catalog;
    }
    OfferedLanguageCatalog catalog = parseOfferedLanguages(text.str());
    if (!catalog.ok())
        catalog.error = path + ": " + catalog.error;
    return catalog;
}

// The UTF-8 entries of a glibc SUPPORTED list ("<name> <charset>" per line),
// keyed by the "<language>_<TERRITORY>.UTF-8" locale each generates and
// valued by the name as the list spells it. Most UTF-8 entries carry the
// codeset ("de_DE.UTF-8 UTF-8"); a locale whose only charset is UTF-8 is
// listed without one ("vi_VN UTF-8"), and localedef records it under the
// normalized codeset name too, so it generates "vi_VN.UTF-8" as well.
// Entries with a modifier ("sr_RS@latin") are left out: no catalog locale
// carries one.
inline std::map<std::string, std::string, std::less<>> supportedUtf8Entries(std::string_view supported)
{
    constexpr std::string_view kCodeset = ".UTF-8";
    std::map<std::string, std::string, std::less<>> entries;
    for (const std::string_view line : offered_languages_detail::splitAt(supported, '\n')) {
        const size_t space = line.find(' ');
        if (space == std::string_view::npos || line.substr(space + 1) != "UTF-8")
            continue;
        const std::string_view name = line.substr(0, space);
        if (name.find('@') != std::string_view::npos)
            continue;
        if (name.ends_with(kCodeset)) {
            // The spelling that names the codeset wins over a bare one.
            entries.insert_or_assign(std::string(name), std::string(name));
        } else if (name.find('.') == std::string_view::npos) {
            entries.emplace(std::string(name) + std::string(kCodeset), std::string(name));
        }
    }
    return entries;
}

// The locale.gen lines that generate the offered languages' locales, or why
// they cannot all be generated. A failed derivation lists nothing.
struct LocaleGeneration
{
    // "<name> UTF-8", spelled as the SUPPORTED list spells the entry, one
    // line per distinct locale, in the order the catalog first names it.
    std::vector<std::string> lines;
    std::string error;

    bool ok() const { return error.empty(); }
};

// What the image builder enables in the system payload's locale.gen: an
// entry of `supported` for every language's locale. It fails when a locale
// is malformed or when the SUPPORTED list does not offer it in UTF-8, so a
// payload never lacks a locale the Setup Assistant offers. The lines use the
// list's own spelling, which is what the locales package's configuration
// recognises when it later rewrites locale.gen.
inline LocaleGeneration deriveLocaleGeneration(const std::vector<OfferedLanguage>& languages,
                                               std::string_view supported)
{
    LocaleGeneration generation;
    const auto refuse = [&generation](std::string reason) {
        generation.lines.clear();
        generation.error = std::move(reason);
        return generation;
    };
    if (languages.empty())
        return refuse("the catalog lists no language");
    const auto entries = supportedUtf8Entries(supported);
    std::set<std::string, std::less<>> seen;
    for (const OfferedLanguage& language : languages) {
        if (!isWellFormedLocale(language.locale))
            return refuse("\"" + language.locale + "\" is not a locale such as de_DE.UTF-8");
        const auto entry = entries.find(language.locale);
        if (entry == entries.end())
            return refuse("the list of supported locales does not offer " + language.locale + " in UTF-8");
        if (seen.insert(language.locale).second)
            generation.lines.push_back(entry->second + " UTF-8");
    }
    return generation;
}

} // namespace tilanux::setup
