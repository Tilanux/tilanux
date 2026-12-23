// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "gpu/Texture.h"
#include "ui/Canvas2d.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkImage.h"
#include "include/gpu/ganesh/GrBackendSurface.h"
#include "include/gpu/ganesh/GrDirectContext.h"
#include "include/gpu/ganesh/SkImageGanesh.h"
#include "include/gpu/ganesh/gl/GrGLBackendSurface.h"
#include "include/gpu/ganesh/gl/GrGLTypes.h"

namespace tilanux::ui {

static constexpr uint64_t invalidModifier = 0x00ffffffffffffffULL;

// The alpha channel of formats with an X in its place is padding.
static bool isOpaque(uint32_t fourcc)
{
    return (fourcc & 0xff) == 'X' || ((fourcc >> 8) & 0xff) == 'X';
}

struct DmaBufImage::Data
{
    int width = 0;
    int height = 0;
    uint32_t fourcc = 0;
    uint64_t modifier = invalidModifier;
    std::vector<Plane> planes;

    std::shared_ptr<gpu::Texture> texture;
    int readyFence = -1;

    ~Data()
    {
        for (const Plane& plane : planes)
            close(plane.fd);
        if (readyFence >= 0)
            close(readyFence);
    }

    // The GPU waits for the owner's drawing before it reads the buffer; the
    // CPU waits where the driver cannot take the fence.
    bool waitForReadyFence()
    {
        if (readyFence < 0)
            return true;
        static const auto createSync = reinterpret_cast<PFNEGLCREATESYNCKHRPROC>(eglGetProcAddress("eglCreateSyncKHR"));
        static const auto waitSync = reinterpret_cast<PFNEGLWAITSYNCKHRPROC>(eglGetProcAddress("eglWaitSyncKHR"));
        static const auto destroySync = reinterpret_cast<PFNEGLDESTROYSYNCKHRPROC>(eglGetProcAddress("eglDestroySyncKHR"));
        const EGLDisplay display = eglGetCurrentDisplay();
        if (createSync && waitSync && destroySync && display != EGL_NO_DISPLAY) {
            // EGL consumes the descriptor on success. Keep the original
            // until the GPU wait is queued or the CPU observes readiness.
            const int copy = fcntl(readyFence, F_DUPFD_CLOEXEC, 0);
            if (copy >= 0) {
                const EGLint attributes[] = {EGL_SYNC_NATIVE_FENCE_FD_ANDROID, copy, EGL_NONE};
                EGLSyncKHR sync = createSync(display, EGL_SYNC_NATIVE_FENCE_ANDROID, attributes);
                if (sync != EGL_NO_SYNC_KHR) {
                    const bool queued = waitSync(display, sync, 0) == EGL_TRUE;
                    destroySync(display, sync);
                    if (queued) {
                        close(readyFence);
                        readyFence = -1;
                        return true;
                    }
                } else {
                    close(copy);
                }
            }
        }
        pollfd ready = {readyFence, POLLIN, 0};
        if (poll(&ready, 1, 1000) <= 0 || !(ready.revents & POLLIN) || (ready.revents & POLLERR))
            return false;
        close(readyFence);
        readyFence = -1;
        return true;
    }

    SkImage* textureImage(GrDirectContext* current)
    {
        if (!texture || texture->owner != current) {
            texture = gpu::makeTexture(current);
            if (!import(current))
                return nullptr;
        }
        return texture->image.get();
    }

    bool import(GrDirectContext* current)
    {
        static const auto createImage
                = reinterpret_cast<PFNEGLCREATEIMAGEKHRPROC>(eglGetProcAddress("eglCreateImageKHR"));
        static const auto targetTexture = reinterpret_cast<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>(
                eglGetProcAddress("glEGLImageTargetTexture2DOES"));
        static const auto destroyImage
                = reinterpret_cast<PFNEGLDESTROYIMAGEKHRPROC>(eglGetProcAddress("eglDestroyImageKHR"));
        const EGLDisplay display = eglGetCurrentDisplay();
        if (!createImage || !destroyImage || !targetTexture || display == EGL_NO_DISPLAY || planes.empty() || planes.size() > 4)
            return false;

        static const EGLint planeKeys[4][5] = {
            {EGL_DMA_BUF_PLANE0_FD_EXT, EGL_DMA_BUF_PLANE0_OFFSET_EXT, EGL_DMA_BUF_PLANE0_PITCH_EXT,
             EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT},
            {EGL_DMA_BUF_PLANE1_FD_EXT, EGL_DMA_BUF_PLANE1_OFFSET_EXT, EGL_DMA_BUF_PLANE1_PITCH_EXT,
             EGL_DMA_BUF_PLANE1_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE1_MODIFIER_HI_EXT},
            {EGL_DMA_BUF_PLANE2_FD_EXT, EGL_DMA_BUF_PLANE2_OFFSET_EXT, EGL_DMA_BUF_PLANE2_PITCH_EXT,
             EGL_DMA_BUF_PLANE2_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE2_MODIFIER_HI_EXT},
            {EGL_DMA_BUF_PLANE3_FD_EXT, EGL_DMA_BUF_PLANE3_OFFSET_EXT, EGL_DMA_BUF_PLANE3_PITCH_EXT,
             EGL_DMA_BUF_PLANE3_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE3_MODIFIER_HI_EXT},
        };
        std::vector<EGLint> attributes = {
            EGL_WIDTH, width, EGL_HEIGHT, height, EGL_LINUX_DRM_FOURCC_EXT, EGLint(fourcc),
        };
        for (size_t i = 0; i < planes.size(); ++i) {
            attributes.insert(attributes.end(), {planeKeys[i][0], planes[i].fd, planeKeys[i][1],
                                                 EGLint(planes[i].offset), planeKeys[i][2],
                                                 EGLint(planes[i].stride)});
            if (modifier != invalidModifier)
                attributes.insert(attributes.end(), {planeKeys[i][3], EGLint(modifier & 0xffffffff),
                                                     planeKeys[i][4], EGLint(modifier >> 32)});
        }
        attributes.push_back(EGL_NONE);
        const EGLImageKHR eglImage = createImage(display, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, nullptr, attributes.data());
        if (eglImage == EGL_NO_IMAGE_KHR)
            return false;

        while (glGetError() != GL_NO_ERROR) {
        }
        glGenTextures(1, &texture->name);
        glBindTexture(GL_TEXTURE_EXTERNAL_OES, texture->name);
        glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        targetTexture(GL_TEXTURE_EXTERNAL_OES, eglImage);
        const bool bound = glGetError() == GL_NO_ERROR;
        // The GL sibling now retains the storage.
        destroyImage(display, eglImage);
        current->resetContext(kTextureBinding_GrGLBackendState);
        if (!bound)
            return false;

        const GrGLTextureInfo info = {GL_TEXTURE_EXTERNAL_OES, texture->name, GL_RGBA8};
        const GrBackendTexture backend = GrBackendTextures::MakeGL(width, height, skgpu::Mipmapped::kNo, info);
        texture->image = SkImages::BorrowTextureFrom(current, backend, kTopLeft_GrSurfaceOrigin, kRGBA_8888_SkColorType,
                                            isOpaque(fourcc) ? kOpaque_SkAlphaType : kPremul_SkAlphaType, nullptr);
        return texture->image != nullptr;
    }
};

DmaBufImage::DmaBufImage() = default;

DmaBufImage::DmaBufImage(int width, int height, uint32_t fourcc, uint64_t modifier, const std::vector<Plane>& planes)
{
    if (width <= 0 || height <= 0 || planes.empty() || planes.size() > 4)
        return;
    auto data = std::make_shared<Data>();
    data->width = width;
    data->height = height;
    data->fourcc = fourcc;
    data->modifier = modifier;
    data->planes.reserve(planes.size());
    for (const Plane& plane : planes) {
        const int fd = fcntl(plane.fd, F_DUPFD_CLOEXEC, 0);
        if (fd < 0)
            return;
        data->planes.push_back({fd, plane.offset, plane.stride});
    }
    d = std::move(data);
}

DmaBufImage::~DmaBufImage() = default;
DmaBufImage::DmaBufImage(const DmaBufImage&) = default;
DmaBufImage& DmaBufImage::operator=(const DmaBufImage&) = default;

int DmaBufImage::width() const
{
    return d ? d->width : 0;
}

int DmaBufImage::height() const
{
    return d ? d->height : 0;
}

void DmaBufImage::setReadyFence(int fd)
{
    if (!d) {
        if (fd >= 0)
            close(fd);
        return;
    }
    if (d->readyFence >= 0)
        close(d->readyFence);
    d->readyFence = fd;
}

bool Canvas2D::drawDmaBufImage(const DmaBufImage& image, const RectF& rect, bool mirrored)
{
    if (!m_canvas || image.isNull())
        return false;
    GrDirectContext* context = GrAsDirectContext(m_canvas->recordingContext());
    if (!context)
        return false;
    SkImage* texture = image.d->textureImage(context);
    if (!texture || !image.d->waitForReadyFence())
        return false;
    drawImage(texture, rect, mirrored);
    return true;
}

} // namespace tilanux::ui
