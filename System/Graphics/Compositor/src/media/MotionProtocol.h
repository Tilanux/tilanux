// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_MEDIA_MOTION_PROTOCOL_H_
#define TILANUX_MEDIA_MOTION_PROTOCOL_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

#include "runtime/ScopedFd.h"

// The conversation between the compositor and tilanux-motion-decoder, the
// helper process that decodes one motion wallpaper. It runs over a
// SOCK_SEQPACKET socket pair, one fixed-size record per packet, plane
// descriptors attached as SCM_RIGHTS. Both ends are built from this header,
// so there is no version negotiation beyond the record's own version field.
//
// Ownership: a frame's descriptors belong to the receiver once delivered.
// The helper keeps the decoded surface behind them out of its decoder's pool
// until the compositor releases the frame by id, attaching a sync_file that
// signals once the GPU has finished reading it (or none, when the frame was
// last sampled a whole presented frame earlier).
namespace tilanux::media::motion {

inline constexpr uint32_t kVersion = 1;
inline constexpr size_t kMaxPlanes = 4;
// Frames the compositor may hold or have asked for at once: the one shown,
// one whose last read is still being fenced, and two ahead of the clock.
// The helper's decoder keeps its own reference surfaces on top of these.
inline constexpr uint32_t kMaxFramesInFlight = 4;

enum class MessageType : uint32_t {
    // Helper to compositor.
    Ready = 1,
    Frame = 2,
    Failed = 3,
    // Compositor to helper.
    Next = 32,
    Release = 33,
};

enum class Failure : uint32_t {
    None = 0,
    // The file cannot be opened or parsed as an MP4.
    Unreadable = 1,
    // It is not the single supported AV1 profile.
    UnsupportedProfile = 2,
    // No hardware AV1 decoder on the render device.
    NoHardwareDecoder = 3,
    // The decoder produces no layout the compositor can import.
    NoImportableFormat = 4,
    DecodeError = 5,
    ProtocolError = 6,
    // A GStreamer element the pipeline needs is not installed.
    PluginMissing = 7,
    // The pipeline did not preroll: caps or allocation were refused.
    NegotiationFailed = 8,
    // A decoded sample without DMA_DRM caps, GstVideoMeta or DMA-BUF planes.
    InvalidFrame = 9,
    // Compositor side: EGL refused the frame's planes.
    ImportFailed = 10,
    // Compositor side: the helper ended without saying why.
    DecoderExited = 11,
};

// Every message is this record; the fields a type does not use are zero.
struct Message {
    uint32_t type = 0;
    uint32_t version = kVersion;
    // Frame and Release.
    uint64_t frameId = 0;
    // Nanoseconds. Frame: its presentation time on the unwrapped timeline
    // (loops counted on, from the position the helper was started at);
    // Ready: the asset's duration.
    int64_t position = 0;
    // Ready and Frame.
    uint32_t width = 0;
    uint32_t height = 0;
    // Frame: the DRM fourcc and modifier, one descriptor per plane.
    uint32_t fourcc = 0;
    uint32_t planeCount = 0;
    uint64_t modifier = 0;
    uint32_t offsets[kMaxPlanes] = {};
    uint32_t strides[kMaxPlanes] = {};
    // Ready.
    uint32_t frameRateNumerator = 0;
    uint32_t frameRateDenominator = 0;
    // Failed.
    uint32_t failure = 0;
    uint32_t reserved = 0;
};
static_assert(std::is_trivially_copyable_v<Message>);
static_assert(sizeof(Message) % 8 == 0);

// False when the socket rejects the record; `fds` are duplicated into the
// packet and stay the caller's.
bool send(int socket, const Message &message, std::span<const int> fds = {});

enum class Receive {
    Message,
    WouldBlock,
    Closed,
    // A record of the wrong size or version, or one with more descriptors
    // than planes; whatever it carried is closed.
    Invalid,
};

// Descriptors delivered with the record are appended to `fds`, owned.
Receive receive(int socket, Message &message, std::vector<ScopedFd> &fds);

// What a failure means, for logs.
const char *describe(Failure failure);

} // namespace tilanux::media::motion

#endif // TILANUX_MEDIA_MOTION_PROTOCOL_H_
