// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "ui/AssistantMetrics.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace tilanux::ui {

SizeF assistantWindowSize(double outputLogicalWidth)
{
    using namespace assistant;
    if (!std::isfinite(outputLogicalWidth) || outputLogicalWidth < 1)
        return {kWindowWidth, kWindowHeight};
    const double wanted = std::round(outputLogicalWidth * kWindowWidthFraction);
    // Small displays: below the floor the window takes the output's whole
    // logical width instead of overflowing it, and the pages lay out at that
    // width down to their minimum content width. The caller still fits the
    // window into the work area.
    const double width =
            std::min(std::clamp(wanted, kWindowWidth, kMaximumWindowWidth), std::floor(outputLogicalWidth));
    return {width, std::round(width / std::numbers::sqrt2)};
}

} // namespace tilanux::ui
