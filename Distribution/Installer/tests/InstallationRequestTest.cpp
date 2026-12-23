// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "AccountCreation.h"
#include "contracts/InstallationRequest.h"
#include "tilanux/accounts/AccountValidation.h"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <unistd.h>
#include <vector>

using namespace installer;
using namespace tilanux::accounts;

// The account of an installation request, as the service checks it before
// creating it offline with useradd and chpasswd.
TEST(Installer, accountRequests)
{
    const std::filesystem::path directory = std::filesystem::temp_directory_path()
            / ("installer-accounts-" + std::to_string(::getpid()));
    std::filesystem::create_directories(directory);
    AccountDatabase database {(directory / "passwd").string(), (directory / "group").string()};
    std::ofstream(database.passwd) << "root:x:0:0:root:/root:/bin/bash\n"
                                      "messagebus:x:101:101::/nonexistent:/usr/sbin/nologin\n"
                                      "user:x:1000:1000:Live session user,,,:/home/user:/bin/bash\n";
    std::ofstream(database.group) << "root:x:0:\nsudo:x:27:user\nuser:x:1000:\n";

    const Options valid {"/dev/sda", "Reion Wong", "reion", "secret", "reion-pc", "Asia/Singapore"};
    EXPECT_EQ(accountProblem(valid, database), "");
    Options options = valid;
    options.userName = "_build-2";
    EXPECT_EQ(accountProblem(options, database), "");
    options.userName = std::string(32, 'a');
    EXPECT_EQ(accountProblem(options, database), "");
    options.password = "pässwörd with spaces";
    EXPECT_EQ(accountProblem(options, database), "");

    for (const std::string& name : std::vector<std::string> {"", "Reion", "2reion", "re ion", std::string(33, 'a'),
                                                             "root", "messagebus", "nobody", "sudo"}) {
        options = valid;
        options.userName = name;
        EXPECT_EQ(accountProblem(options, database), "Not a user name that can be used: " + name) << name;
    }
    for (const std::string& password : std::vector<std::string> {"", "pass:word", "two\nlines", "carriage\rreturn",
                                                                 std::string("nul\0l", 5)}) {
        options = valid;
        options.password = password;
        EXPECT_EQ(accountProblem(options, database), "Not a password that can be set");
    }
    options = valid;
    options.fullName = "  ";
    EXPECT_EQ(accountProblem(options, database), "Not a valid full name");
    options.fullName = "\xff";
    EXPECT_EQ(accountProblem(options, database), "Not a valid full name");

    // Without its databases the service creates no account.
    std::filesystem::remove_all(directory);
    EXPECT_EQ(accountProblem(valid, database), "Not a user name that can be used: reion");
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

TEST(Installer, optionsRoundTrip)
{
    const Options options {"/dev/sda", "Reion Wong", "reion", "secret", "reion-pc", "Asia/Singapore"};
    const std::optional<Options> back = optionsFromMap(toMap(options));
    ASSERT_TRUE(back);
    EXPECT_EQ(back->disk, options.disk);
    EXPECT_EQ(back->fullName, options.fullName);
    EXPECT_EQ(back->password, options.password);
    EXPECT_EQ(back->timeZone, options.timeZone);

    tilanux::base::dbus::VariantMap partial = toMap(options);
    partial.erase("hostName");
    EXPECT_FALSE(optionsFromMap(partial));
    partial = toMap(options);
    partial["disk"] = tilanux::base::dbus::Variant(uint32_t(1));
    EXPECT_FALSE(optionsFromMap(partial));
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

TEST(Installer, languageOption)
{
    Options options {"/dev/sda", "Reion Wong", "reion", "secret", "reion-pc", "Asia/Singapore"};
    EXPECT_FALSE(toMap(options).contains("language"));
    EXPECT_EQ(optionsFromMap(toMap(options))->language, "");

    options.language = "de_DE.UTF-8";
    tilanux::base::dbus::VariantMap map = toMap(options);
    EXPECT_EQ(optionsFromMap(map)->language, "de_DE.UTF-8");
    map["language"] = tilanux::base::dbus::Variant(true);
    EXPECT_FALSE(optionsFromMap(map));
}

TEST(Installer, pictureOption)
{
    Options options {"/dev/sda", "Reion Wong", "reion", "secret", "reion-pc", "Asia/Singapore"};
    EXPECT_FALSE(toMap(options).contains("picture"));
    EXPECT_EQ(optionsFromMap(toMap(options))->picture, "");

    options.picture = "city-night.jpg";
    tilanux::base::dbus::VariantMap map = toMap(options);
    EXPECT_EQ(optionsFromMap(map)->picture, "city-night.jpg");
    map["picture"] = tilanux::base::dbus::Variant(true);
    EXPECT_FALSE(optionsFromMap(map));

    EXPECT_TRUE(isValidPictureName("city-night.jpg"));
    EXPECT_FALSE(isValidPictureName(""));
    EXPECT_FALSE(isValidPictureName(".."));
    EXPECT_FALSE(isValidPictureName(".hidden.jpg"));
    EXPECT_FALSE(isValidPictureName("../../etc/shadow"));
    EXPECT_FALSE(isValidPictureName("a/b.jpg"));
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
