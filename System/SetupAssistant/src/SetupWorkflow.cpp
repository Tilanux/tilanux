// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "SetupWorkflow.h"

#include <algorithm>
#include <cstddef>

namespace tilanux::setup {

namespace {

size_t indexOf(SetupStep step)
{
    const auto it = std::find(kSetupStepOrder.begin(), kSetupStepOrder.end(), step);
    return static_cast<size_t>(it - kSetupStepOrder.begin());
}

} // namespace

SetupWorkflow::SetupWorkflow(NetworkDevices devices)
    : m_devices(devices)
{
}

bool SetupWorkflow::shows(SetupStep step) const
{
    return step != SetupStep::Network || m_devices == NetworkDevices::Present;
}

std::optional<SetupStep> SetupWorkflow::next() const
{
    for (size_t i = indexOf(m_step) + 1; i < kSetupStepOrder.size(); ++i) {
        if (shows(kSetupStepOrder[i]))
            return kSetupStepOrder[i];
    }
    return std::nullopt;
}

std::optional<SetupStep> SetupWorkflow::previous() const
{
    for (size_t i = indexOf(m_step); i-- > 0;) {
        if (shows(kSetupStepOrder[i]))
            return kSetupStepOrder[i];
    }
    return std::nullopt;
}

bool SetupWorkflow::advance(StepOutcome outcome)
{
    if (outcome == StepOutcome::ContinuedWithoutNetwork && m_step != SetupStep::Network)
        return false;
    const std::optional<SetupStep> target = next();
    if (!target)
        return false;
    m_step = *target;
    return true;
}

bool SetupWorkflow::back()
{
    const std::optional<SetupStep> target = previous();
    if (!target)
        return false;
    m_step = *target;
    return true;
}

bool SetupWorkflow::resume(SetupStep step)
{
    if (!shows(step))
        return false;
    m_step = step;
    return true;
}

int SetupWorkflow::position() const
{
    int position = 0;
    for (size_t i = 0; i < indexOf(m_step); ++i) {
        if (shows(kSetupStepOrder[i]))
            ++position;
    }
    return position;
}

int SetupWorkflow::count() const
{
    return static_cast<int>(std::count_if(kSetupStepOrder.begin(), kSetupStepOrder.end(),
                                          [this](SetupStep step) { return shows(step); }));
}

} // namespace tilanux::setup
