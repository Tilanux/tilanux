// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TITANIUM_DECORATION_OVERVIEW_WINDOW_FRAME_H_
#define TITANIUM_DECORATION_OVERVIEW_WINDOW_FRAME_H_

#include "scene/overview_node.h"

namespace titanium::decoration {

class Theme;

scene::OverviewWindowFrame overviewWindowFrame(const Theme *theme);

} // namespace titanium::decoration

#endif // TITANIUM_DECORATION_OVERVIEW_WINDOW_FRAME_H_
