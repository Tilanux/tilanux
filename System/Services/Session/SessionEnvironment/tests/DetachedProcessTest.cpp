// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "SessionEnvironment/Environment.h"
#include "base/Process.h"

#include "base/EventLoop.h"
#include "base/File.h"
#include "tests/support/Wait.h"

#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

using namespace tilanux;

namespace {

class DetachedProcessTest : public ::testing::Test
{
protected:
    std::string read(const std::string &name) const
    {
        return base::file::read(directory + '/' + name).value_or(std::string());
    }

    void write(const std::string &name, const std::string &text) const
    {
        std::ofstream(directory + '/' + name) << text;
    }

    // The trimmed output `script` wrote to `name`, once it has.
    std::string outputOf(const std::string &script, const std::string &name,
                         const core::Environment &environment = {{"PATH", "/usr/bin:/bin"}})
    {
        const std::string path = directory + '/' + name;
        const std::string written = path + ".done";
        EXPECT_GT(base::Process::startDetachedWithEnvironment({"sh", "-c", "{ " + script + "; } > " + path + "; mv " + path + ' ' + written},
                                      directory, core::environmentEntries(environment)),
                  0);
        EXPECT_TRUE(testsupport::waitFor(loop, [&] { return std::filesystem::exists(written); }));
        std::string text = read(name + ".done");
        while (!text.empty() && text.back() == '\n')
            text.pop_back();
        return text;
    }

    base::EventLoop loop;
    base::file::TemporaryDirectory temporary {std::filesystem::temp_directory_path().string()};
    const std::string directory = temporary.path();
};

} // namespace

TEST_F(DetachedProcessTest, protectionIsDropped)
{
    write("score", "-900\n");
    base::dropOomProtection((directory + "/score").c_str());
    EXPECT_EQ(read("score"), "0");
}

TEST_F(DetachedProcessTest, unprotectedScoreStays)
{
    write("zero", "0\n");
    write("raised", "300\n");
    base::dropOomProtection((directory + "/zero").c_str());
    base::dropOomProtection((directory + "/raised").c_str());
    EXPECT_EQ(read("zero"), "0\n");
    EXPECT_EQ(read("raised"), "300\n");

    base::dropOomProtection((directory + "/missing").c_str());
    EXPECT_FALSE(std::filesystem::exists(directory + "/missing"));
}

TEST_F(DetachedProcessTest, raisedScoreIsInheritedUnchanged)
{
    // Raising it needs no privilege; the test cannot go below 0 without one.
    std::ofstream("/proc/self/oom_score_adj") << "250";
    ASSERT_EQ(base::file::read("/proc/self/oom_score_adj"), "250\n");
    EXPECT_EQ(outputOf("cat /proc/self/oom_score_adj", "score"), "250");
}

TEST_F(DetachedProcessTest, programRunsWhereAndAsAsked)
{
    EXPECT_EQ(outputOf("pwd", "directory"), std::filesystem::canonical(directory).string());
    EXPECT_EQ(outputOf("echo \"$ONLY\"; env | grep -c ^HOME=", "environment",
                       {{"PATH", "/usr/bin:/bin"}, {"ONLY", "value"}}),
              "value\n0");
}

TEST_F(DetachedProcessTest, failedStartIsReported)
{
    EXPECT_EQ(base::Process::startDetachedWithEnvironment({"/nonexistent/program"}, directory, {}), -1);
    EXPECT_EQ(base::Process::startDetachedWithEnvironment({"sh", "-c", "true"}, directory + "/missing", {"PATH=/usr/bin:/bin"}), -1);
    EXPECT_EQ(base::Process::startDetachedWithEnvironment({}, directory, {}), -1);
}
