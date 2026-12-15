// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/color_mixer.h"

#include <algorithm>
#include <cmath>

#include <utility>

#include "ui/color_provider.h"

namespace tilanux::ui {

ColorRecipe::ColorRecipe(Color color)
    : m_make([color](const ColorProvider&) { return color; })
    , m_fixed(color)
{
}

ColorRecipe::ColorRecipe(std::function<Color(const ColorProvider&)> make)
    : m_make(std::move(make))
{
}

std::function<Color(const ColorProvider&)> ColorRecipe::reference(uint16_t id)
{
    return [id](const ColorProvider& provider) { return provider.get(id); };
}

Color ColorRecipe::resolve(const ColorProvider& provider) const
{
    return m_make(provider);
}

Color ColorRecipe::resolve() const
{
    return m_fixed ? *m_fixed : m_make(ColorProvider::current());
}

bool sameColor(const std::optional<ColorRecipe>& a, const std::optional<ColorRecipe>& b)
{
    if (!a || !b)
        return !a && !b;
    return a->fixedColor() && a->fixedColor() == b->fixedColor();
}

ColorRecipe withAlpha(const ColorRecipe& recipe, double alpha)
{
    return ColorRecipe([recipe, alpha](const ColorProvider& provider) {
        return recipe.resolve(provider).withAlpha(alpha);
    });
}

ColorRecipe lighter(const ColorRecipe& recipe, double factor)
{
    return ColorRecipe([recipe, factor](const ColorProvider& provider) {
        return recipe.resolve(provider).lighter(factor);
    });
}

ColorRecipe darker(const ColorRecipe& recipe, double factor)
{
    return ColorRecipe([recipe, factor](const ColorProvider& provider) {
        return recipe.resolve(provider).darker(factor);
    });
}

ColorRecipe mixed(const ColorRecipe& recipe, Color target, double amount)
{
    return ColorRecipe([recipe, target, amount](const ColorProvider& provider) {
        const Color color = recipe.resolve(provider);
        const double t = std::clamp(amount, 0.0, 1.0);
        const auto channel = [t](uint8_t from, uint8_t to) {
            return uint8_t(std::lround(from + (to - from) * t));
        };
        return Color{channel(color.r, target.r), channel(color.g, target.g), channel(color.b, target.b), color.a};
    });
}

ColorRecipe& ColorMixer::recipe(uint16_t id)
{
    return m_recipes.try_emplace(id, Color{}).first->second;
}

} // namespace tilanux::ui
