// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "widgets/IconButton.h"

#include "ui/Icon.h"
#include "widgets/Metrics.h"
#include "widgets/Picture.h"

using namespace tilanux::ui;

namespace settings {

static constexpr Color kWhite = Color::rgb(0xFFFFFF);

IconButton::IconButton(std::string glyph, double size)
    : m_glyph(std::move(glyph))
    , m_size(size)
{
    if (m_glyph.ends_with(".svg")) {
        m_picture = addChild<Picture>(m_glyph);
        m_pictureOverlay = addChild<Picture>(m_glyph);
        m_pictureOverlay->setTint(kWhite);
        m_pictureOverlay->setOpacity(0.5);
        m_pictureOverlay->setVisible(false);
    } else {
        m_icon = addChild<Icon>(m_glyph, size);
        m_overlay = addChild<Icon>(m_glyph, size);
        m_overlay->setColor(kWhite);
        m_overlay->setOpacity(0.5);
        m_overlay->setVisible(false);
    }
}

void IconButton::setColor(std::optional<ColorRecipe> color)
{
    if (m_icon)
        m_icon->setColor(std::move(color));
    else
        m_picture->setTint(std::move(color));
}

double IconButton::trailingOverhang() const
{
    return -metrics::trailingGlyphMargin(m_glyph, m_size);
}

void IconButton::layout()
{
    for (const auto& child : children())
        child->setGeometry(localRect());
}

void IconButton::stateChanged()
{
    ActionButton::stateChanged();
    if (m_overlay)
        m_overlay->setVisible(isPressed());
    if (m_pictureOverlay)
        m_pictureOverlay->setVisible(isPressed());
}

} // namespace settings
