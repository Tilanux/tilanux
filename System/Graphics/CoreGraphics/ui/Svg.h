// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include "include/core/SkData.h"
#include "include/core/SkImage.h"
#include "modules/svg/include/SkSVGDOM.h"
#include "ui/Geometry.h"

namespace tilanux::ui {

void registerImageCodecs();
sk_sp<SkSVGDOM> loadSvg(sk_sp<SkData> data);
sk_sp<SkImage> renderSvg(const sk_sp<SkSVGDOM>& svg, int width, const Color* tint, int height = 0);

} // namespace tilanux::ui
