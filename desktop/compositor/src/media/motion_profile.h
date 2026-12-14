// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_MEDIA_MOTION_PROFILE_H_
#define TILANUX_MEDIA_MOTION_PROFILE_H_

#include <chrono>
#include <cstdint>
#include <string>

// The one media profile a motion wallpaper may have: an MP4 holding a single
// AV1 Main video stream, 8-bit 4:2:0, SDR BT.709 with its colour described,
// at most 3840 x 2160 at a constant 30 frames per second, with no audio,
// subtitles or other streams. Nothing else is decoded for a wallpaper.
namespace tilanux::media {

// What a probe of the file found, as the container and the AV1 sequence
// header state it.
struct MotionStreamInfo {
    std::string container;     // "mp4" for an ISO base media file
    std::string codec;         // "av1"
    std::string profile;       // "main", "high" or "professional"
    std::string chromaFormat;  // "4:2:0"
    int bitDepth = 0;
    std::string colorimetry;   // "bt709" for SDR BT.709 limited range
    bool colorDescribed = false;
    int width = 0;
    int height = 0;
    int frameRateNumerator = 0;
    int frameRateDenominator = 0;
    bool constantFrameRate = false;
    std::chrono::nanoseconds duration {0};
    int videoStreams = 0;
    int audioStreams = 0;
    int subtitleStreams = 0;
    int otherStreams = 0;
};

enum class MotionProfileResult {
    Conforming,
    NotMp4,
    NotAv1,
    WrongProfile,
    WrongChroma,
    WrongBitDepth,
    NotBt709,
    TooLarge,
    WrongFrameRate,
    WrongDuration,
    ExtraStreams,
};

struct MotionProfileLimits {
    static constexpr int kMaxWidth = 3840;
    static constexpr int kMaxHeight = 2160;
    static constexpr int kFrameRate = 30;
    // A loop shorter than this flickers; longer only costs disk.
    static constexpr std::chrono::seconds kMinDuration {2};
    static constexpr std::chrono::minutes kMaxDuration {10};
    // A larger file is refused before it is parsed at all.
    static constexpr uint64_t kMaxFileBytes = uint64_t(1) << 30;
};

MotionProfileResult checkMotionProfile(const MotionStreamInfo &info);

// A short English reason, for logs and the probe's output.
const char *describe(MotionProfileResult result);

} // namespace tilanux::media

#endif // TILANUX_MEDIA_MOTION_PROFILE_H_
