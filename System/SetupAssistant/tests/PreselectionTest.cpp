// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Unit tests for matching the installer's hints to what the assistant
// offers: a hint names an offered language or layout exactly, or nothing is
// preselected.

#include <gtest/gtest.h>

#include <vector>

#include "Preselection.h"

using namespace tilanux::setup;
using tilanux::locale::KeyboardLayout;

namespace {

const std::vector<OfferedLanguage> kLanguages {
        {"en_US", "en_US.UTF-8", "English"},
        {"de_DE", "de_DE.UTF-8", "Deutsch"},
        {"zh_Hant_TW", "zh_TW.UTF-8", "繁體中文"},
};

const std::vector<KeyboardLayout> kLayouts {
        {"us", "English (US)"},
        {"fr", "French"},
        {"fr-oss", "French (alt.)"},
};

} // namespace

TEST(PreselectionTest, ALanguageHintNamesTheLocaleOrTheCode)
{
    EXPECT_EQ(hintedLanguage(kLanguages, "de_DE.UTF-8"), 1u);
    EXPECT_EQ(hintedLanguage(kLanguages, "zh_Hant_TW"), 2u);
    EXPECT_EQ(hintedLanguage(kLanguages, "zh_TW.UTF-8"), 2u);
}

TEST(PreselectionTest, ALanguageHintThatNamesNothingOfferedPreselectsNothing)
{
    EXPECT_FALSE(hintedLanguage(kLanguages, ""));
    EXPECT_FALSE(hintedLanguage(kLanguages, "de_AT.UTF-8"));
    EXPECT_FALSE(hintedLanguage(kLanguages, "de"));
}

TEST(PreselectionTest, AKeyboardHintNamesALayoutInEitherSpelling)
{
    EXPECT_EQ(hintedKeyboardLayout(kLayouts, "fr"), 1u);
    EXPECT_EQ(hintedKeyboardLayout(kLayouts, "fr+oss"), 2u);
    EXPECT_EQ(hintedKeyboardLayout(kLayouts, "fr-oss"), 2u);
    EXPECT_FALSE(hintedKeyboardLayout(kLayouts, ""));
    EXPECT_FALSE(hintedKeyboardLayout(kLayouts, "fr+bepo"));
}

TEST(PreselectionTest, ALayoutIdSplitsIntoLayoutAndVariant)
{
    EXPECT_EQ(splitKeyboardLayoutId("us"), (std::pair<std::string, std::string> {"us", ""}));
    EXPECT_EQ(splitKeyboardLayoutId("fr-oss"), (std::pair<std::string, std::string> {"fr", "oss"}));
    EXPECT_EQ(splitKeyboardLayoutId("us-dvorak-alt-intl"),
              (std::pair<std::string, std::string> {"us", "dvorak-alt-intl"}));
}
