// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TILANUX_WAYLAND_STATUS_ITEM_H
#define TILANUX_WAYLAND_STATUS_ITEM_H

#include <wayland-server-core.h>

namespace tilanux::wm {
class StatusItems;
}

namespace tilanux::wayland {

wl_global *createStatusItemGlobal(wl_display *display, wm::StatusItems *items);

} // namespace tilanux::wayland

#endif
