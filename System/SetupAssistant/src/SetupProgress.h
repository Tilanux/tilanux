// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "SetupWorkflow.h"

namespace tilanux::setup {

// The account setup created, or asked AccountsService to create.
struct RecordedAccount
{
    std::string name;
    // Set once AccountsService reported the account it created.
    std::optional<uint32_t> uid;
    // Only while `uid` is unset: creating the account was asked for but its
    // outcome not recorded. The uids AccountsService listed just before the
    // request, ascending, so a restart can tell an account that appeared
    // since from one that already existed (see settleRecordedAccount()).
    std::vector<uint32_t> listedBefore;

    bool operator==(const RecordedAccount&) const = default;
};

// Setup_Progress: the steps whose configuration setup applied and the
// account it created, so a restarted Setup Assistant resumes at the first
// step not recorded complete (Requirement 13.6) and never creates a second
// account (13.7). It holds no password and nothing else the user typed but
// the account name. In the file:
//
//   {"completed":["language","region"],"account":{"name":"ada","uid":1000}}
//
// with "listedBefore" in place of "uid" while creation is unrecorded.
struct SetupProgress
{
    // In step order, without the final step, which completes setup itself.
    std::vector<SetupStep> completed;
    std::optional<RecordedAccount> account;

    bool isCompleted(SetupStep step) const;
    // Records `step`, keeping step order; the final step is never recorded.
    void complete(SetupStep step);
    void forget(SetupStep step);
    // The account is gone, or was never created: forgets it, and the steps
    // that configured it, the account and appearance steps, so both run
    // again for the account created next.
    void forgetAccount();

    bool operator==(const SetupProgress&) const = default;
};

std::string serializeSetupProgress(const SetupProgress& progress);
// The progress the text holds, or none for anything but exactly the format
// serializeSetupProgress() writes: unknown members, wrong
// types, unknown or unordered steps, an account name the shared account
// validation refuses, a uid out of range, both or neither of "uid" and
// "listedBefore", or the account step recorded without an account uid.
std::optional<SetupProgress> parseSetupProgress(std::string_view text);

// The step a restarted assistant shows: the first step `workflow` shows that
// is not recorded complete, the final step once every one is.
SetupStep resumeStep(const SetupProgress& progress, const SetupWorkflow& workflow);

// The progress in memory and the file in the setup user's home that keeps
// it. Changes are written atomically, so a crash leaves the old or the new
// progress, never a part of one; only a change that was written is kept.
class SetupProgressStore
{
public:
    // ~/.local/state/tilanux-setup/progress.json of the user running setup.
    static std::string defaultPath();

    explicit SetupProgressStore(std::string path = defaultPath());

    SetupProgressStore(const SetupProgressStore&) = delete;
    SetupProgressStore& operator=(const SetupProgressStore&) = delete;

    // Reads the file. An absent file is no progress. One that cannot be read,
    // is larger than any progress or is not the format is reported and taken
    // as no progress; it is replaced by the next change recorded.
    std::string load();

    const SetupProgress& progress() const { return m_progress; }

    // Applies `change` and writes the result. On failure nothing changes, in
    // memory or on disk, and the error says so.
    std::string record(const std::function<void(SetupProgress&)>& change);

private:
    std::string m_path;
    SetupProgress m_progress;
};

} // namespace tilanux::setup
