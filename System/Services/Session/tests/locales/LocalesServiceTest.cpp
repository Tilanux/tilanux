// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The system locale and keyboard checks of tilanux-locales and the
// /etc/default/keyboard it writes, against files of a temporary root.

#include "LocalesService.h"

#include "base/EventLoop.h"
#include "base/File.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace fs = std::filesystem;
namespace file = tilanux::base::file;

namespace {

constexpr const char *kRules = R"(<?xml version="1.0" encoding="UTF-8"?>
<xkbConfigRegistry version="1.1">
  <layoutList>
    <layout>
      <configItem><name>us</name><description>English (US)</description></configItem>
      <variantList>
        <variant><configItem><name>alt-intl</name><description>English (US, alt. intl.)</description></configItem></variant>
      </variantList>
    </layout>
    <layout>
      <configItem><name>de</name><description>German</description></configItem>
      <variantList>
        <variant><configItem><name>nodeadkeys</name><description>German (no dead keys)</description></configItem></variant>
      </variantList>
    </layout>
  </layoutList>
</xkbConfigRegistry>
)";

// Debian's keyboard-configuration writes it so.
constexpr const char *kDebianKeyboard = "# KEYBOARD CONFIGURATION FILE\n"
                                        "\n"
                                        "# Consult the keyboard(5) manual page.\n"
                                        "\n"
                                        "XKBMODEL=\"pc105\"\n"
                                        "XKBLAYOUT=\"us\"\n"
                                        "XKBVARIANT=\"\"\n"
                                        "XKBOPTIONS=\"compose:ralt\"\n"
                                        "\n"
                                        "BACKSPACE=\"guess\"\n";

} // namespace

class LocalesServiceTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        ASSERT_TRUE(m_root.isValid());
        const std::string root = m_root.path();
        fs::create_directories(root + "/locales");
        fs::create_directories(root + "/output/de_DE.utf8");
        fs::create_directories(root + "/default");
        ASSERT_TRUE(file::writeAtomically(root + "/SUPPORTED",
                                          "de_DE.UTF-8 UTF-8\nwa_BE.UTF-8 UTF-8\nen_US.UTF-8 UTF-8\n"));
        for (const char *source : {"de_DE", "wa_BE", "en_US"})
            ASSERT_TRUE(file::writeAtomically(root + "/locales/" + source, "source"));
        // de_DE is generated, wa_BE only supported.
        ASSERT_TRUE(file::writeAtomically(root + "/output/de_DE.utf8/LC_CTYPE", "ctype"));
        ASSERT_TRUE(file::writeAtomically(root + "/evdev.xml", kRules));

        LocalesService::Paths paths;
        paths.supported = root + "/SUPPORTED";
        paths.sources = root + "/locales";
        paths.aliases = root + "/locale.alias";
        paths.localeGen = root + "/locale.gen";
        paths.output = root + "/output";
        paths.keyboard = root + "/default/keyboard";
        paths.xkbRules = root + "/evdev.xml";
        m_keyboard = paths.keyboard;
        m_service = std::make_unique<LocalesService>(paths);
    }

    static mode_t modeOf(const std::string &path)
    {
        struct stat st;
        return ::stat(path.c_str(), &st) == 0 ? st.st_mode & 07777 : 0;
    }

    tilanux::base::EventLoop m_loop;
    file::TemporaryDirectory m_root {fs::temp_directory_path().string(), "tilanux-locales-test-"};
    std::string m_keyboard;
    std::unique_ptr<LocalesService> m_service;
};

TEST_F(LocalesServiceTest, AcceptsLangWithRegionCategoriesOfGeneratedLocales)
{
    EXPECT_EQ(m_service->checkSystemLocale({"LANG=de_DE.UTF-8"}), "");
    EXPECT_EQ(m_service->checkSystemLocale({"LANG=de_DE.UTF-8", "LC_TIME=de_DE.UTF-8", "LC_PAPER=de_DE.UTF-8"}), "");
}

TEST_F(LocalesServiceTest, RefusesALocaleTheSystemCannotUse)
{
    EXPECT_NE(m_service->checkSystemLocale({}), "") << "LANG is required";
    EXPECT_NE(m_service->checkSystemLocale({"LC_TIME=de_DE.UTF-8"}), "") << "LANG is required";
    EXPECT_NE(m_service->checkSystemLocale({"LANG=wa_BE.UTF-8"}), "") << "supported but not generated";
    EXPECT_NE(m_service->checkSystemLocale({"LANG=xx_XX.UTF-8"}), "");
    EXPECT_NE(m_service->checkSystemLocale({"LANG=de_DE.UTF-8", "LC_ALL=de_DE.UTF-8"}), "");
    EXPECT_NE(m_service->checkSystemLocale({"LANG=de_DE.UTF-8", "LANGUAGE=de"}), "");
    EXPECT_NE(m_service->checkSystemLocale({"LANG=de_DE.UTF-8", "LANG=de_DE.UTF-8"}), "");
    EXPECT_NE(m_service->checkSystemLocale({"LANG"}), "");
    EXPECT_NE(m_service->checkSystemLocale({"LANG=de_DE.UTF-8\nLC_ALL=C"}), "");
    EXPECT_NE(m_service->checkSystemLocale({"LANG=de_DE.UTF-8; reboot"}), "");
}

TEST_F(LocalesServiceTest, AcceptsOnlyLayoutsTheXkbRulesList)
{
    EXPECT_EQ(m_service->checkSystemKeyboard("de", ""), "");
    EXPECT_EQ(m_service->checkSystemKeyboard("de", "nodeadkeys"), "");
    EXPECT_EQ(m_service->checkSystemKeyboard("us", "alt-intl"), "");
    EXPECT_NE(m_service->checkSystemKeyboard("zz", ""), "");
    EXPECT_NE(m_service->checkSystemKeyboard("de", "intl"), "");
    EXPECT_NE(m_service->checkSystemKeyboard("", ""), "");
    EXPECT_NE(m_service->checkSystemKeyboard("de\"", ""), "");
    EXPECT_NE(m_service->checkSystemKeyboard("de", "$(reboot)"), "");
}

TEST_F(LocalesServiceTest, ReplacesOnlyTheLayoutAndVariantOfDebiansKeyboardFile)
{
    ASSERT_TRUE(file::writeAtomically(m_keyboard, kDebianKeyboard));
    ASSERT_EQ(::chmod(m_keyboard.c_str(), 0644), 0);
    std::string error;
    ASSERT_TRUE(m_service->writeSystemKeyboard("de", "nodeadkeys", error)) << error;
    EXPECT_EQ(file::read(m_keyboard), std::optional<std::string>("# KEYBOARD CONFIGURATION FILE\n"
                                                                 "\n"
                                                                 "# Consult the keyboard(5) manual page.\n"
                                                                 "\n"
                                                                 "XKBMODEL=\"pc105\"\n"
                                                                 "XKBLAYOUT=\"de\"\n"
                                                                 "XKBVARIANT=\"nodeadkeys\"\n"
                                                                 "XKBOPTIONS=\"compose:ralt\"\n"
                                                                 "\n"
                                                                 "BACKSPACE=\"guess\"\n"));
    EXPECT_EQ(modeOf(m_keyboard), mode_t(0644));
    EXPECT_FALSE(fs::exists(m_keyboard + ".tilanux-new"));

    ASSERT_TRUE(m_service->writeSystemKeyboard("us", "", error)) << error;
    const std::optional<std::string> text = file::read(m_keyboard);
    ASSERT_TRUE(text);
    EXPECT_NE(text->find("XKBLAYOUT=\"us\"\n"), std::string::npos);
    EXPECT_NE(text->find("XKBVARIANT=\"\"\n"), std::string::npos);
    EXPECT_NE(text->find("XKBMODEL=\"pc105\"\n"), std::string::npos);
}

TEST_F(LocalesServiceTest, WritesTheKeyboardFileWhereThereIsNone)
{
    std::string error;
    ASSERT_TRUE(m_service->writeSystemKeyboard("de", "", error)) << error;
    EXPECT_EQ(file::read(m_keyboard), std::optional<std::string>("XKBLAYOUT=\"de\"\nXKBVARIANT=\"\"\n"));
    EXPECT_EQ(modeOf(m_keyboard), mode_t(0644));
}

TEST_F(LocalesServiceTest, ReportsAKeyboardFileItCannotWrite)
{
    LocalesService::Paths paths;
    paths.keyboard = m_root.path() + "/missing/keyboard";
    LocalesService service(paths);
    std::string error;
    EXPECT_FALSE(service.writeSystemKeyboard("de", "", error));
    EXPECT_NE(error, "");
}
