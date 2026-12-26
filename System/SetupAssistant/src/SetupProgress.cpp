// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "SetupProgress.h"

#include "base/File.h"
#include "base/I18n.h"
#include "base/JSON.h"
#include "base/Paths.h"
#include "tilanux/accounts/AccountValidation.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <sys/stat.h>
#include <utility>

using tilanux::i18n::format;
using tilanux::i18n::tr;
namespace json = tilanux::base::json;

namespace tilanux::setup {

// Far above any progress: seven steps and a few hundred listed accounts.
static constexpr off_t kMaximumFileSize = 64 * 1024;
// uid_t's largest value is (uid_t)-1, which names no account.
static constexpr double kMaximumUid = 4294967294.0;

namespace {

std::string withError(const char* message, int error)
{
    return format(message, {{"error", std::strerror(error)}});
}

struct StepName
{
    SetupStep step;
    const char* name;
};

// The final step is absent: it is never recorded.
constexpr StepName kStepNames[] {
        {SetupStep::Language, "language"}, {SetupStep::Region, "region"},
        {SetupStep::Network, "network"},   {SetupStep::Account, "account"},
        {SetupStep::DateTime, "date-time"}, {SetupStep::Appearance, "appearance"},
};

const char* nameOf(SetupStep step)
{
    for (const StepName& entry : kStepNames) {
        if (entry.step == step)
            return entry.name;
    }
    return nullptr;
}

std::optional<SetupStep> stepNamed(const std::string& name)
{
    for (const StepName& entry : kStepNames) {
        if (name == entry.name)
            return entry.step;
    }
    return std::nullopt;
}

size_t orderOf(SetupStep step)
{
    return size_t(std::find(kSetupStepOrder.begin(), kSetupStepOrder.end(), step) - kSetupStepOrder.begin());
}

std::optional<uint32_t> uidFrom(const json::Value& value)
{
    if (!value.isNumber())
        return std::nullopt;
    const double number = value.toDouble();
    if (!std::isfinite(number) || number < 0 || number > kMaximumUid || std::floor(number) != number)
        return std::nullopt;
    return uint32_t(number);
}

// Whether every member of the object is among `allowed`.
bool hasOnlyMembers(const json::Value& value, std::initializer_list<std::string_view> allowed)
{
    for (const auto& [name, member] : value.toObject()) {
        if (std::find(allowed.begin(), allowed.end(), name) == allowed.end())
            return false;
    }
    return true;
}

std::optional<RecordedAccount> accountFrom(const json::Value& value)
{
    if (!value.isObject() || !hasOnlyMembers(value, {"name", "uid", "listedBefore"}))
        return std::nullopt;
    const json::Value& name = value["name"];
    if (!name.isString() || accounts::checkNewUserName(name.toString()) != accounts::UserNameProblem::None)
        return std::nullopt;
    RecordedAccount account;
    account.name = name.toString();
    const bool hasUid = value.contains("uid");
    if (hasUid == value.contains("listedBefore"))
        return std::nullopt;
    if (hasUid) {
        account.uid = uidFrom(value["uid"]);
        if (!account.uid)
            return std::nullopt;
        return account;
    }
    const json::Value& listed = value["listedBefore"];
    if (!listed.isArray())
        return std::nullopt;
    for (const json::Value& entry : listed.toArray()) {
        const std::optional<uint32_t> uid = uidFrom(entry);
        if (!uid || (!account.listedBefore.empty() && *uid <= account.listedBefore.back()))
            return std::nullopt;
        account.listedBefore.push_back(*uid);
    }
    return account;
}

} // namespace

bool SetupProgress::isCompleted(SetupStep step) const
{
    return std::find(completed.begin(), completed.end(), step) != completed.end();
}

void SetupProgress::complete(SetupStep step)
{
    if (step == SetupStep::Final || isCompleted(step))
        return;
    completed.push_back(step);
    std::sort(completed.begin(), completed.end(),
              [](SetupStep a, SetupStep b) { return orderOf(a) < orderOf(b); });
}

void SetupProgress::forget(SetupStep step)
{
    completed.erase(std::remove(completed.begin(), completed.end(), step), completed.end());
}

void SetupProgress::forgetAccount()
{
    account.reset();
    forget(SetupStep::Account);
    forget(SetupStep::Appearance);
}

std::string serializeSetupProgress(const SetupProgress& progress)
{
    json::Value::Array steps;
    for (SetupStep step : progress.completed) {
        if (const char* name = nameOf(step))
            steps.emplace_back(name);
    }
    json::Value root = json::Value::object();
    root.insert("completed", json::Value(std::move(steps)));
    if (const std::optional<RecordedAccount>& account = progress.account) {
        json::Value recorded = json::Value::object();
        recorded.insert("name", json::Value(account->name));
        if (account->uid) {
            recorded.insert("uid", json::Value(int64_t(*account->uid)));
        } else {
            json::Value::Array listed;
            for (uint32_t uid : account->listedBefore)
                listed.emplace_back(int64_t(uid));
            recorded.insert("listedBefore", json::Value(std::move(listed)));
        }
        root.insert("account", std::move(recorded));
    }
    return root.serialize() + "\n";
}

std::optional<SetupProgress> parseSetupProgress(std::string_view text)
{
    const std::optional<json::Value> root = json::Value::parse(text);
    if (!root || !root->isObject() || !hasOnlyMembers(*root, {"completed", "account"}))
        return std::nullopt;
    const json::Value& completed = (*root)["completed"];
    if (!completed.isArray())
        return std::nullopt;
    SetupProgress progress;
    for (const json::Value& entry : completed.toArray()) {
        const std::optional<SetupStep> step = entry.isString() ? stepNamed(entry.toString()) : std::nullopt;
        if (!step || (!progress.completed.empty() && orderOf(*step) <= orderOf(progress.completed.back())))
            return std::nullopt;
        progress.completed.push_back(*step);
    }
    if (root->contains("account")) {
        progress.account = accountFrom((*root)["account"]);
        if (!progress.account)
            return std::nullopt;
    }
    // The account step completes only with the account AccountsService made.
    if (progress.isCompleted(SetupStep::Account) && !(progress.account && progress.account->uid))
        return std::nullopt;
    return progress;
}

SetupStep resumeStep(const SetupProgress& progress, const SetupWorkflow& workflow)
{
    for (SetupStep step : kSetupStepOrder) {
        if (step != SetupStep::Final && workflow.shows(step) && !progress.isCompleted(step))
            return step;
    }
    return SetupStep::Final;
}

std::string SetupProgressStore::defaultPath()
{
    return base::paths::stateHome() + "/tilanux-setup/progress.json";
}

SetupProgressStore::SetupProgressStore(std::string path)
    : m_path(std::move(path))
{
}

std::string SetupProgressStore::load()
{
    m_progress = {};
    struct stat info;
    if (stat(m_path.c_str(), &info) != 0) {
        const int error = errno;
        if (error == ENOENT)
            return {};
        return withError(tr("Setup could not read its progress: {error}."), error);
    }
    if (!S_ISREG(info.st_mode) || info.st_size > kMaximumFileSize)
        return tr("Setup's progress file is not one setup wrote.");
    const std::optional<std::string> text = base::file::read(m_path);
    if (!text) {
        const int error = errno;
        return withError(tr("Setup could not read its progress: {error}."), error);
    }
    std::optional<SetupProgress> progress =
            text->size() <= size_t(kMaximumFileSize) ? parseSetupProgress(*text) : std::nullopt;
    if (!progress)
        return tr("Setup's progress file is not one setup wrote.");
    m_progress = std::move(*progress);
    return {};
}

std::string SetupProgressStore::record(const std::function<void(SetupProgress&)>& change)
{
    SetupProgress next = m_progress;
    change(next);
    const std::string text = serializeSetupProgress(next);
    // A record the next start would refuse is never written: that start
    // would begin again and could create a second account.
    if (parseSetupProgress(text) != next)
        return tr("Setup's progress is inconsistent and was not saved.");
    if (!base::file::writeAtomically(m_path, text)) {
        const int error = errno;
        return withError(tr("Setup could not save its progress: {error}."), error);
    }
    m_progress = std::move(next);
    return {};
}

} // namespace tilanux::setup
