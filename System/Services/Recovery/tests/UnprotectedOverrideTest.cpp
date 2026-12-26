// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The per-invocation override as APT's hook information carries it, and
// what apt-config reports of APT's configuration files.
#include "UnprotectedOverride.h"

#include <gtest/gtest.h>

#include <string>

using namespace tilanux::recovery;

namespace {

// The hook information of an invocation whose configuration has `lines`
// (already %-encoded as APT writes them) and no package action.
Outcome<UnprotectedOverride> overrideOf(const std::string& lines)
{
    const auto payload = parseAptHookPayload("VERSION 3\nDir=/\n" + lines + "\n");
    EXPECT_TRUE(payload.ok()) << payload.error();
    if (!payload)
        return Failure{payload.error()};
    return unprotectedOverride(payload.value());
}

} // namespace

TEST(UnprotectedOverride, OnlyExactlyTrueRequestsIt)
{
    const auto requested = overrideOf("Tilanux::Recovery::AllowUnprotected=true\n");
    ASSERT_TRUE(requested.ok()) << requested.error();
    EXPECT_EQ(requested.value(), UnprotectedOverride::Requested);

    // APT compares option names ignoring case, and so does the hook.
    const auto anyCase = overrideOf("tilanux::recovery::allowunprotected=true\n");
    ASSERT_TRUE(anyCase.ok()) << anyCase.error();
    EXPECT_EQ(anyCase.value(), UnprotectedOverride::Requested);
}

TEST(UnprotectedOverride, FalseOrAbsentDoesNotRequestIt)
{
    const auto disabled = overrideOf("Tilanux::Recovery::AllowUnprotected=false\n");
    ASSERT_TRUE(disabled.ok()) << disabled.error();
    EXPECT_EQ(disabled.value(), UnprotectedOverride::NotRequested);

    const auto absent = overrideOf("");
    ASSERT_TRUE(absent.ok()) << absent.error();
    EXPECT_EQ(absent.value(), UnprotectedOverride::NotRequested);

    // Another option of the same tree is not the override.
    const auto other = overrideOf("Tilanux::Recovery::AllowUnprotectedLater=true\n");
    ASSERT_TRUE(other.ok()) << other.error();
    EXPECT_EQ(other.value(), UnprotectedOverride::NotRequested);
}

TEST(UnprotectedOverride, AnyOtherValueIsAFailure)
{
    for (const char* value : {"yes", "1", "True", "TRUE", "on", "true%20", "%20true", "no", "0", "maybe",
                              "true;rm%20-rf"}) {
        const auto parsed = overrideOf(std::string("Tilanux::Recovery::AllowUnprotected=") + value + "\n");
        EXPECT_FALSE(parsed.ok()) << value;
        if (!parsed.ok())
            EXPECT_NE(parsed.error().find("exactly true or false"), std::string::npos) << parsed.error();
    }
}

TEST(UnprotectedOverride, ReadsWhetherTheConfigurationFilesSetIt)
{
    const auto unset = parseAptConfigShellOutput("");
    ASSERT_TRUE(unset.ok()) << unset.error();
    EXPECT_FALSE(unset.value());

    for (const char* output : {"ALLOW_UNPROTECTED='true'\n", "ALLOW_UNPROTECTED='false'\n",
                               "ALLOW_UNPROTECTED='it'\\''s'\n", "ALLOW_UNPROTECTED=''\n"}) {
        const auto set = parseAptConfigShellOutput(output);
        ASSERT_TRUE(set.ok()) << output << ": " << set.error();
        EXPECT_TRUE(set.value()) << output;
    }

    for (const char* output : {"ALLOW_UNPROTECTED='true'", "OTHER='true'\n", "ALLOW_UNPROTECTED='\n",
                               "ALLOW_UNPROTECTED='a'\nALLOW_UNPROTECTED='b'\n", "E: Arguments not in pairs\n"})
        EXPECT_FALSE(parseAptConfigShellOutput(output).ok()) << output;
}
