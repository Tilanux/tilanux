// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_WALLPAPER_MOTION_DECODER_H_
#define TILANUX_SHELL_WALLPAPER_MOTION_DECODER_H_

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/process.h"
#include "media/motion_protocol.h"

namespace tilanux::base {
class EventLoop;
}

namespace tilanux::render {
class DmaBufDevice;
class VideoFrame;
} // namespace tilanux::render

namespace tilanux::shell {

// A source of one motion asset's decoded frames, in presentation order, one
// per request. Its callbacks run on the loop; none runs after it is destroyed.
class MotionStream
{
public:
    virtual ~MotionStream() = default;

    // Asks for one more frame; at most media::motion::kMaxFramesInFlight
    // frames are held or asked for at once.
    virtual void requestFrame() = 0;

    std::function<void(std::chrono::nanoseconds duration)> onReady;
    std::function<void(std::shared_ptr<render::VideoFrame> frame)> onFrame;
    // The stream is over: decoding failed or the helper ended. Frames already
    // delivered stay valid.
    std::function<void(media::motion::Failure failure)> onFailed;
};

// The stream from a tilanux-motion-decoder process started for the asset,
// its frames imported on `device`.
class MotionDecoder final : public MotionStream
{
public:
    // Null when the helper cannot be started or no render node or importable
    // NV12 layout is known for `device`. `start` is the unwrapped position, in
    // nanoseconds, the first frame continues from.
    static std::unique_ptr<MotionDecoder> start(const std::string &helper, const std::string &path,
                                                render::DmaBufDevice *device, int64_t start,
                                                base::EventLoop *loop = nullptr);
    ~MotionDecoder() override;

    MotionDecoder(const MotionDecoder &) = delete;
    MotionDecoder &operator=(const MotionDecoder &) = delete;

    void requestFrame() override;

    // The helper's arguments for `device`: its render node and the NV12
    // layouts it can import. Empty when there is none.
    static std::vector<std::string> deviceArguments(const render::DmaBufDevice &device);

private:
    struct Channel;

    MotionDecoder(render::DmaBufDevice *device, base::EventLoop &loop);
    void readMessages();
    void handle(const media::motion::Message &message, std::vector<ScopedFd> fds);
    void fail(media::motion::Failure failure);

    render::DmaBufDevice *m_device;
    base::EventLoop &m_loop;
    base::Process m_process;
    // Shared with the frames' release callbacks, which hold it weakly: a frame
    // outliving the decoder releases nothing.
    std::shared_ptr<Channel> m_channel;
    int m_watch = 0;
    bool m_failed = false;
    bool m_firstFrameLogged = false;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_WALLPAPER_MOTION_DECODER_H_
