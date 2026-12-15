// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TILANUX_WAYLAND_PROTOCOLS_XDG_DIALOG_H_
#define TILANUX_WAYLAND_PROTOCOLS_XDG_DIALOG_H_

#include <wayland-server-core.h>

#include <cstdint>

namespace tilanux::wayland {

constexpr uint32_t kXdgWmDialogVersion = 1;

// A modal xdg_dialog_v1 makes its toplevel window-modal on its parent.
wl_global *createXdgDialogGlobal(wl_display *display);

} // namespace tilanux::wayland

#endif // TILANUX_WAYLAND_PROTOCOLS_XDG_DIALOG_H_
