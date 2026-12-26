// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Property 6: Offered languages are installable offline. For every language
// in the offered-language catalog, its locale is a well-formed
// <language>_<territory>.UTF-8 name that Debian's SUPPORTED list offers in
// UTF-8, and the locale.gen list the image builder derives from the catalog
// generates it exactly once.
//
// Validates: Requirements 14.1, 14.6
//
// The oracles re-derive the rules independently (a regular expression for
// the locale form, a literal search of the SUPPORTED lines) rather than ask
// the catalog code to define them. RapidCheck runs at least 100 generated
// cases per property (its default).

// gtest first: rapidcheck/gtest.h expands gtest's FAIL() and names ::testing::
// at its own definition point.
#include <gtest/gtest.h>

#include <rapidcheck/gtest.h>

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <map>
#include <numeric>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "OfferedLanguages.h"

using namespace tilanux::setup;

namespace {

std::string readFile(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

std::vector<std::string> linesOf(const std::string& text)
{
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);)
        lines.push_back(line);
    return lines;
}

bool isUtf8LocaleName(const std::string& locale)
{
    static const std::regex form("[a-z]{2,3}_[A-Z]{2}\\.UTF-8");
    return std::regex_match(locale, form);
}

// The SUPPORTED spellings that generate `locale` in UTF-8: the name with the
// codeset, and the bare name of a locale whose only charset is UTF-8.
std::set<std::string> utf8Spellings(const std::string& locale)
{
    const std::string stem = locale.substr(0, locale.find('.'));
    return {locale + " UTF-8", stem + " UTF-8"};
}

size_t linesGenerating(const std::vector<std::string>& lines, const std::string& locale)
{
    const std::set<std::string> spellings = utf8Spellings(locale);
    return static_cast<size_t>(std::count_if(lines.begin(), lines.end(),
                                             [&](const std::string& line) { return spellings.contains(line); }));
}

void checkDerivation(const std::vector<OfferedLanguage>& languages, const std::vector<std::string>& supportedLines,
                     const LocaleGeneration& generation)
{
    RC_ASSERT(generation.ok());
    std::set<std::string> distinct;
    for (const OfferedLanguage& language : languages) {
        RC_ASSERT(isUtf8LocaleName(language.locale));
        RC_ASSERT(linesGenerating(supportedLines, language.locale) >= 1u);
        RC_ASSERT(linesGenerating(generation.lines, language.locale) == 1u);
        distinct.insert(language.locale);
    }
    // Nothing else: one line per distinct locale, each a line of the list.
    RC_ASSERT(generation.lines.size() == distinct.size());
    for (const std::string& line : generation.lines)
        RC_ASSERT(std::find(supportedLines.begin(), supportedLines.end(), line) != supportedLines.end());
}

// How a generated SUPPORTED list spells a generated locale.
enum class Spelling { WithCodeset, Bare, Both, Missing, OtherCharset };

} // namespace

// Any selection of the shipped catalog's languages, in any order, against
// the SUPPORTED list of the Debian release the build runs on.
RC_GTEST_PROP(OfferedLanguagesProperty, ShippedCatalogLocalesAreSupportedAndGeneratedOnce, ())
{
    static const OfferedLanguageCatalog catalog = readOfferedLanguages(OFFERED_LANGUAGES_SOURCE);
    static const std::string supported = readFile(kSupportedLocalesPath);
    RC_ASSERT(catalog.ok());
    RC_ASSERT(!supported.empty());
    const std::vector<std::string> supportedLines = linesOf(supported);
    const size_t count = catalog.languages.size();

    const auto included = *rc::gen::container<std::vector<bool>>(count, rc::gen::arbitrary<bool>());
    const auto keys = *rc::gen::container<std::vector<unsigned>>(count, rc::gen::arbitrary<unsigned>());
    std::vector<size_t> order(count);
    std::iota(order.begin(), order.end(), size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return keys[a] < keys[b]; });
    std::vector<OfferedLanguage> selection;
    for (const size_t index : order) {
        if (included[index])
            selection.push_back(catalog.languages[index]);
    }
    if (selection.empty())
        selection.push_back(catalog.languages[*rc::gen::inRange<size_t>(0, count)]);

    checkDerivation(selection, supportedLines, deriveLocaleGeneration(selection, supported));
}

// Generated catalogs, written as catalog text and read back, against
// generated SUPPORTED lists: the derivation succeeds exactly when the list
// offers every locale in UTF-8, and then generates each once.
RC_GTEST_PROP(OfferedLanguagesProperty, DerivationGeneratesEveryOfferedLocaleOnce, ())
{
    const auto letters = [](size_t size, char first) {
        return rc::gen::container<std::string>(size, rc::gen::inRange<char>(first, char(first + 26)));
    };
    const auto spelled = *rc::gen::nonEmpty(rc::gen::container<std::vector<std::pair<std::string, Spelling>>>(
            rc::gen::pair(rc::gen::map(rc::gen::pair(rc::gen::oneOf(letters(2, 'a'), letters(3, 'a')), letters(2, 'A')),
                                       [](const std::pair<std::string, std::string>& parts) {
                                           return parts.first + "_" + parts.second;
                                       }),
                          rc::gen::weightedElement<Spelling>({{6, Spelling::WithCodeset},
                                                              {3, Spelling::Bare},
                                                              {2, Spelling::Both},
                                                              {1, Spelling::Missing},
                                                              {1, Spelling::OtherCharset}}))));

    // Each stem once: the first spelling generated for it is its spelling.
    std::map<std::string, Spelling> spellings;
    std::vector<std::string> stems;
    for (const auto& [stem, spelling] : spelled) {
        if (spellings.emplace(stem, spelling).second)
            stems.push_back(stem);
    }

    std::string catalogText = "# generated\n";
    std::string supported = "C.UTF-8 UTF-8\n";
    bool everyLocaleOffered = true;
    for (const std::string& stem : stems) {
        catalogText += stem + "\t" + stem + ".UTF-8\tName " + stem + "\n";
        switch (spellings.at(stem)) {
        case Spelling::WithCodeset:
            supported += stem + ".UTF-8 UTF-8\n" + stem + " ISO-8859-1\n";
            break;
        case Spelling::Bare:
            supported += stem + " UTF-8\n";
            break;
        case Spelling::Both:
            supported += stem + " UTF-8\n" + stem + ".UTF-8 UTF-8\n";
            break;
        case Spelling::Missing:
            everyLocaleOffered = false;
            break;
        case Spelling::OtherCharset:
            supported += stem + " ISO-8859-1\n" + stem + "@euro UTF-8\n";
            everyLocaleOffered = false;
            break;
        }
    }

    const OfferedLanguageCatalog catalog = parseOfferedLanguages(catalogText);
    RC_ASSERT(catalog.ok());
    RC_ASSERT(catalog.languages.size() == stems.size());

    const LocaleGeneration generation = deriveLocaleGeneration(catalog.languages, supported);
    RC_ASSERT(generation.ok() == everyLocaleOffered);
    if (!everyLocaleOffered) {
        RC_ASSERT(generation.lines.empty());
        return;
    }
    checkDerivation(catalog.languages, linesOf(supported), generation);
    // Where the list spells a locale both ways, the spelling with the codeset
    // is the one generated.
    for (const std::string& stem : stems) {
        if (spellings.at(stem) == Spelling::Both)
            RC_ASSERT(std::count(generation.lines.begin(), generation.lines.end(), stem + ".UTF-8 UTF-8") == 1);
    }
}
