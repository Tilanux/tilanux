// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "shell/shell_data.h"

#include <cmath>

namespace tilanux::shell {

static std::string &dataDirectory()
{
    static std::string directory = TILANUX_SHELL_DATA_DIR;
    return directory;
}

std::string shellDataFile(std::string_view name)
{
    return dataDirectory() + "/" + std::string(name);
}

void setShellDataDirectoryForTesting(std::string directory)
{
    dataDirectory() = std::move(directory);
}

float glassFixed(double value)
{
    // wl_fixed_from_double: 24.8 fixed point, rounded.
    return float(std::round(value * 256.0) / 256.0);
}

static double colorComponent(double value)
{
    return std::round(value * 65535.0) / 65535.0;
}

render::GlassParams surfaceGlass(bool dark, ui::SurfaceRole role)
{
    const auto material = ui::popupGlass(dark, role);
    render::GlassParams glass;
    glass.enabled = true;
    glass.blurSigma = glassFixed(material.blurSigma);
    glass.bevel = 0;
    glass.depth = 0;
    glass.ior = glassFixed(1.0);
    glass.profile = glassFixed(1.0);
    glass.displacement = 0;
    glass.chroma = 0;
    glass.lightAngle = glassFixed(50);
    glass.specularIntensity = 0;
    glass.shininess = glassFixed(42);
    glass.sheen = 0;
    glass.ambientOcclusion = 0;
    glass.ambientOcclusionRadius = glassFixed(4);
    glass.saturation = glassFixed(material.saturation);
    glass.rim = 0;
    glass.tintRed = glassFixed(colorComponent(material.tintRed));
    glass.tintGreen = glassFixed(colorComponent(material.tintGreen));
    glass.tintBlue = glassFixed(colorComponent(material.tintBlue));
    glass.tintAlpha = glassFixed(colorComponent(material.tintAlpha));
    return glass;
}

} // namespace tilanux::shell
