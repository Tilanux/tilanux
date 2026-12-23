// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <atomic>
#include <memory>
#include "include/core/SkImage.h"
#include "include/core/SkSurface.h"

class GrDirectContext;
class GrRecordingContext;

namespace tilanux::ui::gpu {

// The drawing context retains the last reference until submitted work is
// flushed. Client handles can disappear on other threads or outlive the GPU.
struct Texture
{
    std::atomic<GrRecordingContext*> owner = nullptr;
    sk_sp<SkSurface> surface;
    sk_sp<SkImage> image;
    unsigned int name = 0;
};

std::shared_ptr<Texture> makeTexture(GrRecordingContext* context);
void collectTextures(GrDirectContext* context);
void releaseTextures(GrDirectContext* context);

} // namespace tilanux::ui::gpu
