// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <optional>
#include <string>

#include "SetupProgress.h"
#include "SetupWorkflow.h"
#include "base/DBus.h"

namespace tilanux::setup {

// The first step that keeps setup from completing: a step `workflow` shows,
// other than the final one, that `progress` does not record complete, or the
// account step while no account uid is recorded. None once every required
// step reported success, the only time completion may be requested
// (Requirement 13.9).
std::optional<SetupStep> stepBlockingCompletion(const SetupProgress& progress, const SetupWorkflow& workflow);

// org.tilanux.DisplayManager.CompleteSetup on the system bus. The display
// manager accepts it only from the setup session it started, verifies that a
// usable regular account exists, removes the setup state and only then
// permits the session's one handoff. Setup is complete once it replied
// without an error.
class DisplayManagerCompletion
{
public:
    explicit DisplayManagerCompletion(base::dbus::Connection* systemBus);
    ~DisplayManagerCompletion();
    DisplayManagerCompletion(const DisplayManagerCompletion&) = delete;
    DisplayManagerCompletion& operator=(const DisplayManagerCompletion&) = delete;

    // How a request ended: the display manager's error, empty on success.
    using Done = std::function<void(const std::string& error)>;
    // Asks once more after a failure; a request in flight is replaced, its
    // `done` never run. `done` runs once, from the event loop, or at once
    // without a system bus.
    void request(Done done);

private:
    base::dbus::Proxy m_displayManager;
    base::dbus::PendingCall m_pending;
};

} // namespace tilanux::setup
