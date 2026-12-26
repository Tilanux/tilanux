// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "FirstAccount.h"

#include "base/I18n.h"
#include "base/Logging.h"
#include "tilanux/accounts/PasswordHash.h"
#include "tilanux/accounts/UserAccount.h"

#include <algorithm>
#include <chrono>
#include <utility>

using tilanux::i18n::tr;
namespace accounts = tilanux::accounts;

namespace tilanux::setup {

static const base::LogCategory kLog("tilanux.setup-assistant");

// Only detects an account whose values the service never reports.
static constexpr std::chrono::seconds kNamingDeadline {10};

RecordedAccountSettlement settleRecordedAccount(const std::optional<RecordedAccount>& account,
                                                const std::vector<uint32_t>& listed)
{
    if (!account)
        return {RecordedAccountState::None, std::nullopt};
    const auto isListed = [&listed](uint32_t uid) {
        return std::find(listed.begin(), listed.end(), uid) != listed.end();
    };
    if (account->uid) {
        if (isListed(*account->uid))
            return {RecordedAccountState::Listed, account->uid};
        return {RecordedAccountState::Gone, std::nullopt};
    }
    std::vector<uint32_t> appeared;
    for (uint32_t uid : listed) {
        const auto& before = account->listedBefore;
        if (std::find(before.begin(), before.end(), uid) == before.end()
            && std::find(appeared.begin(), appeared.end(), uid) == appeared.end())
            appeared.push_back(uid);
    }
    if (appeared.empty())
        return {RecordedAccountState::Gone, std::nullopt};
    if (appeared.size() == 1)
        return {RecordedAccountState::AppearedUnrecorded, appeared.front()};
    return {RecordedAccountState::Ambiguous, std::nullopt};
}

FirstAccount::FirstAccount(base::dbus::Connection* bus, SetupProgressStore& progress)
    : m_bus(bus)
    , m_progress(progress)
    , m_accounts(std::make_unique<accounts::AccountsManager>(bus))
{
    m_namingDeadline.setSingleShot(true);
    m_namingDeadline.onTimeout = [this] {
        m_naming = {};
        if (Done then = std::exchange(m_named, {}))
            then(tr("The accounts service did not report the account."));
    };
}

FirstAccount::~FirstAccount()
{
    // Nothing may call back into a half-destroyed object.
    m_namingDeadline.stop();
    m_naming = {};
    m_listing = {};
    m_named = {};
}

std::string FirstAccount::userName() const
{
    const std::optional<RecordedAccount>& recorded = m_progress.progress().account;
    return m_account && recorded ? recorded->name : std::string();
}

std::string FirstAccount::fullName() const
{
    return m_account ? m_account->realName() : std::string();
}

std::vector<uint32_t> FirstAccount::listedUids() const
{
    std::vector<uint32_t> uids;
    for (const accounts::AccountsManager::AccountPtr& account : m_accounts->accounts()) {
        const int64_t uid = account->userId();
        if (uid >= 0 && uid < int64_t(UINT32_MAX))
            uids.push_back(uint32_t(uid));
    }
    std::sort(uids.begin(), uids.end());
    uids.erase(std::unique(uids.begin(), uids.end()), uids.end());
    return uids;
}

accounts::AccountsManager::AccountPtr FirstAccount::listedAccount(uint32_t uid) const
{
    for (const accounts::AccountsManager::AccountPtr& account : m_accounts->accounts()) {
        if (account->userId() == int64_t(uid))
            return account;
    }
    return {};
}

void FirstAccount::whenListed(Done then)
{
    if (!m_bus) {
        then(tr("The accounts service cannot be reached."));
        return;
    }
    // A failed listing says nothing of which accounts exist; ask again.
    if (m_accounts->isLoaded() && !m_accounts->listingError().empty()) {
        m_listing = {};
        m_accounts = std::make_unique<accounts::AccountsManager>(m_bus);
    }
    if (m_accounts->isLoaded()) {
        then({});
        return;
    }
    m_listing = m_accounts->accountsChanged.connect([this, then = std::move(then)] {
        if (!m_accounts->isLoaded())
            return;
        const Done listed = then;
        const std::string error = m_accounts->listingError();
        m_listing = {};
        listed(error);
    });
}

void FirstAccount::settle(Done done)
{
    whenListed([weak = m_weak.getWeakPtr(), done = std::move(done)](const std::string& error) {
        if (!weak)
            return;
        if (!error.empty()) {
            done(error);
            return;
        }
        weak->settleListed(done);
    });
}

void FirstAccount::settleListed(Done done)
{
    const std::optional<RecordedAccount> recorded = m_progress.progress().account;
    const RecordedAccountSettlement settlement = settleRecordedAccount(recorded, listedUids());
    switch (settlement.state) {
    case RecordedAccountState::None:
        m_account.reset();
        done({});
        return;
    case RecordedAccountState::Listed:
        m_account = listedAccount(*settlement.uid);
        done({});
        return;
    case RecordedAccountState::Gone: {
        m_account.reset();
        CF_INFO(kLog) << "tilanux-setup-assistant: the recorded account does not exist; it is created again";
        done(m_progress.record([](SetupProgress& progress) { progress.forgetAccount(); }));
        return;
    }
    case RecordedAccountState::Ambiguous:
        m_account.reset();
        done(tr("Setup cannot tell which account it created, so it creates no other account."));
        return;
    case RecordedAccountState::AppearedUnrecorded:
        break;
    }
    const uint32_t uid = *settlement.uid;
    const accounts::AccountsManager::AccountPtr candidate = listedAccount(uid);
    whenNamed(candidate, [weak = m_weak.getWeakPtr(), candidate, recorded, uid, done](const std::string& error) {
        if (!weak)
            return;
        if (!error.empty()) {
            done(error);
            return;
        }
        if (candidate->userName() != recorded->name) {
            weak->m_account.reset();
            done(tr("Setup cannot tell which account it created, so it creates no other account."));
            return;
        }
        const std::string name = recorded->name;
        const std::string written = weak->m_progress.record([&name, uid](SetupProgress& progress) {
            progress.account = RecordedAccount {name, uid, {}};
        });
        if (written.empty())
            weak->m_account = candidate;
        done(written);
    });
}

void FirstAccount::whenNamed(const accounts::AccountsManager::AccountPtr& account, Done then)
{
    if (!account) {
        then(tr("The accounts service did not report the account."));
        return;
    }
    if (!account->userName().empty()) {
        then({});
        return;
    }
    m_named = std::move(then);
    m_naming = account->changed.connect([this, account] {
        if (account->userName().empty())
            return;
        m_namingDeadline.stop();
        m_naming = {};
        if (Done then = std::exchange(m_named, {}))
            then({});
    });
    m_namingDeadline.start(kNamingDeadline);
}

void FirstAccount::create(const std::string& userName, const std::string& fullName, PasswordBuffer password,
                          Done done)
{
    m_pending = std::move(password);
    std::string hash;
    if (!m_pending.empty()) {
        std::optional<std::string> hashed = accounts::cryptPassword(m_pending.view());
        if (!hashed) {
            failed(done, tr("The password could not be processed. Try again."));
            return;
        }
        hash = std::move(*hashed);
    }
    settle([weak = m_weak.getWeakPtr(), userName, fullName, hash = std::move(hash),
            done = std::move(done)](const std::string& error) mutable {
        if (!weak)
            return;
        if (!error.empty()) {
            weak->failed(done, error);
            return;
        }
        if (weak->m_account) {
            if (hash.empty())
                done({});
            else
                weak->setPassword(std::move(hash), done);
            return;
        }
        if (hash.empty()) {
            weak->failed(done, tr("Enter a password."));
            return;
        }
        weak->createAccount(userName, fullName, std::move(hash), done);
    });
}

void FirstAccount::createAccount(const std::string& userName, const std::string& fullName, std::string hash,
                                 Done done)
{
    // Recorded before asking, so a restart before the reply can tell the
    // account the request creates from one that existed already.
    const std::vector<uint32_t> listedBefore = listedUids();
    if (const std::string error = m_progress.record([&](SetupProgress& progress) {
            progress.account = RecordedAccount {userName, std::nullopt, listedBefore};
        });
        !error.empty()) {
        failed(done, error);
        return;
    }
    m_accounts->createUser(
            userName, fullName, accounts::UserAccount::Administrator,
            [weak = m_weak.getWeakPtr(), userName, hash = std::move(hash),
             done](const accounts::AccountsManager::AccountPtr& account, const std::string& error) mutable {
                if (!weak)
                    return;
                if (!account) {
                    // Refused, so nothing was created. Should forgetting the
                    // request fail, the next settle finds no account for it.
                    if (const std::string forgotten =
                                weak->m_progress.record([](SetupProgress& progress) { progress.account.reset(); });
                        !forgotten.empty())
                        CF_WARNING(kLog) << "tilanux-setup-assistant:" << forgotten;
                    weak->failed(done, error);
                    return;
                }
                const int64_t uid = account->userId();
                if (uid < 0 || uid >= int64_t(UINT32_MAX)) {
                    weak->failed(done, tr("The accounts service did not report the account."));
                    return;
                }
                if (const std::string recorded = weak->m_progress.record([&](SetupProgress& progress) {
                        progress.account = RecordedAccount {userName, uint32_t(uid), {}};
                    });
                    !recorded.empty()) {
                    // The account exists; the next settle adopts it.
                    weak->failed(done, recorded);
                    return;
                }
                weak->m_account = account;
                weak->setPassword(std::move(hash), done);
            });
}

void FirstAccount::setPassword(std::string hash, Done done)
{
    const accounts::AccountsManager::AccountPtr account = m_account;
    account->setPassword(hash, {}, [weak = m_weak.getWeakPtr(), account, done](const std::string& error) {
        if (!weak)
            return;
        if (!error.empty()) {
            weak->failed(done, error);
            return;
        }
        account->setPasswordMode(accounts::UserAccount::RegularPassword,
                                 [weak, done](const std::string& error) {
                                     if (!weak)
                                         return;
                                     if (!error.empty()) {
                                         weak->failed(done, error);
                                         return;
                                     }
                                     weak->m_password = std::move(weak->m_pending);
                                     done({});
                                 });
    });
}

void FirstAccount::setInitialDarkMode(bool dark, Done done)
{
    settle([weak = m_weak.getWeakPtr(), dark, done = std::move(done)](const std::string& error) {
        if (!weak)
            return;
        if (!error.empty()) {
            done(error);
            return;
        }
        if (!weak->m_account) {
            done(tr("The account has not been created yet. Go back to create it."));
            return;
        }
        weak->m_account->setInitialDarkMode(dark, done);
    });
}

void FirstAccount::failed(const Done& done, const std::string& error)
{
    m_pending.wipe();
    done(error);
}

} // namespace tilanux::setup
