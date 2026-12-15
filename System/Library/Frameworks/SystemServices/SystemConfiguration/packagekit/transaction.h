// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "base/dbus.h"

namespace tilanux::packagekit {

struct Package
{
    // PackageKit's id: "name;version;arch;repository".
    std::string id;
    std::string summary;
    // PK_INFO_ENUM in the low 16 bits; PackageKit 1.3 reports the update's
    // severity separately and it is kept in the high ones.
    uint32_t info = 0;

    std::string name() const;
    std::string version() const;
};

// One package's details, as GetDetails and GetDetailsLocal answer them.
// Every field the daemon did not know stays empty or zero.
struct Details
{
    std::string id;
    std::string summary;
    std::string description;
    std::string license;
    std::string url;
    // PK_GROUP_ENUM, or 0 when unknown.
    uint32_t group = 0;
    // Bytes the package occupies installed; 0 when unknown.
    uint64_t size = 0;
    // Bytes to download, GetDetailsLocal of a local file among them;
    // 0 when unknown.
    uint64_t downloadSize = 0;
};

// One package's own progress inside a transaction, as ItemProgress reports.
struct ItemProgress
{
    std::string id;
    // PK_STATUS_ENUM of the package's step.
    uint32_t status = 0;
    // 0 to 100, or 101 while PackageKit does not know.
    uint32_t percentage = 101;
};

// One configured repository, as GetRepoList answers them.
struct Repository
{
    std::string id;
    std::string description;
    bool enabled = true;
};

// PK_RESTART_ENUM, as the RequireRestart signal answers it, ordered by
// severity: kRestartSession or more is a logout or a reboot the updated
// packages ask for.
enum Restart : uint32_t
{
    kRestartUnknown = 0,
    kRestartNone = 1,
    kRestartApplication = 2,
    kRestartSession = 3,
    kRestartSystem = 4,
};

// One PackageKit transaction: created on the daemon, given its hints, then
// one method run on it; or one already running there, followed from now
// on. The getters never block.
class Transaction
{
public:
    // PK_ERROR_ENUM_NOT_AUTHORIZED: polkit refused, or the user dismissed
    // its password prompt.
    static constexpr uint32_t kErrorNotAuthorized = 48;

    struct Result
    {
        bool success = false;
        // Stopped by cancel().
        bool cancelled = false;
        // From the ErrorCode signal, or the refused call's D-Bus error;
        // empty on success.
        std::string error;
        // The ErrorCode signal's PK_ERROR_ENUM; 0 without one.
        uint32_t errorCode = 0;
    };

    // An interactive transaction may ask the user to authorize it through
    // the session's polkit agent; any other is refused instead, and runs
    // with background priority.
    Transaction(base::dbus::Connection* bus, bool interactive);
    ~Transaction();

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    // Runs one method of org.freedesktop.PackageKit.Transaction, once.
    void run(std::string method, base::dbus::Variant::Items arguments);
    // Follows the transaction at `path` instead, whoever started it.
    void attach(const std::string& path);
    // Asks PackageKit to stop the method; it finishes as cancelled unless it
    // was done already.
    void cancel();

    // From 0 to 100; -1 while PackageKit does not know.
    int percentage() const { return m_percentage; }
    // PK_STATUS_ENUM.
    uint32_t status() const { return m_status; }
    // Whether it has started changing the system, past its downloads.
    bool changesTheSystem() const;
    // Whether PackageKit can still stop the transaction.
    bool canCancel() const;
    // The most severe restart the transaction's packages asked for, as
    // long as it runs; kRestartNone when none did.
    uint32_t requiredRestart() const { return m_requiredRestart; }

    std::function<void(const std::vector<Package>&)> onPackages;
    // The details of the packages the method asked about, one signal each.
    std::function<void(const Details&)> onDetails;
    // One package inside the transaction moved on.
    std::function<void(const ItemProgress&)> onItemProgress;
    // One configured repository, from GetRepoList.
    std::function<void(const Repository&)> onRepository;
    // One package asked for a logout or a restart after its update.
    std::function<void(uint32_t type, const std::string& packageId)> onRequireRestart;
    // The percentage, the status or whether it can be cancelled changed.
    std::function<void()> onChanged;
    // The last call; it may destroy the transaction.
    std::function<void(const Result&)> onFinished;

private:
    void start(const std::string& path);
    void update(const base::dbus::VariantMap& properties);
    void finish(Result result);

    base::dbus::Connection* m_bus;
    bool m_interactive;
    std::string m_method;
    base::dbus::Variant::Items m_arguments;
    base::dbus::Proxy m_transaction;
    std::vector<base::dbus::Match> m_matches;
    base::dbus::PendingCall m_createCall;
    base::dbus::PendingCall m_hintsCall;
    base::dbus::PendingCall m_runCall;
    base::dbus::PendingCall m_propertiesCall;
    base::dbus::PendingCall m_cancelCall;
    std::string m_error;
    uint32_t m_errorCode = 0;
    int m_percentage = -1;
    uint32_t m_status = 0;
    uint32_t m_requiredRestart = kRestartNone;
    // PackageKit announces AllowCancel only when it changes.
    bool m_canCancel = true;
    bool m_finished = false;
    bool m_cancelled = false;
    bool m_attached = false;
};

} // namespace tilanux::packagekit
