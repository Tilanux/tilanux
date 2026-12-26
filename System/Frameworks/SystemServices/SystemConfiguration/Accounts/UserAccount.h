// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>

#include "base/DBus.h"
#include "base/Signal.h"

namespace tilanux::accounts {

// One account as org.freedesktop.Accounts keeps it. Reads never wait on the
// bus: a getter returns the cached value, filled when the account is made
// and again on the service's Changed signal. A setter shows its value at once
// and keeps it until the service has answered.
class UserAccount
{
public:
    // How a change the service was asked for ended: the error it gave, empty
    // once it accepted the change. It may run at once, when there is nothing
    // to ask or no service to ask, or later from the event loop; it runs
    // exactly once, and the account may be destroyed from it.
    using Completion = std::function<void(const std::string& error)>;

    enum AccountType {
        Standard = 0,
        Administrator = 1,
    };

    enum PasswordMode {
        RegularPassword = 0,
        SetAtLogin = 1,
        NoPassword = 2,
    };

    // The account of the user running the process.
    explicit UserAccount(base::dbus::Connection* bus = base::dbus::Connection::system());
    UserAccount(int64_t uid, base::dbus::Connection* bus = base::dbus::Connection::system());
    UserAccount(std::string objectPath, base::dbus::Connection* bus);
    ~UserAccount();

    UserAccount(const UserAccount&) = delete;
    UserAccount& operator=(const UserAccount&) = delete;

    const std::string& objectPath() const { return m_path; }

    int64_t userId() const;
    int64_t groupId() const;
    AccountType accountType() const;
    void setAccountType(AccountType type);
    bool isLocked() const;
    void setLocked(bool locked);
    bool automaticLogin() const;
    void setAutomaticLogin(bool enabled);
    int64_t loginFrequency() const;
    int64_t loginTime() const;
    PasswordMode passwordMode() const;
    // Reports to `done`. Asks the service unless the mode it reported is
    // already `mode`; a value not read yet is never taken as the same.
    void setPasswordMode(PasswordMode mode, Completion done = {});
    std::string passwordHint() const;
    bool isLocalAccount() const;
    bool isSystemAccount() const;
    std::string userName() const;
    void setUserName(const std::string& name);
    std::string realName() const;
    void setRealName(const std::string& name);
    // The real name, or the user name when there is none.
    std::string displayName() const;
    std::string homeDirectory() const;
    void setHomeDirectory(const std::string& path);
    std::string shell() const;
    void setShell(const std::string& path);
    // Empty when the file is gone.
    std::string iconFileName() const;
    // Reports to `done`, as setPasswordMode() does.
    void setIconFileName(const std::string& path, Completion done = {});
    std::string email() const;
    void setEmail(const std::string& address);
    std::string language() const;
    void setLanguage(const std::string& locale);
    std::string location() const;
    void setLocation(const std::string& place);
    std::string xsession() const;
    void setXSession(const std::string& session);

    // Takes the password already hashed, as crypt(3) gives it, and reports
    // to `done` once the service set it or refused.
    void setPassword(const std::string& hashed, const std::string& hint = {}, Completion done = {});
    void setPasswordHint(const std::string& hint);

    // The appearance the account's sessions start in until it has an
    // appearance setting of its own: the Setup Assistant's choice for the
    // account it creates. AccountsService keeps it with the account in the
    // org.tilanux.Accounts.InitialAppearance vendor extension this client
    // installs; setting it for another account needs account
    // administration. Reports to `done`.
    void setInitialDarkMode(bool dark, Completion done);

    // After any value changed.
    base::Signal<> changed;

private:
    void refresh();
    void applyValues(base::dbus::VariantMap values);
    // Whether the value shown is the service's: it reported the property and
    // no change of it is still in flight.
    bool known(const char* property) const;
    // Calls a setter of the service; the value shows until the reply.
    void update(const char* property, base::dbus::Variant value, const char* method, Completion done = {});
    void call(const char* property, base::dbus::Message message, Completion done = {});
    // Reports that the service cannot be asked.
    static void unreachable(const Completion& done);
    template<typename T>
    T value(const char* property, const T& fallback) const;

    base::dbus::Connection* m_bus;
    std::string m_path;
    base::dbus::Match m_changedMatch;
    base::dbus::PendingCall m_refresh;
    uint64_t m_refreshSerial = 0;
    std::map<uint64_t, base::dbus::PendingCall> m_calls;
    uint64_t m_nextCall = 0;
    base::dbus::VariantMap m_values;
    // Values set here that the service has not answered for yet, and how
    // many calls for each are still in flight.
    base::dbus::VariantMap m_pendingValues;
    std::map<std::string, int> m_pendingCalls;
};

// The initial appearance recorded for the account `uid`, as
// UserAccount::setInitialDarkMode() sets it: true for dark. None when none
// is recorded or the service cannot say. Waits for the service; for a
// session process reading its own account before it starts serving, which
// AccountsService allows without asking.
std::optional<bool> readInitialDarkMode(int64_t uid,
                                        base::dbus::Connection* bus = base::dbus::Connection::system());

} // namespace tilanux::accounts
