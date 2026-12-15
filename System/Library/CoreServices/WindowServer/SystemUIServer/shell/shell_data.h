// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_SHELL_DATA_H_
#define TILANUX_SHELL_SHELL_DATA_H_

#include <string>
#include <string_view>

#include "render/glass.h"
#include "ui/popup_glass.h"

namespace tilanux::shell {

std::string shellDataFile(std::string_view name);
void setShellDataDirectoryForTesting(std::string directory);

// Every value goes through wl_fixed, as tilanux_surface_blur_v1 requests carry
// it.
float glassFixed(double value);

render::GlassParams surfaceGlass(bool dark, ui::SurfaceRole role);

} // namespace tilanux::shell

#endif // TILANUX_SHELL_SHELL_DATA_H_
