// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "contracts/InstallationRequest.h"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <unistd.h>

using namespace installer;

TEST(Installer, optionsRoundTrip)
{
    Options options;
    options.disk = "/dev/sda";
    options.snapshot = "revision";
    options.languageHint = "de_DE.UTF-8";
    options.keyboardHint = "de";
    options.payloadPath = "/run/live/medium/system/filesystem.squashfs";
    options.payloadDigest = "abc123";
    const std::optional<Options> back = optionsFromMap(toMap(options));
    ASSERT_TRUE(back);
    EXPECT_EQ(back->disk, options.disk);
    EXPECT_EQ(back->snapshot, options.snapshot);
    EXPECT_EQ(back->languageHint, options.languageHint);
    EXPECT_EQ(back->keyboardHint, options.keyboardHint);
    EXPECT_EQ(back->payloadPath, options.payloadPath);
    EXPECT_EQ(back->payloadDigest, options.payloadDigest);
    EXPECT_FALSE(back->manual);

    // disk and snapshot identify the reviewed destination and are required.
    tilanux::base::dbus::VariantMap partial = toMap(options);
    partial.erase("disk");
    EXPECT_FALSE(optionsFromMap(partial));
    partial = toMap(options);
    partial.erase("snapshot");
    EXPECT_FALSE(optionsFromMap(partial));
    partial = toMap(options);
    partial["disk"] = tilanux::base::dbus::Variant(uint32_t(1));
    EXPECT_FALSE(optionsFromMap(partial));
}

TEST(Installer, carriesNoPersonalFields)
{
    Options options;
    options.disk = "/dev/sda";
    options.snapshot = "revision";
    const tilanux::base::dbus::VariantMap map = toMap(options);
    // The request carries no account, password, picture, host name, time zone
    // or installed-system language.
    for (const char* key : {"fullName", "userName", "password", "picture", "hostName", "timeZone", "language"})
        EXPECT_FALSE(map.contains(key)) << key;
}

TEST(Installer, explicitManualMode)
{
    Options options;
    options.disk = "/dev/sda";
    options.snapshot = "revision";
    options.manual = true;
    auto map = toMap(options);
    EXPECT_FALSE(optionsFromMap(map));
    map["partitioning"] = tilanux::base::dbus::Variant(tilanux::base::dbus::VariantMap{});
    EXPECT_FALSE(optionsFromMap(map));
    map.erase("manual");
    EXPECT_FALSE(optionsFromMap(map));
    options.partitioning["newTable"] = tilanux::base::dbus::Variant(true);
    ASSERT_TRUE(optionsFromMap(toMap(options)));
    options.manual = false;
    EXPECT_FALSE(optionsFromMap(toMap(options)));
}

TEST(Installer, hintsAndPayloadAreOptional)
{
    Options options;
    options.disk = "/dev/sda";
    options.snapshot = "revision";
    // Absent hints and payload serialise to nothing and parse back empty.
    const tilanux::base::dbus::VariantMap map = toMap(options);
    for (const char* key : {"languageHint", "keyboardHint", "payloadPath", "payloadDigest"})
        EXPECT_FALSE(map.contains(key)) << key;
    const std::optional<Options> back = optionsFromMap(map);
    ASSERT_TRUE(back);
    EXPECT_TRUE(back->languageHint.empty());
    EXPECT_TRUE(back->keyboardHint.empty());
    EXPECT_TRUE(back->payloadPath.empty());
    EXPECT_TRUE(back->payloadDigest.empty());

    // A present hint of the wrong type is rejected.
    options.languageHint = "de_DE.UTF-8";
    tilanux::base::dbus::VariantMap wrong = toMap(options);
    wrong["languageHint"] = tilanux::base::dbus::Variant(true);
    EXPECT_FALSE(optionsFromMap(wrong));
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
