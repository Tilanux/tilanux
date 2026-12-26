// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Setup_Progress: its file format, read strictly; the step a restarted
// assistant resumes at; and the rule that settles a recorded account
// against the accounts AccountsService lists, so setup never creates a
// second account.

#include "FirstAccount.h"
#include "SetupProgress.h"
#include "SetupWorkflow.h"

#include "base/File.h"

#include <gtest/gtest.h>

#include <sys/stat.h>
#include <unistd.h>

#include <string>
#include <vector>

using namespace tilanux;
using namespace tilanux::setup;

namespace {

SetupProgress fullProgress()
{
    SetupProgress progress;
    progress.complete(SetupStep::Language);
    progress.complete(SetupStep::Region);
    progress.complete(SetupStep::Account);
    progress.account = RecordedAccount {"ada", 1000, {}};
    return progress;
}

} // namespace

TEST(SetupProgress, RoundTripsThroughItsFile)
{
    const SetupProgress progress = fullProgress();
    const std::string text = serializeSetupProgress(progress);
    EXPECT_EQ(text, R"({"completed":["language","region","account"],"account":{"name":"ada","uid":1000}})"
                    "\n");
    EXPECT_EQ(parseSetupProgress(text), progress);

    SetupProgress requested;
    requested.complete(SetupStep::Network);
    requested.account = RecordedAccount {"ada", std::nullopt, {1000, 1001}};
    const std::string requestedText = serializeSetupProgress(requested);
    EXPECT_EQ(requestedText, R"({"completed":["network"],"account":{"name":"ada","listedBefore":[1000,1001]}})"
                             "\n");
    EXPECT_EQ(parseSetupProgress(requestedText), requested);

    EXPECT_EQ(parseSetupProgress(serializeSetupProgress({})), SetupProgress {});
}

TEST(SetupProgress, KeepsStepsInOrderAndNeverRecordsTheFinalStep)
{
    SetupProgress progress;
    progress.complete(SetupStep::Appearance);
    progress.complete(SetupStep::Language);
    progress.complete(SetupStep::Language);
    progress.complete(SetupStep::Final);
    EXPECT_EQ(progress.completed, (std::vector<SetupStep> {SetupStep::Language, SetupStep::Appearance}));
    progress.forget(SetupStep::Language);
    EXPECT_EQ(progress.completed, (std::vector<SetupStep> {SetupStep::Appearance}));
}

TEST(SetupProgress, ForgettingTheAccountReopensTheStepsThatConfiguredIt)
{
    SetupProgress progress = fullProgress();
    progress.complete(SetupStep::DateTime);
    progress.complete(SetupStep::Appearance);
    progress.forgetAccount();
    EXPECT_FALSE(progress.account);
    EXPECT_EQ(progress.completed,
              (std::vector<SetupStep> {SetupStep::Language, SetupStep::Region, SetupStep::DateTime}));
}

TEST(SetupProgress, RejectsAnythingButItsFormat)
{
    const char* const rejected[] = {
            "",
            "null",
            "[]",
            "{}",
            R"({"completed":"language"})",
            R"({"completed":[],"extra":1})",
            R"({"completed":["final"]})",
            R"({"completed":["Language"]})",
            R"({"completed":[1]})",
            R"({"completed":["region","language"]})",
            R"({"completed":["language","language"]})",
            R"({"completed":[],"account":null})",
            R"({"completed":[],"account":{"uid":1000}})",
            R"({"completed":[],"account":{"name":"ada"}})",
            R"({"completed":[],"account":{"name":"ada","uid":1000,"listedBefore":[]}})",
            R"({"completed":[],"account":{"name":"ada","uid":-1}})",
            R"({"completed":[],"account":{"name":"ada","uid":1000.5}})",
            R"({"completed":[],"account":{"name":"ada","uid":4294967295}})",
            R"({"completed":[],"account":{"name":"ada","uid":"1000"}})",
            R"({"completed":[],"account":{"name":"ada","uid":1000,"password":"x"}})",
            R"({"completed":[],"account":{"name":"Ada","uid":1000}})",
            R"({"completed":[],"account":{"name":"root","uid":0}})",
            R"({"completed":[],"account":{"name":"ada","listedBefore":[1001,1000]}})",
            R"({"completed":[],"account":{"name":"ada","listedBefore":[1000,1000]}})",
            R"({"completed":[],"account":{"name":"ada","listedBefore":[true]}})",
            // The account step completes only with the account's uid.
            R"({"completed":["account"]})",
            R"({"completed":["account"],"account":{"name":"ada","listedBefore":[]}})",
            R"({"completed":[]} trailing)",
    };
    for (const char* text : rejected)
        EXPECT_FALSE(parseSetupProgress(text)) << text;
}

TEST(SetupProgress, ResumesAtTheFirstStepNotRecordedComplete)
{
    SetupWorkflow withNetwork(NetworkDevices::Present);
    SetupWorkflow withoutNetwork(NetworkDevices::Absent);
    SetupProgress progress;
    EXPECT_EQ(resumeStep(progress, withNetwork), SetupStep::Language);

    progress.complete(SetupStep::Language);
    progress.complete(SetupStep::Region);
    EXPECT_EQ(resumeStep(progress, withNetwork), SetupStep::Network);
    // The network step is not shown without a device.
    EXPECT_EQ(resumeStep(progress, withoutNetwork), SetupStep::Account);

    // A step left incomplete earlier comes first, whatever was done after it.
    progress.complete(SetupStep::DateTime);
    progress.complete(SetupStep::Appearance);
    progress.complete(SetupStep::Network);
    EXPECT_EQ(resumeStep(progress, withNetwork), SetupStep::Account);

    progress.complete(SetupStep::Account);
    EXPECT_EQ(resumeStep(progress, withNetwork), SetupStep::Final);

    SetupWorkflow workflow(NetworkDevices::Absent);
    EXPECT_FALSE(workflow.resume(SetupStep::Network));
    EXPECT_EQ(workflow.step(), SetupStep::Language);
    EXPECT_TRUE(workflow.resume(SetupStep::DateTime));
    EXPECT_EQ(workflow.step(), SetupStep::DateTime);
    EXPECT_EQ(workflow.previous(), SetupStep::Account);
}

TEST(RecordedAccount, IsNeverCreatedTwice)
{
    // Nothing recorded: the account step creates it.
    EXPECT_EQ(settleRecordedAccount(std::nullopt, {1000}).state, RecordedAccountState::None);

    // Recorded and listed: it exists, and no other is created.
    const RecordedAccount created {"ada", 1001, {}};
    const RecordedAccountSettlement listed = settleRecordedAccount(created, {1000, 1001});
    EXPECT_EQ(listed.state, RecordedAccountState::Listed);
    EXPECT_EQ(listed.uid, 1001u);

    // Recorded but no longer listed, as after a deletion: not created.
    EXPECT_EQ(settleRecordedAccount(created, {1000}).state, RecordedAccountState::Gone);
}

TEST(RecordedAccount, ACreationNotRecordedIsTheAccountThatAppearedSince)
{
    const RecordedAccount requested {"ada", std::nullopt, {1000}};
    // The request never got through.
    EXPECT_EQ(settleRecordedAccount(requested, {1000}).state, RecordedAccountState::Gone);
    // It did, and setup stopped before recording the uid.
    const RecordedAccountSettlement appeared = settleRecordedAccount(requested, {1000, 1001});
    EXPECT_EQ(appeared.state, RecordedAccountState::AppearedUnrecorded);
    EXPECT_EQ(appeared.uid, 1001u);
    // An account listed before the request is never taken for it.
    EXPECT_EQ(settleRecordedAccount(RecordedAccount {"ada", std::nullopt, {1000, 1001}}, {1000, 1001}).state,
              RecordedAccountState::Gone);
    // Several appeared: setup cannot tell which is its own.
    EXPECT_EQ(settleRecordedAccount(requested, {1000, 1001, 1002}).state, RecordedAccountState::Ambiguous);
}

TEST(SetupProgressStore, RecordsAtomicallyAndKeepsOnlyWhatWasWritten)
{
    base::file::TemporaryDirectory directory(testing::TempDir(), "setup-progress");
    ASSERT_TRUE(directory.isValid());
    const std::string path = directory.path() + "/state/tilanux-setup/progress.json";

    SetupProgressStore store(path);
    // No file yet: no progress, and no error.
    EXPECT_EQ(store.load(), "");
    EXPECT_EQ(store.progress(), SetupProgress {});
    EXPECT_EQ(store.record([](SetupProgress& progress) { progress.complete(SetupStep::Language); }), "");
    EXPECT_EQ(base::file::read(path), serializeSetupProgress(store.progress()));

    SetupProgressStore restarted(path);
    EXPECT_EQ(restarted.load(), "");
    EXPECT_EQ(restarted.progress(), store.progress());

    // A file not in the format is reported and taken as no progress.
    ASSERT_TRUE(base::file::writeAtomically(path, R"({"completed":["language"],"password":"secret"})"));
    SetupProgressStore damaged(path);
    EXPECT_NE(damaged.load(), "");
    EXPECT_EQ(damaged.progress(), SetupProgress {});

    // Nothing changes when the change cannot be written.
    if (geteuid() != 0) {
        ASSERT_EQ(chmod((directory.path() + "/state/tilanux-setup").c_str(), 0500), 0);
        EXPECT_NE(restarted.record([](SetupProgress& progress) { progress.complete(SetupStep::Region); }), "");
        EXPECT_FALSE(restarted.progress().isCompleted(SetupStep::Region));
        ASSERT_EQ(chmod((directory.path() + "/state/tilanux-setup").c_str(), 0700), 0);
    }
}
