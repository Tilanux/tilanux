// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TITANIUM_WAYLAND_PROTOCOLS_TITANIUM_SHELL_H_
#define TITANIUM_WAYLAND_PROTOCOLS_TITANIUM_SHELL_H_

#include <wayland-server-core.h>

#include <cstdint>

namespace titanium::wm {
class WindowManager;
}

namespace titanium::wayland {

class PrivilegedClients;

constexpr uint32_t kTitaniumShellVersion = 1;

class WaylandTitaniumShell
{
public:
    WaylandTitaniumShell(wm::WindowManager* windowManager, PrivilegedClients* privileged);
    WaylandTitaniumShell(const WaylandTitaniumShell&) = delete;
    WaylandTitaniumShell& operator=(const WaylandTitaniumShell&) = delete;

    wm::WindowManager* windowManager() const { return m_windowManager; }
    PrivilegedClients* privileged() const { return m_privileged; }

private:
    wm::WindowManager* m_windowManager = nullptr;
    PrivilegedClients* m_privileged = nullptr;
};

// `shell` must outlive the global; registering it with the privileged registry hides it from ordinary clients.
wl_global* createTitaniumShellGlobal(wl_display* display, WaylandTitaniumShell* shell);

} // namespace titanium::wayland

#endif // TITANIUM_WAYLAND_PROTOCOLS_TITANIUM_SHELL_H_
