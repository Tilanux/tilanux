// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

#include "tilanux/accounts/AccountValidation.h"

using namespace tilanux::accounts;

namespace {

// A passwd and a group file of their own, as Debian's base-passwd and a
// package's system user leave them, beside a regular user.
class AccountValidationTest : public testing::Test
{
protected:
    void SetUp() override
    {
        m_directory = std::filesystem::temp_directory_path()
                / ("account-validation-" + std::to_string(::getpid()));
        std::filesystem::create_directories(m_directory);
        m_database.passwd = (m_directory / "passwd").string();
        m_database.group = (m_directory / "group").string();
        std::ofstream(m_database.passwd) << "root:x:0:0:root:/root:/bin/bash\n"
                                            "daemon:x:1:1:daemon:/usr/sbin:/usr/sbin/nologin\n"
                                            "messagebus:x:101:101::/nonexistent:/usr/sbin/nologin\n"
                                            "nobody:x:65534:65534:nobody:/nonexistent:/usr/sbin/nologin\n"
                                            "odd:x:none:none::/:/bin/false\n"
                                            "reion:x:1000:1000:Reion Wong,,,:/home/reion:/bin/bash\n";
        std::ofstream(m_database.group) << "root:x:0:\n"
                                           "sudo:x:27:reion\n"
                                           "nogroup:x:65534:\n"
                                           "reion:x:1000:\n"
                                           "builders:x:1001:reion\n";
    }

    void TearDown() override { std::filesystem::remove_all(m_directory); }

    std::filesystem::path m_directory;
    AccountDatabase m_database;
};

} // namespace

TEST_F(AccountValidationTest, UserNameFormat)
{
    EXPECT_EQ(checkNewUserName("ada", m_database), UserNameProblem::None);
    EXPECT_EQ(checkNewUserName("_build-2", m_database), UserNameProblem::None);
    EXPECT_EQ(checkNewUserName("a", m_database), UserNameProblem::None);
    EXPECT_EQ(checkNewUserName("", m_database), UserNameProblem::Empty);
    EXPECT_EQ(checkNewUserName("Ada", m_database), UserNameProblem::InvalidStart);
    EXPECT_EQ(checkNewUserName("2ada", m_database), UserNameProblem::InvalidStart);
    EXPECT_EQ(checkNewUserName("-ada", m_database), UserNameProblem::InvalidStart);
    EXPECT_EQ(checkNewUserName("aDa", m_database), UserNameProblem::InvalidCharacters);
    EXPECT_EQ(checkNewUserName("a da", m_database), UserNameProblem::InvalidCharacters);
    EXPECT_EQ(checkNewUserName("a.da", m_database), UserNameProblem::InvalidCharacters);
    EXPECT_EQ(checkNewUserName("ad$", m_database), UserNameProblem::InvalidCharacters);
    EXPECT_EQ(checkNewUserName("zoë", m_database), UserNameProblem::InvalidCharacters);
    EXPECT_EQ(checkNewUserName(std::string_view("ad\0a", 4), m_database), UserNameProblem::InvalidCharacters);
}

TEST_F(AccountValidationTest, UserNameLength)
{
    EXPECT_EQ(checkNewUserName(std::string(kMaximumUserNameLength, 'a'), m_database), UserNameProblem::None);
    EXPECT_EQ(checkNewUserName(std::string(kMaximumUserNameLength + 1, 'a'), m_database), UserNameProblem::TooLong);
    EXPECT_EQ(kMaximumUserNameLength, 32u);
}

TEST_F(AccountValidationTest, SystemNamesAreReserved)
{
    for (const char* name : {"root", "daemon", "messagebus", "nobody", "odd", "sudo", "nogroup"})
        EXPECT_EQ(checkNewUserName(name, m_database), UserNameProblem::Reserved) << name;
    // Regular accounts and groups are the creating service's to refuse as
    // duplicates.
    EXPECT_EQ(checkNewUserName("reion", m_database), UserNameProblem::None);
    EXPECT_EQ(checkNewUserName("builders", m_database), UserNameProblem::None);
}

TEST_F(AccountValidationTest, FixedNamesAreReservedWithoutTheDatabases)
{
    std::ofstream(m_database.passwd, std::ios::trunc) << "";
    std::ofstream(m_database.group, std::ios::trunc) << "";
    EXPECT_EQ(checkNewUserName("root", m_database), UserNameProblem::Reserved);
    EXPECT_EQ(checkNewUserName("nobody", m_database), UserNameProblem::Reserved);
    EXPECT_EQ(checkNewUserName("daemon", m_database), UserNameProblem::None);
}

TEST_F(AccountValidationTest, UnreadableDatabasesReserveEveryName)
{
    AccountDatabase missingPasswd = m_database;
    missingPasswd.passwd = (m_directory / "missing").string();
    EXPECT_EQ(checkNewUserName("ada", missingPasswd), UserNameProblem::Reserved);
    AccountDatabase missingGroup = m_database;
    missingGroup.group = (m_directory / "missing").string();
    EXPECT_EQ(checkNewUserName("ada", missingGroup), UserNameProblem::Reserved);
    // The format is judged first.
    EXPECT_EQ(checkNewUserName("Ada", missingPasswd), UserNameProblem::InvalidStart);
}

TEST(AccountValidation, UniversalPasswordRequirements)
{
    EXPECT_EQ(checkNewPassword("secret"), PasswordProblem::None);
    EXPECT_EQ(checkNewPassword(" "), PasswordProblem::None);
    EXPECT_EQ(checkNewPassword("pass:word"), PasswordProblem::None);
    EXPECT_EQ(checkNewPassword("two\nlines"), PasswordProblem::None);
    EXPECT_EQ(checkNewPassword("pässwörd"), PasswordProblem::None);
    EXPECT_EQ(checkNewPassword(""), PasswordProblem::Empty);
    EXPECT_EQ(checkNewPassword(std::string_view("se\0cret", 7)), PasswordProblem::NullCharacter);
}

TEST(AccountValidation, OfflineInstallationPasswordRestrictions)
{
    EXPECT_EQ(checkOfflineInstallationPassword("secret"), PasswordProblem::None);
    EXPECT_EQ(checkOfflineInstallationPassword("pässwörd"), PasswordProblem::None);
    EXPECT_EQ(checkOfflineInstallationPassword("pass:word"), PasswordProblem::OfflineInstallationSeparator);
    EXPECT_EQ(checkOfflineInstallationPassword("two\nlines"), PasswordProblem::OfflineInstallationSeparator);
    EXPECT_EQ(checkOfflineInstallationPassword("carriage\rreturn"), PasswordProblem::OfflineInstallationSeparator);
    // The universal requirements first.
    EXPECT_EQ(checkOfflineInstallationPassword(""), PasswordProblem::Empty);
    EXPECT_EQ(checkOfflineInstallationPassword(std::string_view("a\0:", 3)), PasswordProblem::NullCharacter);
}

TEST(AccountValidation, SuggestionsAreWellFormed)
{
    EXPECT_EQ(suggestedUserName("Reion Wong"), "reion");
    EXPECT_EQ(suggestedUserName("3D Artist"), "");
    EXPECT_EQ(suggestedUserName(std::string(kMaximumUserNameLength + 1, 'a')), "");
    EXPECT_EQ(suggestedHostName("reion"), "reion-pc");
    EXPECT_TRUE(isValidHostName(suggestedHostName("reion")));
}
