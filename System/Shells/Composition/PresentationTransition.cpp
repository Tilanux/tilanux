// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Composition/PresentationTransition.h"

namespace tilanux::shell {

using Kind = TransitionDecision::Kind;

const char *toString(PresentationState state)
{
    switch (state) {
    case PresentationState::Starting:
        return "Starting";
    case PresentationState::InstallationActive:
        return "InstallationActive";
    case PresentationState::PreparingDesktop:
        return "PreparingDesktop";
    case PresentationState::DesktopActive:
        return "DesktopActive";
    case PresentationState::PreparingInstallation:
        return "PreparingInstallation";
    case PresentationState::TransitionFailed:
        return "TransitionFailed";
    }
    return "Starting";
}

uint32_t PresentationTransition::nextGeneration()
{
    // 0 means none, so a wrapped counter skips it.
    if (++m_generation == 0)
        m_generation = 1;
    return m_generation;
}

PresentationState PresentationTransition::committedState() const
{
    if (!m_committed)
        return PresentationState::Starting;
    return *m_committed == Destination::Desktop ? PresentationState::DesktopActive
                                                : PresentationState::InstallationActive;
}

TransitionDecision PresentationTransition::request(Destination destination, JobState job, bool securePresentation)
{
    if (securePresentation || m_state == PresentationState::TransitionFailed)
        return {Kind::Reject, m_pending.value_or(0)};
    if (m_pending) {
        if (destination == m_destination)
            return {Kind::Join, *m_pending};
        return {Kind::Reject, *m_pending};
    }
    if (m_committed == destination)
        return {Kind::Ignore, 0};
    // The live boot reaches the desktop only through the installation presentation.
    if (!m_committed && destination != Destination::Installation)
        return {Kind::Reject, 0};
    if (destination == Destination::Desktop && job != JobState::Idle)
        return {Kind::Reject, 0};
    m_destination = destination;
    m_pending = nextGeneration();
    if (m_committed)
        m_state = destination == Destination::Desktop ? PresentationState::PreparingDesktop
                                                      : PresentationState::PreparingInstallation;
    return {Kind::Begin, *m_pending};
}

TransitionDecision PresentationTransition::ready(uint32_t generation)
{
    if (!m_pending || generation != *m_pending)
        return {Kind::Ignore, generation};
    m_committed = m_destination;
    m_destination.reset();
    m_pending.reset();
    m_state = committedState();
    return {Kind::Commit, generation};
}

TransitionDecision PresentationTransition::failed(uint32_t generation)
{
    if (!m_pending || generation != *m_pending)
        return {Kind::Ignore, generation};
    m_destination.reset();
    m_pending.reset();
    m_state = PresentationState::TransitionFailed;
    return {Kind::Abort, generation};
}

void PresentationTransition::settle()
{
    if (m_state == PresentationState::TransitionFailed)
        m_state = committedState();
}

TransitionDecision PresentationTransition::startDesktop()
{
    if (m_state != PresentationState::Starting || m_pending || m_committed)
        return {Kind::Reject, 0};
    m_committed = Destination::Desktop;
    m_state = PresentationState::DesktopActive;
    return {Kind::Commit, nextGeneration()};
}

} // namespace tilanux::shell
