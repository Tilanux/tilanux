// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/ImageFormats.h"

#include <jxl/decode.h>
#include <jxl/resizable_parallel_runner.h>
#include <memory>
#include <utility>

namespace tilanux::ui::image_formats {

JxlImage decodeJxl(std::string_view data, size_t limit)
{
    std::unique_ptr<JxlDecoder, decltype(&JxlDecoderDestroy)> decoder(JxlDecoderCreate(nullptr), JxlDecoderDestroy);
    std::unique_ptr<void, decltype(&JxlResizableParallelRunnerDestroy)> runner(
            JxlResizableParallelRunnerCreate(nullptr), JxlResizableParallelRunnerDestroy);
    if (!decoder || !runner
        || JxlDecoderSubscribeEvents(decoder.get(), JXL_DEC_BASIC_INFO | JXL_DEC_COLOR_ENCODING | JXL_DEC_FULL_IMAGE)
                   != JXL_DEC_SUCCESS
        || JxlDecoderSetParallelRunner(decoder.get(), JxlResizableParallelRunner, runner.get()) != JXL_DEC_SUCCESS
        || JxlDecoderSetUnpremultiplyAlpha(decoder.get(), JXL_TRUE) != JXL_DEC_SUCCESS)
        return {};
    JxlDecoderSetInput(decoder.get(), reinterpret_cast<const uint8_t*>(data.data()), data.size());
    JxlDecoderCloseInput(decoder.get());
    const JxlPixelFormat format{4, JXL_TYPE_UINT8, JXL_NATIVE_ENDIAN, 0};
    std::vector<uint8_t> pixels;
    int width = 0;
    int height = 0;
    bool alpha = false;
    std::vector<uint8_t> icc;
    while (true) {
        const JxlDecoderStatus status = JxlDecoderProcessInput(decoder.get());
        if (status == JXL_DEC_BASIC_INFO) {
            JxlBasicInfo info;
            if (JxlDecoderGetBasicInfo(decoder.get(), &info) != JXL_DEC_SUCCESS)
                return {};
            // The decoder turns the pixels; orientations 5 to 8 swap the sides.
            const bool swaps = info.orientation >= JXL_ORIENT_TRANSPOSE;
            width = int(swaps ? info.ysize : info.xsize);
            height = int(swaps ? info.xsize : info.ysize);
            alpha = info.alpha_bits > 0;
            if (width <= 0 || height <= 0 || size_t(width) > limit / 4 / size_t(height))
                return {};
            JxlResizableParallelRunnerSetThreads(runner.get(),
                                                 JxlResizableParallelRunnerSuggestThreads(info.xsize, info.ysize));
        } else if (status == JXL_DEC_COLOR_ENCODING) {
            // Taken only by images in the codec's own colour space; others come
            // in their file's colours, which the target profile then names.
            JxlColorEncoding srgb = {};
            srgb.color_space = JXL_COLOR_SPACE_RGB;
            srgb.white_point = JXL_WHITE_POINT_D65;
            srgb.primaries = JXL_PRIMARIES_SRGB;
            srgb.transfer_function = JXL_TRANSFER_FUNCTION_SRGB;
            srgb.rendering_intent = JXL_RENDERING_INTENT_PERCEPTUAL;
            JxlDecoderSetPreferredColorProfile(decoder.get(), &srgb);
            size_t iccSize = 0;
            if (JxlDecoderGetICCProfileSize(decoder.get(), JXL_COLOR_PROFILE_TARGET_DATA, &iccSize)
                == JXL_DEC_SUCCESS) {
                if (iccSize > limit)
                    return {};
                icc.resize(iccSize);
                if (JxlDecoderGetColorAsICCProfile(decoder.get(), JXL_COLOR_PROFILE_TARGET_DATA, icc.data(),
                                                   icc.size())
                    != JXL_DEC_SUCCESS)
                    icc.clear();
            }
        } else if (status == JXL_DEC_NEED_IMAGE_OUT_BUFFER) {
            size_t needed = 0;
            if (JxlDecoderImageOutBufferSize(decoder.get(), &format, &needed) != JXL_DEC_SUCCESS
                || needed != size_t(width) * size_t(height) * 4)
                return {};
            pixels.resize(needed);
            if (JxlDecoderSetImageOutBuffer(decoder.get(), &format, pixels.data(), needed) != JXL_DEC_SUCCESS)
                return {};
        } else if (status == JXL_DEC_FULL_IMAGE || status == JXL_DEC_SUCCESS) {
            // Only the first frame of an animation.
            break;
        } else {
            return {};
        }
    }
    return {width, height, alpha, std::move(pixels), std::move(icc)};
}

} // namespace tilanux::ui::image_formats
