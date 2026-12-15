// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TILANUX_WAYLAND_PROTOCOLS_TILANUX_SHELL_H_
#define TILANUX_WAYLAND_PROTOCOLS_TILANUX_SHELL_H_

#include <wayland-server-core.h>

#include <cstdint>

namespace tilanux::wm {
class WindowManager;
}

namespace tilanux::wayland {

class PrivilegedClients;

constexpr uint32_t kTilanuxShellVersion = 1;

class WaylandTilanuxShell
{
public:
    WaylandTilanuxShell(wm::WindowManager* windowManager, PrivilegedClients* privileged);
    WaylandTilanuxShell(const WaylandTilanuxShell&) = delete;
    WaylandTilanuxShell& operator=(const WaylandTilanuxShell&) = delete;

    wm::WindowManager* windowManager() const { return m_windowManager; }
    PrivilegedClients* privileged() const { return m_privileged; }

private:
    wm::WindowManager* m_windowManager = nullptr;
    PrivilegedClients* m_privileged = nullptr;
};

// `shell` must outlive the global; registering it with the privileged registry hides it from ordinary clients.
wl_global* createTilanuxShellGlobal(wl_display* display, WaylandTilanuxShell* shell);

} // namespace tilanux::wayland

#endif // TILANUX_WAYLAND_PROTOCOLS_TILANUX_SHELL_H_
