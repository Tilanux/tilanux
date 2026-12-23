// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Shells/Wallpaper/MotionDecoder.h"

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include <drm_fourcc.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <xf86drm.h>

#include "base/EventLoop.h"
#include "runtime/Logging.h"
#include "render/DmaBuf.h"
#include "render/VideoFrame.h"

namespace tilanux::shell {

namespace motion = media::motion;

namespace {

// What the helper inherits of the session's environment: where its caches
// and drivers are, and nothing that reaches the session's buses or displays.
constexpr std::array kForwardedEnvironment {
        "HOME",           "XDG_CACHE_HOME",     "LANG",
        "LIBVA_DRIVER_NAME", "LIBVA_DRIVERS_PATH", "GST_PLUGIN_SYSTEM_PATH",
        "GST_PLUGIN_PATH", "GST_REGISTRY",       "GST_DEBUG",
};

std::vector<std::string> helperEnvironment()
{
    std::vector<std::string> environment {"PATH=/usr/bin:/bin"};
    for (const char *name : kForwardedEnvironment) {
        if (const char *value = std::getenv(name))
            environment.push_back(std::string(name) + '=' + value);
    }
    return environment;
}

std::string renderNode(dev_t device)
{
    if (device == 0)
        return {};
    drmDevicePtr info = nullptr;
    if (drmGetDeviceFromDevId(device, 0, &info) != 0 || !info)
        return {};
    std::string node;
    if (info->available_nodes & (1 << DRM_NODE_RENDER))
        node = info->nodes[DRM_NODE_RENDER];
    drmFreeDevice(&info);
    return node;
}

bool importable(const render::DmaBufDevice &device, uint32_t fourcc, uint64_t modifier)
{
    const auto it = device.dmaBufFormats().find(fourcc);
    if (it == device.dmaBufFormats().end())
        return false;
    // An empty list is the implicit modifier only, which a decoder's linear
    // export satisfies.
    if (it->second.empty())
        return modifier == DRM_FORMAT_MOD_LINEAR;
    for (const uint64_t supported : it->second) {
        if (supported == modifier)
            return true;
    }
    return false;
}

} // namespace

struct MotionDecoder::Channel {
    ScopedFd socket;
};

MotionDecoder::MotionDecoder(render::DmaBufDevice *device, base::EventLoop &loop)
    : m_device(device)
    , m_loop(loop)
    , m_process(&loop)
    , m_channel(std::make_shared<Channel>())
{
}

std::vector<std::string> MotionDecoder::deviceArguments(const render::DmaBufDevice &device)
{
    const std::string node = renderNode(device.dmaBufMainDevice());
    if (node.empty())
        return {};
    std::vector<std::string> arguments {"--device", node};
    const auto it = device.dmaBufFormats().find(DRM_FORMAT_NV12);
    if (it == device.dmaBufFormats().end())
        return {};
    const auto addFormat = [&arguments](uint64_t modifier) {
        char text[48];
        std::snprintf(text, sizeof(text), "0x%08" PRIx32 ":0x%016" PRIx64, uint32_t(DRM_FORMAT_NV12), modifier);
        arguments.push_back("--format");
        arguments.push_back(text);
    };
    if (it->second.empty())
        addFormat(DRM_FORMAT_MOD_LINEAR);
    for (const uint64_t modifier : it->second) {
        if (modifier != DRM_FORMAT_MOD_INVALID)
            addFormat(modifier);
    }
    return arguments;
}

std::unique_ptr<MotionDecoder> MotionDecoder::start(const std::string &helper, const std::string &path,
                                                    render::DmaBufDevice *device, int64_t start,
                                                    base::EventLoop *loop)
{
    base::EventLoop *eventLoop = loop ? loop : base::EventLoop::current();
    if (!device || !eventLoop)
        return nullptr;
    std::vector<std::string> arguments = deviceArguments(*device);
    if (arguments.empty()) {
        CF_WARNING(cfRender) << "Motion wallpaper: the renderer has no render node or imports no NV12 layout;"
                             << "showing the poster";
        return nullptr;
    }
    int sockets[2] = {-1, -1};
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, sockets) != 0)
        return nullptr;
    ScopedFd local(sockets[0]);
    ScopedFd remote(sockets[1]);

    std::unique_ptr<MotionDecoder> decoder(new MotionDecoder(device, *eventLoop));
    arguments.insert(arguments.begin(), {"--play", path});
    arguments.push_back("--start");
    arguments.push_back(std::to_string(std::max<int64_t>(0, start)));
    decoder->m_process.setInheritedFd(remote.get());
    decoder->m_process.setEnvironment(helperEnvironment());
    decoder->m_process.setOomProtectionDropped(true);
    decoder->m_process.setStandardErrorForwarded(true);
    MotionDecoder *raw = decoder.get();
    decoder->m_process.onFinished = [raw](int exitCode, bool crashed) {
        // A helper that reported its failure has already been heard.
        if (!raw->m_failed)
            CF_WARNING(cfRender) << "Motion wallpaper decoder ended with" << (crashed ? "signal" : "status")
                                 << exitCode;
        raw->fail(motion::Failure::DecoderExited);
    };
    if (!decoder->m_process.start(helper, arguments)) {
        CF_WARNING(cfRender) << "Motion wallpaper: cannot start" << helper;
        return nullptr;
    }
    // The child holds its end now; the parent's copy would keep the socket
    // open after the child is gone.
    remote.reset();
    decoder->m_channel->socket = std::move(local);
    decoder->m_watch = eventLoop->watch(decoder->m_channel->socket.get(), EPOLLIN, [raw](uint32_t events) {
        if (events & EPOLLIN)
            raw->readMessages();
        if ((events & (EPOLLHUP | EPOLLERR)) && !(events & EPOLLIN))
            raw->fail(motion::Failure::DecoderExited);
    });
    if (!decoder->m_watch)
        return nullptr;
    return decoder;
}

MotionDecoder::~MotionDecoder()
{
    if (m_watch)
        m_loop.unwatch(m_watch);
    m_process.onFinished = nullptr;
    // Closing the socket ends the helper's loop; the process waits for it.
    m_channel.reset();
    m_process.terminate();
}

void MotionDecoder::requestFrame()
{
    if (m_failed || !m_channel)
        return;
    motion::Message message;
    message.type = uint32_t(motion::MessageType::Next);
    if (!motion::send(m_channel->socket.get(), message))
        fail(motion::Failure::DecodeError);
}

void MotionDecoder::readMessages()
{
    while (m_channel && !m_failed) {
        motion::Message message;
        std::vector<ScopedFd> fds;
        switch (motion::receive(m_channel->socket.get(), message, fds)) {
        case motion::Receive::WouldBlock:
            return;
        case motion::Receive::Closed:
            fail(motion::Failure::DecoderExited);
            return;
        case motion::Receive::Invalid:
            fail(motion::Failure::ProtocolError);
            return;
        case motion::Receive::Message:
            handle(message, std::move(fds));
            break;
        }
    }
}

void MotionDecoder::handle(const motion::Message &message, std::vector<ScopedFd> fds)
{
    switch (motion::MessageType(message.type)) {
    case motion::MessageType::Ready:
        if (onReady)
            onReady(std::chrono::nanoseconds(message.position));
        return;
    case motion::MessageType::Failed:
        fail(motion::Failure(message.failure));
        return;
    case motion::MessageType::Frame:
        break;
    default:
        fail(motion::Failure::ProtocolError);
        return;
    }

    const auto release = [channel = std::weak_ptr<Channel>(m_channel), id = message.frameId](render::SyncFence fence) {
        const std::shared_ptr<Channel> alive = channel.lock();
        if (!alive)
            return;
        motion::Message reply;
        reply.type = uint32_t(motion::MessageType::Release);
        reply.frameId = id;
        const int fd = fence.get();
        motion::send(alive->socket.get(), reply, fd >= 0 ? std::span<const int>(&fd, 1) : std::span<const int>());
    };
    if (message.planeCount == 0 || fds.size() != message.planeCount || message.width == 0 || message.height == 0) {
        release(render::SyncFence());
        fail(motion::Failure::ProtocolError);
        return;
    }
    if (!importable(*m_device, message.fourcc, message.modifier)) {
        CF_WARNING(cfRender).printf("Motion wallpaper: the decoder sent layout %08x:%016" PRIx64
                                    ", which was not offered", message.fourcc, message.modifier);
        release(render::SyncFence());
        fail(motion::Failure::NoImportableFormat);
        return;
    }
    render::DmaBufAttributes attributes;
    attributes.size = base::Size(int(message.width), int(message.height));
    attributes.format = message.fourcc;
    attributes.modifier = message.modifier;
    attributes.yuvColorSpace = render::YuvColorSpace::Bt709;
    attributes.yuvRange = render::YuvRange::Limited;
    for (uint32_t plane = 0; plane < message.planeCount; ++plane) {
        render::DmaBufPlane entry;
        entry.fd = std::move(fds[plane]);
        entry.offset = message.offsets[plane];
        entry.stride = message.strides[plane];
        attributes.planes.push_back(std::move(entry));
    }
    std::shared_ptr<render::Texture> texture = m_device->importDmaBuf(attributes);
    if (!texture) {
        CF_WARNING(cfRender).printf("Motion wallpaper: EGL cannot import a %ux%u frame of layout %08x:%016" PRIx64
                                    " in %u planes", message.width, message.height, message.fourcc,
                                    message.modifier, message.planeCount);
        release(render::SyncFence());
        fail(motion::Failure::ImportFailed);
        return;
    }
    if (!m_firstFrameLogged) {
        m_firstFrameLogged = true;
        CF_INFO(cfRender).printf("Motion wallpaper: decoding %ux%u frames of layout %08x:%016" PRIx64
                                 " in hardware", message.width, message.height, message.fourcc, message.modifier);
    }
    texture->contentOpaque = true;
    auto frame = std::make_shared<render::VideoFrame>(std::move(attributes), std::move(texture), m_device,
                                                      message.position, release);
    if (onFrame)
        onFrame(std::move(frame));
}

void MotionDecoder::fail(motion::Failure failure)
{
    if (m_failed)
        return;
    m_failed = true;
    if (failure != motion::Failure::DecoderExited)
        CF_WARNING(cfRender) << "Motion wallpaper failed:" << motion::describe(failure) << "; showing the poster";
    if (m_watch) {
        m_loop.unwatch(m_watch);
        m_watch = 0;
    }
    if (onFailed)
        onFailed(failure);
}

} // namespace tilanux::shell
