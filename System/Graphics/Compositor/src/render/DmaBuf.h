// Copyright 2019 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE.chromium file.
//
// Upstream: chromium/src/ui/gfx/native_pixmap_handle.h
//           chromium/src/gpu/command_buffer/common/capabilities.h
// Revision: 7acd40ddefff49c9d36144999aafdbb674dbd07a
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_RENDER_DMABUF_H_
#define TILANUX_RENDER_DMABUF_H_

#include <sys/types.h>

#include <cstdint>
#include <map>
#include <memory>
#include <vector>


#include "runtime/ScopedFd.h"
#include "render/Texture.h"
#include "base/Geometry.h"

namespace tilanux::render {

// linux-dmabuf allows at most four planes per buffer.
constexpr size_t kMaxDmaBufPlanes = 4;

struct DmaBufPlane {
    ScopedFd fd;
    uint32_t offset = 0;
    uint32_t stride = 0;
};

// How a YUV buffer's samples convert to RGB. Clients' buffers leave both
// unspecified, which leaves the choice to the driver; a decoder that knows
// its stream's colour states it.
enum class YuvColorSpace {
    Unspecified,
    Bt709,
};
enum class YuvRange {
    Unspecified,
    Limited,
    Full,
};

// One modifier shared by every plane; kept whole so the same description can go
// to KMS for scanout.
struct DmaBufAttributes {
    base::Size size;
    uint32_t format = 0; // DRM fourcc
    uint64_t modifier = 0;
    bool yInvert = false;
    std::vector<DmaBufPlane> planes;
    YuvColorSpace yuvColorSpace = YuvColorSpace::Unspecified;
    YuvRange yuvRange = YuvRange::Unspecified;
};

// DRM_FORMAT_MOD_INVALID stands for the implicit modifier.
using DmaBufFormats = std::map<uint32_t, std::vector<uint64_t>>;

// Null in tests and headless runs, in which case no linux-dmabuf global is
// advertised.
class DmaBufDevice
{
public:
    virtual ~DmaBufDevice() = default;

    virtual const DmaBufFormats& dmaBufFormats() const = 0;

    // 0 when it could not be determined, which downgrades the advertised
    // protocol version.
    virtual dev_t dmaBufMainDevice() const = 0;

    // The plane fds must outlive the returned texture; null when the import
    // fails.
    virtual std::shared_ptr<Texture> importDmaBuf(const DmaBufAttributes& attributes) = 0;
};

} // namespace tilanux::render

#endif // TILANUX_RENDER_DMABUF_H_
