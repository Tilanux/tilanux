// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "media/motion_profile.h"

namespace tilanux::media {

MotionProfileResult checkMotionProfile(const MotionStreamInfo &info)
{
    using Limits = MotionProfileLimits;
    if (info.container != "mp4")
        return MotionProfileResult::NotMp4;
    if (info.videoStreams != 1 || info.audioStreams != 0 || info.subtitleStreams != 0 || info.otherStreams != 0)
        return MotionProfileResult::ExtraStreams;
    if (info.codec != "av1")
        return MotionProfileResult::NotAv1;
    if (info.profile != "main")
        return MotionProfileResult::WrongProfile;
    if (info.chromaFormat != "4:2:0")
        return MotionProfileResult::WrongChroma;
    if (info.bitDepth != 8)
        return MotionProfileResult::WrongBitDepth;
    // Untagged video is not assumed to be BT.709: what it really is would
    // show as wrong colour, so it is refused instead.
    if (!info.colorDescribed || info.colorimetry != "bt709")
        return MotionProfileResult::NotBt709;
    if (info.width <= 0 || info.height <= 0 || info.width > Limits::kMaxWidth || info.height > Limits::kMaxHeight)
        return MotionProfileResult::TooLarge;
    if (!info.constantFrameRate || info.frameRateDenominator <= 0
        || info.frameRateNumerator != Limits::kFrameRate * info.frameRateDenominator)
        return MotionProfileResult::WrongFrameRate;
    if (info.duration < Limits::kMinDuration || info.duration > Limits::kMaxDuration)
        return MotionProfileResult::WrongDuration;
    return MotionProfileResult::Conforming;
}

const char *describe(MotionProfileResult result)
{
    switch (result) {
    case MotionProfileResult::Conforming:
        return "conforms to the motion wallpaper profile";
    case MotionProfileResult::NotMp4:
        return "not an MP4 file";
    case MotionProfileResult::NotAv1:
        return "the video is not AV1";
    case MotionProfileResult::WrongProfile:
        return "the AV1 profile is not Main";
    case MotionProfileResult::WrongChroma:
        return "the chroma format is not 4:2:0";
    case MotionProfileResult::WrongBitDepth:
        return "the bit depth is not 8";
    case MotionProfileResult::NotBt709:
        return "the colour is not tagged SDR BT.709";
    case MotionProfileResult::TooLarge:
        return "the picture is larger than 3840x2160";
    case MotionProfileResult::WrongFrameRate:
        return "the frame rate is not a constant 30 per second";
    case MotionProfileResult::WrongDuration:
        return "the duration is outside 2 seconds to 10 minutes";
    case MotionProfileResult::ExtraStreams:
        return "the file holds streams besides one video";
    }
    return "unknown";
}

} // namespace tilanux::media
