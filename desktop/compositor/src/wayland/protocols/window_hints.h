// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TITANIUM_WAYLAND_WINDOW_HINTS_H
#define TITANIUM_WAYLAND_WINDOW_HINTS_H

#include <wayland-server-core.h>

namespace titanium::wm {
class WindowManager;
}

namespace titanium::wayland {

// With `windows`, managers hear the work areas of its outputs.
wl_global *createWindowHintsGlobal(wl_display *display, wm::WindowManager *windows = nullptr);

void sendInteractiveResize(wl_resource *surface, bool active);

} // namespace titanium::wayland

#endif
