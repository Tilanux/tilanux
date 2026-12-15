// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/DBus.h"
#include "base/Signal.h"
#include "tilanux/packagekit/Transaction.h"

namespace tilanux::packagekit {

// One system-changing package operation: an install, an update or a removal
// of chosen package ids, or the installation of local package files. The
// operation runs as one PackageKit transaction with its own progress and the
// session's polkit agent asking for authorization where the daemon demands
// it; it reports and finishes, it does not queue — the caller owns the order.
class Operation
{
public:
    enum class State {
        // The transaction is on the daemon but has not moved yet.
        Preparing,
        // Downloading what the change needs.
        Downloading,
        // Installing, updating or removing: past the point of safe cancel.
        Committing,
        // Done; the system holds the result.
        Finished,
        // The daemon refused or failed the change.
        Failed,
        // Stopped by cancel(), the system unchanged where it had not begun.
        Cancelled,
    };

    struct Result
    {
        bool success = false;
        bool cancelled = false;
        std::string error;
        uint32_t errorCode = 0;
        // The most severe restart the updated packages asked for, as
        // PK_RESTART_ENUM; kRestartNone when none did.
        uint32_t requiredRestart = kRestartNone;
    };

    explicit Operation(base::dbus::Connection* bus = base::dbus::Connection::system());
    ~Operation();

    Operation(const Operation&) = delete;
    Operation& operator=(const Operation&) = delete;

    State state() const { return m_state; }
    // 0 to 100 across the whole operation, -1 while unknown.
    int progress() const { return m_progress; }
    // Which step the daemon is on, as PK_STATUS_ENUM.
    uint32_t status() const { return m_status; }
    // The most severe restart the transaction's packages asked for so far.
    uint32_t requiredRestart() const
    {
        return m_transaction ? m_transaction->requiredRestart() : kRestartNone;
    }
    bool canCancel() const { return m_transaction && m_transaction->canCancel(); }

    // Installs repository packages by their PackageKit ids. Repository
    // packages are always required to be signed by a key the system trusts.
    void installPackages(const std::vector<std::string>& ids);
    // Updates packages by their PackageKit ids, the same trust as installs.
    void updatePackages(const std::vector<std::string>& ids);
    // Removes packages. `allowDeps` lets the daemon take the dependencies
    // the package needs with it; the caller answers for what that takes,
    // which simulateRemoval() tells it beforehand.
    void removePackages(const std::vector<std::string>& ids, bool allowDeps, bool autoremove);
    // Installs local package files. Local files are not repository packages:
    // the caller must have told the user so and collected an explicit
    // confirmation, and the daemon asks for its own authorization on top.
    // Only then is `onlyTrusted` false acceptable — the one place the
    // system installs a file it cannot verify by signature. The files are
    // passed by their absolute paths, as the daemon's InstallFiles takes
    // them ("tas"): the daemon opens each itself.
    void installFiles(const std::vector<std::string>& paths, bool onlyTrusted);
    // Answers which packages installing the local files would add, change
    // and remove, without touching anything. The Packages results carry
    // PK_INFO_ENUM_INSTALLING, UPDATING and REMOVING. Runs with the
    // SIMULATE transaction flag, so the daemon plans the change and never
    // commits it.
    void simulateInstallFiles(const std::vector<std::string>& paths);
    // Answers which packages removing `ids` would take with them, without
    // touching anything; the results carry PK_INFO_ENUM_REMOVING. Runs
    // with the SIMULATE transaction flag, so the daemon plans the removal
    // and never commits it.
    void simulateRemoval(const std::vector<std::string>& ids, bool allowDeps);

    void cancel();

    // The packages the daemon reports, as the operation moves: installed,
    // updated, removed, or — in the simulations — planned to be. The info is
    // PK_INFO_ENUM in the low 16 bits.
    std::function<void(const std::vector<Package>&)> onPackages;
    // One package of the operation moved on.
    std::function<void(const ItemProgress&)> onItemProgress;
    // The state, the progress or the cancellability changed.
    std::function<void()> onChanged;
    // The operation ended; the last report.
    std::function<void(const Result&)> onFinished;

private:
    void start(const std::string& method, base::dbus::Variant::Items arguments);
    void setState(State state);
    void fail(const Result& result);
    void finish(const Result& result);

    base::dbus::Connection* m_bus;
    std::unique_ptr<Transaction> m_transaction;
    State m_state = State::Preparing;
    int m_progress = -1;
    uint32_t m_status = 0;
    bool m_done = false;
};

} // namespace tilanux::packagekit
