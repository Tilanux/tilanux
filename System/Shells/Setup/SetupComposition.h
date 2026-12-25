// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_SETUP_SETUP_COMPOSITION_H_
#define TILANUX_SHELL_SETUP_SETUP_COMPOSITION_H_

#include <vector>

#include "base/Signal.h"

namespace tilanux::wm {
class Window;
}

namespace tilanux::shell {

class Shell;

// The Setup role's composition. It hosts the Setup Assistant's single
// top-level window, much as the Installation role hosts the installer, under
// the shared menu bar, indicators and wallpaper backdrop. It adds no Dock,
// Launchpad, desktop surface or utilities; the bar's Window menu lists the
// setup session's own windows because the compositor process holds only them.
class SetupComposition
{
public:
    explicit SetupComposition(Shell &shell);
    SetupComposition(const SetupComposition &) = delete;
    SetupComposition &operator=(const SetupComposition &) = delete;
    ~SetupComposition();

    // Ready once the assistant's window is mapped.
    bool isReady() const { return m_ready; }
    base::Signal<> readinessChanged;

private:
    void windowAdded(wm::Window *window);

    bool m_ready = false;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_SETUP_SETUP_COMPOSITION_H_
