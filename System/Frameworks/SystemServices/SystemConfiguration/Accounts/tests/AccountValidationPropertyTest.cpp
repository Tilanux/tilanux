// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Property-based checks for the one account-creation validation, mapping
// one-to-one to the design's correctness properties:
//   Property 7  Account validation rules.
//   Property 8  Transport restriction is not universal.
// Each property re-derives the documented rule independently; the validator is
// never asked to define its own oracle. RapidCheck runs at least 100 generated
// cases per property (its default).

// gtest first: rapidcheck/gtest.h expands gtest's FAIL() and names ::testing::
// at its own definition point.
#include <gtest/gtest.h>

#include <rapidcheck/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include <unistd.h>

#include "tilanux/accounts/AccountValidation.h"

using namespace tilanux::accounts;

namespace {

// A controlled account database, so "reserved" is deterministic: base-passwd's
// superuser and unprivileged account, a package system user and group (ids
// below 1000 or exactly 65534, or a non-numeric id), beside a regular user and
// group (ids at and above 1000). The property writes these exact bytes to the
// fixture files and the oracle reads the same constants, so the two agree by
// construction.
const std::string kPasswd = "root:x:0:0:root:/root:/bin/bash\n"
                            "daemon:x:1:1:daemon:/usr/sbin:/usr/sbin/nologin\n"
                            "messagebus:x:101:101::/nonexistent:/usr/sbin/nologin\n"
                            "nobody:x:65534:65534:nobody:/nonexistent:/usr/sbin/nologin\n"
                            "odd:x:none:none::/:/bin/false\n"
                            "reion:x:1000:1000:Reion Wong,,,:/home/reion:/bin/bash\n";
const std::string kGroup = "root:x:0:\n"
                           "sudo:x:27:reion\n"
                           "nogroup:x:65534:\n"
                           "reion:x:1000:\n"
                           "builders:x:1001:reion\n";

// Property 7 oracle. The documented user-name format: a lower-case ASCII letter
// or "_" first; lower-case ASCII letters, digits, "-" and "_" after; no longer
// than useradd's limit.
bool nameHasValidFormat(std::string_view name)
{
    if (name.empty() || name.size() > kMaximumUserNameLength)
        return false;
    const auto isLowerAscii = [](char c) { return c >= 'a' && c <= 'z'; };
    if (!isLowerAscii(name.front()) && name.front() != '_')
        return false;
    for (const char c : name) {
        const bool allowed = isLowerAscii(c) || (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!allowed)
            return false;
    }
    return true;
}

// A passwd/group id field names a system entry when it is absent, not a plain
// decimal number, below 1000, or exactly 65534 -- the range useradd keeps for
// the system. This matches base::strings::toNumber<unsigned> for the decimal
// ids the fixture uses (a non-numeric field parses to nothing, hence system).
bool idFieldIsSystem(std::string_view field)
{
    if (field.empty())
        return true;
    unsigned long long value = 0;
    for (const char c : field) {
        if (c < '0' || c > '9')
            return true;
        value = value * 10 + static_cast<unsigned long long>(c - '0');
        if (value > 1'000'000)
            value = 1'000'000; // Still above the regular threshold; classification holds.
    }
    return value < 1000 || value == 65534;
}

// Mirrors listsSystemEntry: the first colon-separated line whose first field is
// the name decides, a line needs at least three fields, and empty fields are
// kept (KeepEmptyParts). A name absent from the file reserves nothing.
bool databaseReservesName(std::string_view content, std::string_view name)
{
    size_t lineStart = 0;
    while (lineStart <= content.size()) {
        const size_t newline = content.find('\n', lineStart);
        const std::string_view line = content.substr(
            lineStart, newline == std::string_view::npos ? std::string_view::npos : newline - lineStart);

        std::vector<std::string_view> fields;
        size_t fieldStart = 0;
        while (true) {
            const size_t colon = line.find(':', fieldStart);
            fields.push_back(line.substr(
                fieldStart, colon == std::string_view::npos ? std::string_view::npos : colon - fieldStart));
            if (colon == std::string_view::npos)
                break;
            fieldStart = colon + 1;
        }
        if (fields.size() >= 3 && fields[0] == name)
            return idFieldIsSystem(fields[2]);

        if (newline == std::string_view::npos)
            break;
        lineStart = newline + 1;
    }
    return false;
}

// Reserved: the fixed base-passwd names, or a system entry in either database.
bool nameIsReserved(std::string_view name)
{
    return name == "root" || name == "nobody" || databaseReservesName(kPasswd, name)
        || databaseReservesName(kGroup, name);
}

// Property 8 oracle. The chpasswd line "name:password\n" is corrupted by the
// field separator ":" or by any line terminator. The design names ":" and "\n";
// the validator and its regression tests also guard "\r", since a carriage
// return terminates a line for chpasswd's parser, so the separator set here is
// ":\r\n".
bool containsTransportSeparator(std::string_view password)
{
    return password.find_first_of(":\r\n") != std::string_view::npos;
}

// Names drawn from the valid alphabet (so accepted cases are actually hit, with
// lengths that run past the limit), the fixture's reserved and regular entries
// (so both the reserved and the accepted branches are reached), and arbitrary
// strings (so malformed names are covered).
rc::Gen<std::string> userNameCandidate()
{
    static const std::string startAlphabet = "abcdefghijklmnopqrstuvwxyz_";
    static const std::string bodyAlphabet = startAlphabet + "0123456789-";
    static const std::vector<std::string> databaseNames = {
        "root", "nobody", "daemon", "messagebus", "odd", "sudo", "nogroup", "reion", "builders"};

    const auto wellFormed = rc::gen::apply(
        [](char first, const std::string& rest) { return std::string(1, first) + rest; },
        rc::gen::elementOf(startAlphabet),
        rc::gen::container<std::string>(rc::gen::elementOf(bodyAlphabet)));

    return rc::gen::oneOf(rc::gen::arbitrary<std::string>(), wellFormed,
                          rc::gen::elementOf(databaseNames));
}

// Arbitrary passwords, including the empty string, an embedded NUL, the field
// and line separators and a non-ASCII byte, so every branch of the universal
// rule is exercised.
rc::Gen<std::string> arbitraryPassword()
{
    static const std::string alphabet = [] {
        std::string a = "abcXYZ019 \t:/@!";
        a.push_back('\n');
        a.push_back('\r');
        a.push_back('\0');
        a.push_back('\xc3');
        a.push_back('\xa4');
        return a;
    }();
    return rc::gen::oneOf(rc::gen::container<std::string>(rc::gen::elementOf(alphabet)),
                          rc::gen::arbitrary<std::string>());
}

// Passwords valid under checkNewPassword by construction: non-empty and free of
// NUL. The field and line separators appear often, so both branches of the
// offline rule are reached.
rc::Gen<std::string> validPassword()
{
    static const std::string alphabet = [] {
        std::string a = "abcXYZ019 \t:/@!";
        a.push_back('\n');
        a.push_back('\r');
        a.push_back('\xc3');
        a.push_back('\xa4');
        return a;
    }();
    return rc::gen::nonEmpty(rc::gen::container<std::string>(rc::gen::elementOf(alphabet)));
}

// The controlled database, written once around each generated case.
class AccountReservationFixture : public testing::Test
{
protected:
    void SetUp() override
    {
        m_directory = std::filesystem::temp_directory_path()
                / ("account-validation-property-" + std::to_string(::getpid()));
        std::filesystem::create_directories(m_directory);
        m_database.passwd = (m_directory / "passwd").string();
        m_database.group = (m_directory / "group").string();
        std::ofstream(m_database.passwd) << kPasswd;
        std::ofstream(m_database.group) << kGroup;
    }

    void TearDown() override { std::filesystem::remove_all(m_directory); }

    std::filesystem::path m_directory;
    AccountDatabase m_database;
};

} // namespace

// Property 7, user names: checkNewUserName accepts a name exactly when it has a
// valid format and is not reserved.
// Validates: Requirements 15.1, 15.7
RC_GTEST_FIXTURE_PROP(AccountReservationFixture, UserNameAcceptedExactlyWhenRulesHold, ())
{
    const std::string name = *userNameCandidate();
    const bool accepted = checkNewUserName(name, m_database) == UserNameProblem::None;
    const bool satisfiesRules = nameHasValidFormat(name) && !nameIsReserved(name);
    RC_ASSERT(accepted == satisfiesRules);
}

// Property 7, passwords: checkNewPassword accepts a password exactly when it is
// non-empty and contains no NUL.
// Validates: Requirements 15.1, 15.3
RC_GTEST_PROP(AccountValidationProperties, PasswordAcceptedExactlyWhenNonEmptyAndNulFree, ())
{
    const std::string password = *arbitraryPassword();
    const bool accepted = checkNewPassword(password) == PasswordProblem::None;
    const bool satisfiesRules = !password.empty() && password.find('\0') == std::string::npos;
    RC_ASSERT(accepted == satisfiesRules);
}

// Property 8: a valid password carrying a chpasswd separator is accepted by the
// universal check yet rejected by the offline-installation check; without a
// separator both accept it.
// Validates: Requirements 15.3, 15.7
RC_GTEST_PROP(AccountValidationProperties, OfflineRestrictionIsNotUniversal, ())
{
    const std::string password = *validPassword();
    // Valid by construction, so the universal check must accept it either way.
    RC_ASSERT(checkNewPassword(password) == PasswordProblem::None);

    const PasswordProblem offline = checkOfflineInstallationPassword(password);
    if (containsTransportSeparator(password))
        RC_ASSERT(offline == PasswordProblem::OfflineInstallationSeparator);
    else
        RC_ASSERT(offline == PasswordProblem::None);
}
