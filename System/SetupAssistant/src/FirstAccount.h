// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "PasswordBuffer.h"
#include "SetupProgress.h"
#include "base/DBus.h"
#include "base/Signal.h"
#include "base/Timer.h"
#include "base/WeakPtr.h"
#include "tilanux/accounts/AccountsManager.h"

namespace tilanux::setup {

// What the account Setup_Progress records turned out to be, against the
// uids AccountsService lists now.
enum class RecordedAccountState {
    // Nothing recorded: the account step creates the account.
    None,
    // Recorded with its uid and listed: the account exists, and no other is
    // ever created (Requirement 13.7).
    Listed,
    // Recorded with its uid but no longer listed, as after the account was
    // deleted; or creation was asked for and no account appeared since. The
    // account counts as not created.
    Gone,
    // Creation was asked for, its outcome not recorded, and exactly one
    // account appeared since: the one the request created, provided it has
    // the name asked for.
    AppearedUnrecorded,
    // Creation was asked for and several accounts appeared since: setup
    // cannot tell which it created, so it adopts none and creates none.
    Ambiguous,
};

struct RecordedAccountSettlement
{
    RecordedAccountState state = RecordedAccountState::None;
    // The account's uid, for Listed and AppearedUnrecorded.
    std::optional<uint32_t> uid;
};

// The rule a restarted assistant settles its record by. Without a uid the
// record holds the uids AccountsService listed just before creation was
// asked for. While setup is pending only the Setup Assistant creates
// accounts: the setup user is the one subject given account administration
// in the setup session, and no other session runs. So an account listed now
// that was not listed then, under the name asked for, is the one the request
// created, even when the assistant stopped before it could record the uid.
// An account that existed before the request is in that list and is never
// adopted; neither is one under another name, nor one of several.
RecordedAccountSettlement settleRecordedAccount(const std::optional<RecordedAccount>& account,
                                                const std::vector<uint32_t>& listed);

// The first account: created as an administrator through AccountsService,
// which stays the authority for authorization, duplicates and its own
// validation (Requirements 15.4, 15.5), and recorded in Setup_Progress so a
// restart never creates a second one. Holds the password entered, for the
// session handoff, in a wiping buffer (16.7).
class FirstAccount
{
public:
    // How a request ended: the error to show, empty on success.
    using Done = std::function<void(const std::string& error)>;

    // `bus` is the system bus AccountsService is on; `progress` outlives this.
    FirstAccount(base::dbus::Connection* bus, SetupProgressStore& progress);
    ~FirstAccount();

    FirstAccount(const FirstAccount&) = delete;
    FirstAccount& operator=(const FirstAccount&) = delete;

    // Settles the recorded account by settleRecordedAccount() once
    // AccountsService listed the accounts, and records the outcome: a gone
    // account is forgotten with the steps that configured it, an account the
    // request created is recorded with its uid. A listing that failed is
    // asked for again. Reports the error when the accounts cannot be listed,
    // the record cannot be settled or the outcome cannot be recorded; what
    // the progress records then stays as it was.
    void settle(Done done);

    // Whether the account setup created exists, as the last settle() found.
    bool exists() const { return m_account != nullptr; }
    // The account's name and full name; empty without the account, and the
    // full name also until AccountsService reported it.
    std::string userName() const;
    std::string fullName() const;

    // Creates the account as an administrator, unless it exists, and sets
    // its password, `password` hashed with the shared cryptPassword(), in
    // the regular password mode. The hash is made before anything else, so
    // a hashing failure never leaves an account without a usable password.
    // An empty `password` keeps the existing account's password. Reports the
    // service's error, after which retrying is safe: an account created
    // already is found, never created twice. The password is kept only
    // once it was set.
    void create(const std::string& userName, const std::string& fullName, PasswordBuffer password, Done done);

    // Records `dark` as the account's initial appearance, which its first
    // session adopts (the maintainer's decision that the appearance chosen
    // in setup applies to the account setup creates).
    void setInitialDarkMode(bool dark, Done done);

    // The password last set for the account in this run, for the handoff;
    // see PasswordBuffer for how to use it. Empty after a restart.
    const PasswordBuffer& password() const { return m_password; }
    void wipePassword() { m_password.wipe(); }

private:
    void whenListed(Done then);
    void settleListed(Done done);
    void whenNamed(const accounts::AccountsManager::AccountPtr& account, Done then);
    void createAccount(const std::string& userName, const std::string& fullName, std::string hash, Done done);
    void setPassword(std::string hash, Done done);
    void failed(const Done& done, const std::string& error);
    std::vector<uint32_t> listedUids() const;
    accounts::AccountsManager::AccountPtr listedAccount(uint32_t uid) const;

    base::dbus::Connection* m_bus;
    SetupProgressStore& m_progress;
    std::unique_ptr<accounts::AccountsManager> m_accounts;
    accounts::AccountsManager::AccountPtr m_account;
    // The password being set, and the one set.
    PasswordBuffer m_pending;
    PasswordBuffer m_password;
    base::Subscription m_listing;
    base::Subscription m_naming;
    base::Timer m_namingDeadline;
    Done m_named;
    base::WeakPtrFactory<FirstAccount> m_weak {this};
};

} // namespace tilanux::setup
