// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "common/Installer.h"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <unistd.h>

using namespace installer;

TEST(Installer, userNames)
{
    EXPECT_TRUE(isValidUserName("reion"));
    EXPECT_TRUE(isValidUserName("_build-2"));
    EXPECT_FALSE(isValidUserName(""));
    EXPECT_FALSE(isValidUserName("Reion"));
    EXPECT_FALSE(isValidUserName("2reion"));
    EXPECT_FALSE(isValidUserName("re ion"));
    EXPECT_FALSE(isValidUserName(std::string(33, 'a')));
}

TEST(Installer, hostNames)
{
    EXPECT_TRUE(isValidHostName("reion-pc"));
    EXPECT_TRUE(isValidHostName("Laptop2"));
    EXPECT_FALSE(isValidHostName("-pc"));
    EXPECT_FALSE(isValidHostName("pc-"));
    EXPECT_FALSE(isValidHostName("my.pc"));
    EXPECT_FALSE(isValidHostName(std::string(64, 'a')));
}

TEST(Installer, suggestions)
{
    EXPECT_EQ(suggestedUserName("Reion Wong"), "reion");
    EXPECT_EQ(suggestedUserName("  Ada  "), "ada");
    EXPECT_EQ(suggestedUserName("Zoë Smith"), "");
    EXPECT_EQ(suggestedUserName("3D Artist"), "");
    EXPECT_EQ(suggestedHostName("reion"), "reion-pc");
    EXPECT_EQ(suggestedHostName("_x"), "x-pc");
    EXPECT_EQ(suggestedHostName(""), "");
}

TEST(Installer, timeZones)
{
    EXPECT_TRUE(isValidTimeZone("Europe/Berlin"));
    EXPECT_TRUE(isValidTimeZone("America/Argentina/Cordoba"));
    EXPECT_TRUE(isValidTimeZone("Etc/UTC"));
    EXPECT_FALSE(isValidTimeZone("UTC"));
    EXPECT_FALSE(isValidTimeZone("../../etc/passwd"));
    EXPECT_FALSE(isValidTimeZone("Europe/../Europe/Berlin"));
    EXPECT_FALSE(isValidTimeZone("Europe/Nowhere"));
}

TEST(Installer, locales)
{
    const std::filesystem::path directory = std::filesystem::temp_directory_path()
            / ("installer-locales-" + std::to_string(::getpid()));
    std::filesystem::create_directories(directory);
    const std::string supported = (directory / "SUPPORTED").string();
    std::ofstream(supported) << "de_DE.UTF-8 UTF-8\nde_DE ISO-8859-1\nzh_TW.UTF-8 UTF-8\nsr_RS@latin UTF-8\n";

    EXPECT_TRUE(isValidLocale("de_DE.UTF-8", supported));
    EXPECT_TRUE(isValidLocale("zh_TW.UTF-8", supported));
    EXPECT_TRUE(isValidLocale("sr_RS@latin", supported));
    EXPECT_FALSE(isValidLocale("de_DE", supported));
    EXPECT_FALSE(isValidLocale("fr_FR.UTF-8", supported));
    EXPECT_FALSE(isValidLocale("", supported));
    EXPECT_FALSE(isValidLocale("de_DE.UTF-8 UTF-8", supported));
    EXPECT_TRUE(isValidLocale("ja_JP.UTF-8"));
    std::filesystem::remove_all(directory);
}
