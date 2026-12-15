// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TILANUX_DECORATION_OVERVIEW_WINDOW_FRAME_H_
#define TILANUX_DECORATION_OVERVIEW_WINDOW_FRAME_H_

#include "scene/overview_node.h"

namespace tilanux::decoration {

class Theme;

scene::OverviewWindowFrame overviewWindowFrame(const Theme *theme);

} // namespace tilanux::decoration

#endif // TILANUX_DECORATION_OVERVIEW_WINDOW_FRAME_H_
