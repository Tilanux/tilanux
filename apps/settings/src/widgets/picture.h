// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <optional>
#include <string>

#include "ui/color_mixer.h"
#include "ui/image.h"
#include "ui/view.h"

namespace settings {

// The path of one of settings' installed files, such as "images/light_mode.svg".
std::string dataPath(const std::string& name);
// Where dataPath() looks; tests point it at the source tree.
void setDataDirectory(std::string directory);

// The Titanium wordmark, the OS identity every program shares; packaged by
// titanium-release at /usr/share/titanium/wordmark.png.
std::string wordmarkPath();

// One of settings' own pictures, drawn to fill the view, optionally tinted
// and clipped to rounded corners. SVG files rasterise into the view; a
// raster file (PNG, JPEG, WebP) is decoded once and drawn fitted into it,
// its shape kept.
class Picture : public titanium::ui::View
{
public:
    explicit Picture(std::string path = {});

    void setPath(std::string path);
    void setTint(std::optional<titanium::ui::ColorRecipe> tint);
    void setCornerRadius(double radius);

protected:
    void paint(titanium::ui::Painter& painter) override;

private:
    // The raster pixels, decoded the first time they are drawn; empty for an
    // SVG and for a raster file that cannot be read.
    void ensureDecoded();

    std::string m_path;
    titanium::ui::Image m_image;
    bool m_decoded = false;
    std::optional<titanium::ui::ColorRecipe> m_tint;
    double m_radius = 0;
};

} // namespace settings
