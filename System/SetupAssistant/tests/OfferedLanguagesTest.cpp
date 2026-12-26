// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Unit tests for the offered-language catalog: the shipped file, the strict
// parser's refusals, and the derivation of locale.gen lines from Debian's
// SUPPORTED spellings.

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "OfferedLanguages.h"

using namespace tilanux::setup;

namespace {

OfferedLanguage language(std::string code, std::string locale, std::string name = "Name")
{
    return {std::move(code), std::move(locale), std::move(name)};
}

} // namespace

TEST(OfferedLanguagesTest, TheShippedCatalogIsReadAndStartsWithEnglish)
{
    const OfferedLanguageCatalog catalog = readOfferedLanguages(OFFERED_LANGUAGES_SOURCE);
    ASSERT_TRUE(catalog.ok()) << catalog.error;
    ASSERT_FALSE(catalog.languages.empty());
    EXPECT_EQ(catalog.languages.front(), language("en_US", "en_US.UTF-8", "English"));
}

TEST(OfferedLanguagesTest, CommentsAndEmptyLinesAreIgnoredAndScriptsAccepted)
{
    const OfferedLanguageCatalog catalog = parseOfferedLanguages("# heading\n"
                                                                 "\n"
                                                                 "de_DE\tde_DE.UTF-8\tDeutsch\n"
                                                                 "zh_Hant_TW\tzh_TW.UTF-8\t繁體中文\n");
    ASSERT_TRUE(catalog.ok()) << catalog.error;
    ASSERT_EQ(catalog.languages.size(), 2u);
    EXPECT_EQ(catalog.languages[0], language("de_DE", "de_DE.UTF-8", "Deutsch"));
    EXPECT_EQ(catalog.languages[1], language("zh_Hant_TW", "zh_TW.UTF-8", "繁體中文"));
}

TEST(OfferedLanguagesTest, AnyMalformedLineRefusesTheWholeCatalog)
{
    const std::string good = "de_DE\tde_DE.UTF-8\tDeutsch\n";
    const std::vector<std::string> malformed {
            "de_DE de_DE.UTF-8 Deutsch\n",          // spaces, not tabs
            "de_DE\tde_DE.UTF-8\tDeutsch\r\n",      // carriage return
            "de_DE\t\tde_DE.UTF-8\tDeutsch\n",      // doubled tab
            "de_DE\tde_DE.UTF-8\tDeutsch\textra\n", // a fourth field
            "de_DE\tde_DE.utf8\tDeutsch\n",         // codeset spelling
            "de_DE\tde_DE\tDeutsch\n",              // no codeset
            "de_DE\tde_DE.UTF-8@euro\tDeutsch\n",   // modifier
            "de_AT\tde_DE.UTF-8\tDeutsch\n",        // territory differs
            "fr_DE\tde_DE.UTF-8\tDeutsch\n",        // language differs
            "DE_de\tde_DE.UTF-8\tDeutsch\n",        // case
            "de_DE\tde_DE.UTF-8\t\n",               // empty name
            "de_DE\tde_DE.UTF-8\t Deutsch\n",       // padded name
            "de_DE\tde_DE.UTF-8\tDeu\xC3\n",        // truncated UTF-8
            "de_DE\tde_DE.UTF-8\t\xC0\xAF\n",       // overlong UTF-8
            "de_DE\tde_DE.UTF-8\tDeu\x7Fsch\n",     // control character
    };
    for (const std::string& line : malformed) {
        const OfferedLanguageCatalog catalog = parseOfferedLanguages(good + line);
        EXPECT_FALSE(catalog.ok()) << "accepted: " << line;
        EXPECT_TRUE(catalog.languages.empty()) << "read in part: " << line;
    }
}

TEST(OfferedLanguagesTest, ACodeOrALocaleListedTwiceIsRefused)
{
    EXPECT_FALSE(parseOfferedLanguages("de_DE\tde_DE.UTF-8\tDeutsch\n"
                                       "de_DE\tde_DE.UTF-8\tDeutsch (2)\n")
                         .ok());
    EXPECT_FALSE(parseOfferedLanguages("zh_Hans_CN\tzh_CN.UTF-8\t简体中文\n"
                                       "zh_CN\tzh_CN.UTF-8\t中文\n")
                         .ok());
}

TEST(OfferedLanguagesTest, ACatalogWithoutLanguagesIsRefused)
{
    EXPECT_FALSE(parseOfferedLanguages("").ok());
    EXPECT_FALSE(parseOfferedLanguages("# nothing but a comment\n\n").ok());
    EXPECT_FALSE(readOfferedLanguages("/nonexistent/offered-languages").ok());
}

TEST(OfferedLanguagesTest, SupportedEntriesKeyTheLocaleTheyGenerate)
{
    const auto entries = supportedUtf8Entries("de_DE.UTF-8 UTF-8\n"
                                              "de_DE ISO-8859-1\n"
                                              "vi_VN UTF-8\n"
                                              "sr_RS@latin UTF-8\n"
                                              "zh_CN.GB18030 GB18030\n");
    ASSERT_EQ(entries.size(), 2u);
    EXPECT_EQ(entries.at("de_DE.UTF-8"), "de_DE.UTF-8");
    EXPECT_EQ(entries.at("vi_VN.UTF-8"), "vi_VN");
}

TEST(OfferedLanguagesTest, DerivedLinesUseTheSupportedSpellingOncePerLocale)
{
    const std::string supported = "de_DE.UTF-8 UTF-8\nvi_VN UTF-8\nfr_FR ISO-8859-1\n";
    const LocaleGeneration generation = deriveLocaleGeneration(
            {language("de_DE", "de_DE.UTF-8"), language("vi_VN", "vi_VN.UTF-8"), language("de_CH", "de_DE.UTF-8")},
            supported);
    ASSERT_TRUE(generation.ok()) << generation.error;
    EXPECT_EQ(generation.lines, (std::vector<std::string> {"de_DE.UTF-8 UTF-8", "vi_VN UTF-8"}));
}

TEST(OfferedLanguagesTest, ALocaleTheSupportedListLacksFailsTheDerivation)
{
    const std::string supported = "de_DE.UTF-8 UTF-8\nfr_FR ISO-8859-1\n";
    const LocaleGeneration generation =
            deriveLocaleGeneration({language("de_DE", "de_DE.UTF-8"), language("fr_FR", "fr_FR.UTF-8")}, supported);
    EXPECT_FALSE(generation.ok());
    EXPECT_TRUE(generation.lines.empty());
    EXPECT_FALSE(deriveLocaleGeneration({}, supported).ok());
}
