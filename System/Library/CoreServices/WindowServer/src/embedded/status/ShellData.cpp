// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "embedded/status/ShellData.h"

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
    glass.bevel = glassFixed(material.bevel);
    glass.depth = glassFixed(material.depth);
    glass.ior = glassFixed(material.ior);
    glass.profile = glassFixed(material.profile);
    glass.displacement = glassFixed(material.displacement);
    glass.chroma = glassFixed(material.chroma);
    glass.lightAngle = glassFixed(material.lightAngle);
    glass.specularIntensity = glassFixed(material.specularIntensity);
    glass.shininess = glassFixed(material.shininess);
    glass.sheen = glassFixed(material.sheen);
    glass.ambientOcclusion = glassFixed(material.ambientOcclusion);
    glass.ambientOcclusionRadius = glassFixed(material.ambientOcclusionRadius);
    glass.saturation = glassFixed(material.saturation);
    glass.rim = glassFixed(material.rim);
    glass.tintRed = glassFixed(colorComponent(material.tintRed));
    glass.tintGreen = glassFixed(colorComponent(material.tintGreen));
    glass.tintBlue = glassFixed(colorComponent(material.tintBlue));
    glass.tintAlpha = glassFixed(colorComponent(material.tintAlpha));
    return glass;
}

} // namespace tilanux::shell
