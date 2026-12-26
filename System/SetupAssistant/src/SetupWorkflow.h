// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <array>
#include <optional>

namespace tilanux::setup {

// The steps of first-boot setup, in the order they are presented.
enum class SetupStep {
    Language,   // greeting and language
    Region,     // region and keyboard layout
    Network,    // shown only with a wired or wireless device
    Account,    // the first, administrator account
    DateTime,   // time zone and automatic time
    Appearance, // light or dark appearance
    Final,      // final configuration, then completion
};

inline constexpr std::array<SetupStep, 7> kSetupStepOrder {
        SetupStep::Language, SetupStep::Region,     SetupStep::Network, SetupStep::Account,
        SetupStep::DateTime, SetupStep::Appearance, SetupStep::Final,
};

// How the step being left ended. Only a step whose configuration the system
// service reported as applied moves on, except that the network step may
// also be left without a connection.
enum class StepOutcome {
    Applied,
    ContinuedWithoutNetwork,
};

// Whether the system has a wired or wireless network device, as the network
// client reports it.
enum class NetworkDevices {
    Absent,
    Present,
};

// The step order of first-boot setup: the step shown, where Continue and
// Back lead, and which steps are shown at all. A value model without I/O;
// the pages apply the configuration through the system services and only
// then ask the workflow to move on.
class SetupWorkflow
{
public:
    explicit SetupWorkflow(NetworkDevices devices = NetworkDevices::Absent);

    SetupStep step() const { return m_step; }

    // Whether the flow shows `step`. The network step is omitted while the
    // system has no wired or wireless device; every other step is shown.
    bool shows(SetupStep step) const;

    // A device appeared or went away. The steps shown change with it; the
    // step on screen stays until the user leaves it, so a network step that
    // loses its device still offers to continue without a connection.
    void setNetworkDevices(NetworkDevices devices) { m_devices = devices; }

    // The shown step after the current one; none from the final step.
    std::optional<SetupStep> next() const;
    // The shown step before the current one; none from the first step.
    std::optional<SetupStep> previous() const;

    // Moves to next() after the current step ended with `outcome`. Refused,
    // returning false without moving, from the final step and when the
    // outcome does not belong to the step: only the network step can be
    // left without a connection.
    bool advance(StepOutcome outcome);
    // Moves to previous(); false, without moving, from the first step.
    bool back();
    // Shows `step` at once, as a restarted assistant resumes at the step
    // resumeStep() chose. Refused, returning false, for a step not shown.
    bool resume(SetupStep step);

    // The position of the current step among the steps shown, from 0, and
    // their number, for a step indicator.
    int position() const;
    int count() const;

private:
    SetupStep m_step = SetupStep::Language;
    NetworkDevices m_devices;
};

} // namespace tilanux::setup
