// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <chrono>
#include <map>
#include <string>

#include "compositor/SurfaceObserver.h"

struct wl_client;
struct wl_display;
struct wl_global;
struct wl_resource;

namespace tilanux::wm {
class WindowManager;
}

namespace tilanux::wayland {

struct WaylandSeat;

// What a shell token grants the window that presents it.
enum class ShellTokenUse {
    Activate,
    // Also joins the window manager's utility stack: the only way in.
    JoinUtilityStack,
};

// Keep alive until all display clients have been destroyed.
class WaylandXdgActivation final : public compositor::SurfaceObserver
{
public:
    WaylandXdgActivation(wm::WindowManager *manager, WaylandSeat *seat);
    ~WaylandXdgActivation() override;
    WaylandXdgActivation(const WaylandXdgActivation &) = delete;
    WaylandXdgActivation &operator=(const WaylandXdgActivation &) = delete;

    std::string createToken(wl_client *client, wl_resource *seat, uint32_t serial,
                            wl_resource *surface, bool surfaceWasSet);
    // A token for a program the compositor's own shell starts on the user's
    // input to it, which the shell vouches for.
    std::string createShellToken(ShellTokenUse use = ShellTokenUse::Activate);
    void activate(const char *token, compositor::Surface *surface);
    void onSurfaceDestroying(compositor::Surface *surface) override;
    void onSurfaceCommit(compositor::Surface *surface) override;

private:
    using Clock = std::chrono::steady_clock;
    void prune();
    struct Grant {
        Clock::time_point deadline;
        ShellTokenUse use = ShellTokenUse::Activate;
    };
    bool activateMapped(compositor::Surface *surface, ShellTokenUse use);

    wm::WindowManager *m_manager;
    WaylandSeat *m_seat;
    std::map<std::string, Grant> m_tokens;
    std::map<compositor::Surface *, Grant> m_pending;
};

wl_global *createXdgActivationGlobal(wl_display *display, WaylandXdgActivation *activation);

} // namespace tilanux::wayland
