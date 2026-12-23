// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_COMPOSITION_PRESENTATION_TRANSITION_H_
#define TILANUX_SHELL_COMPOSITION_PRESENTATION_TRANSITION_H_

#include <cstdint>
#include <optional>

namespace tilanux::shell {

enum class PresentationState {
    Starting,
    InstallationActive,
    PreparingDesktop,
    DesktopActive,
    PreparingInstallation,
    TransitionFailed,
};

enum class Destination {
    Installation,
    Desktop,
};

// What org.tilanux.Installer reports of its job; nothing else decides it.
enum class JobState {
    Idle,
    // Authorizing or running.
    Active,
    // The service went away during a job, or did not answer.
    Uncertain,
};

struct TransitionDecision {
    enum class Kind {
        // A transition to the destination starts with `generation`.
        Begin,
        // The destination is already being prepared, as `generation`.
        Join,
        // Refused; any pending transition goes on.
        Reject,
        // `generation` is now the committed presentation.
        Commit,
        // `generation` failed; the source stays committed.
        Abort,
        // Nothing to do: a stale generation, or the destination is already committed.
        Ignore,
    };
    Kind kind = Kind::Ignore;
    uint32_t generation = 0;

    bool operator==(const TransitionDecision &) const = default;
};

const char *toString(PresentationState state);

// The presentation state of the one live session as a plain value: at most one
// transition is pending, the committed presentation changes only when the
// pending generation is ready, and a failure restores the source. It decides;
// ShellTransition applies the decisions.
class PresentationTransition
{
public:
    // Desktop is refused while a job is not Idle; every request is refused
    // during secure presentation.
    TransitionDecision request(Destination destination, JobState job, bool securePresentation);
    // The pending destination for `generation` is ready to be shown.
    TransitionDecision ready(uint32_t generation);
    // Preparing `generation` failed or ran out of time. The state passes
    // through TransitionFailed until settle().
    TransitionDecision failed(uint32_t generation);
    // Back to the committed state after an abort has been cleaned up.
    void settle();
    // Starting only: an installed system commits the desktop directly.
    TransitionDecision startDesktop();

    PresentationState state() const { return m_state; }
    // Null while Starting.
    std::optional<Destination> committed() const { return m_committed; }
    std::optional<Destination> pendingDestination() const { return m_pending ? m_destination : std::nullopt; }
    std::optional<uint32_t> pending() const { return m_pending; }

private:
    uint32_t nextGeneration();
    PresentationState committedState() const;

    PresentationState m_state = PresentationState::Starting;
    std::optional<Destination> m_committed;
    std::optional<Destination> m_destination;
    std::optional<uint32_t> m_pending;
    uint32_t m_generation = 0;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_COMPOSITION_PRESENTATION_TRANSITION_H_
