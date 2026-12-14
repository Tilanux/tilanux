// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// tilanux-motion-decoder: decodes one motion wallpaper for the compositor.
//
//   --probe FILE                      check FILE against the motion profile
//   --poster FILE OUT [--device DEV]  write FILE's first frame to OUT as JPEG
//   --play FILE --device DEV [--format FOURCC:MODIFIER]... [--start NS]
//                                     decode into DMA-BUFs over descriptor 3
//
// The compositor starts it on demand and ends it when playback has come to
// rest, so a decoder fault, a hostile file or a driver hang costs this
// process, never the session. Decoding is hardware only: the pipeline names
// the VA-API AV1 decoder of the render device the compositor composes on,
// and fails rather than falling back to a software decoder. GStreamer and
// its plugins come from the system, dynamically linked.

#include <algorithm>
#include <cerrno>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/pbutils/pbutils.h>
#include <gst/video/video.h>

#include "media/motion_pipeline.h"
#include "media/motion_profile.h"
#include "media/motion_protocol.h"

namespace {

using tilanux::media::MotionProfileLimits;
using tilanux::media::MotionProfileResult;
using tilanux::media::MotionStreamInfo;
namespace motion = tilanux::media::motion;

constexpr int kSocketFd = 3;
constexpr GstClockTime kProbeTimeout = 5 * GST_SECOND;
constexpr GstClockTime kPrerollTimeout = 10 * GST_SECOND;
constexpr GstClockTime kPullTimeout = 20 * GST_MSECOND;
constexpr int kFenceTimeoutMs = 200;

template<typename T, void (*Free)(T *)>
struct Deleter {
    void operator()(T *object) const
    {
        if (object)
            Free(object);
    }
};

void unrefElement(GstElement *element)
{
    gst_object_unref(element);
}
void unrefBus(GstBus *bus)
{
    gst_object_unref(bus);
}
void freeChars(gchar *text)
{
    g_free(text);
}
void unrefInfo(GstDiscovererInfo *info)
{
    g_object_unref(info);
}
void unrefDiscoverer(GstDiscoverer *discoverer)
{
    g_object_unref(discoverer);
}
void unrefCaps(GstCaps *caps)
{
    gst_caps_unref(caps);
}
void unrefSample(GstSample *sample)
{
    gst_sample_unref(sample);
}
void unrefMessage(GstMessage *message)
{
    gst_message_unref(message);
}

using ElementPtr = std::unique_ptr<GstElement, Deleter<GstElement, unrefElement>>;
using BusPtr = std::unique_ptr<GstBus, Deleter<GstBus, unrefBus>>;
using CapsPtr = std::unique_ptr<GstCaps, Deleter<GstCaps, unrefCaps>>;
using SamplePtr = std::unique_ptr<GstSample, Deleter<GstSample, unrefSample>>;
using MessagePtr = std::unique_ptr<GstMessage, Deleter<GstMessage, unrefMessage>>;
using ErrorPtr = std::unique_ptr<GError, Deleter<GError, g_error_free>>;
using CharPtr = std::unique_ptr<gchar, Deleter<gchar, freeChars>>;
using InfoPtr = std::unique_ptr<GstDiscovererInfo, Deleter<GstDiscovererInfo, unrefInfo>>;
using DiscovererPtr = std::unique_ptr<GstDiscoverer, Deleter<GstDiscoverer, unrefDiscoverer>>;

struct StreamList {
    GList *list = nullptr;
    ~StreamList() { gst_discoverer_stream_info_list_free(list); }
    int count() const { return int(g_list_length(list)); }
};

// The process gives up what it never needs before it touches the file:
// privileges it could gain through exec, and priority over the session.
void restrictProcess()
{
    prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
    setpriority(PRIO_PROCESS, 0, 10);
    const rlimit noCore {0, 0};
    setrlimit(RLIMIT_CORE, &noCore);
}

bool fileWithinLimits(const char *path)
{
    struct stat status = {};
    return stat(path, &status) == 0 && S_ISREG(status.st_mode)
            && uint64_t(status.st_size) <= MotionProfileLimits::kMaxFileBytes;
}

std::string capsString(const GstStructure *structure, const char *field)
{
    const gchar *value = structure ? gst_structure_get_string(structure, field) : nullptr;
    return value ? value : "";
}

std::optional<MotionStreamInfo> probe(const char *path)
{
    if (!fileWithinLimits(path))
        return std::nullopt;
    GError *error = nullptr;
    const CharPtr uri(gst_filename_to_uri(path, &error));
    ErrorPtr uriError(error);
    if (!uri)
        return std::nullopt;
    error = nullptr;
    const DiscovererPtr discoverer(gst_discoverer_new(kProbeTimeout, &error));
    ErrorPtr discovererError(error);
    if (!discoverer)
        return std::nullopt;
    error = nullptr;
    const InfoPtr info(gst_discoverer_discover_uri(discoverer.get(), uri.get(), &error));
    ErrorPtr discoverError(error);
    if (!info || gst_discoverer_info_get_result(info.get()) != GST_DISCOVERER_OK)
        return std::nullopt;

    MotionStreamInfo result;
    result.duration = std::chrono::nanoseconds(gst_discoverer_info_get_duration(info.get()));
    if (GstDiscovererStreamInfo *top = gst_discoverer_info_get_stream_info(info.get())) {
        if (GST_IS_DISCOVERER_CONTAINER_INFO(top)) {
            const CapsPtr caps(gst_discoverer_stream_info_get_caps(top));
            const GstStructure *structure = caps ? gst_caps_get_structure(caps.get(), 0) : nullptr;
            // An MP4 is the ISO variant of the QuickTime family; a .mov is not.
            if (structure && gst_structure_has_name(structure, "video/quicktime")
                && capsString(structure, "variant") == "iso")
                result.container = "mp4";
        }
        gst_discoverer_stream_info_unref(top);
    }

    const StreamList all {gst_discoverer_info_get_stream_list(info.get())};
    const StreamList video {gst_discoverer_info_get_video_streams(info.get())};
    const StreamList audio {gst_discoverer_info_get_audio_streams(info.get())};
    const StreamList subtitles {gst_discoverer_info_get_subtitle_streams(info.get())};
    result.videoStreams = video.count();
    result.audioStreams = audio.count();
    result.subtitleStreams = subtitles.count();
    result.otherStreams = std::max(0, all.count() - result.videoStreams - result.audioStreams - result.subtitleStreams);
    if (result.videoStreams != 1)
        return result;

    auto *stream = static_cast<GstDiscovererVideoInfo *>(video.list->data);
    result.width = int(gst_discoverer_video_info_get_width(stream));
    result.height = int(gst_discoverer_video_info_get_height(stream));
    result.frameRateNumerator = int(gst_discoverer_video_info_get_framerate_num(stream));
    result.frameRateDenominator = int(gst_discoverer_video_info_get_framerate_denom(stream));
    // The container's sample table is what states the rate; a variable-rate
    // stream reports none (0/1).
    result.constantFrameRate = result.frameRateNumerator > 0;
    const CapsPtr caps(gst_discoverer_stream_info_get_caps(GST_DISCOVERER_STREAM_INFO(stream)));
    const GstStructure *structure = caps ? gst_caps_get_structure(caps.get(), 0) : nullptr;
    if (structure && gst_structure_has_name(structure, "video/x-av1"))
        result.codec = "av1";
    result.profile = capsString(structure, "profile");
    result.chromaFormat = capsString(structure, "chroma-format");
    guint depth = 0;
    if (structure && gst_structure_get_uint(structure, "bit-depth-luma", &depth))
        result.bitDepth = int(depth);
    result.colorimetry = capsString(structure, "colorimetry");
    result.colorDescribed = !result.colorimetry.empty();
    return result;
}

int runProbe(const char *path)
{
    const std::optional<MotionStreamInfo> info = probe(path);
    if (!info) {
        std::fprintf(stderr, "%s: cannot be read as a media file\n", path);
        return 1;
    }
    std::printf("container=%s\ncodec=%s\nprofile=%s\nchroma=%s\nbit-depth=%d\ncolorimetry=%s\n"
                "width=%d\nheight=%d\nframerate=%d/%d\nduration-ns=%" PRId64 "\n"
                "video=%d\naudio=%d\nsubtitles=%d\nother=%d\n",
                info->container.c_str(), info->codec.c_str(), info->profile.c_str(), info->chromaFormat.c_str(),
                info->bitDepth, info->colorimetry.c_str(), info->width, info->height, info->frameRateNumerator,
                info->frameRateDenominator, int64_t(info->duration.count()), info->videoStreams,
                info->audioStreams, info->subtitleStreams, info->otherStreams);
    const MotionProfileResult result = tilanux::media::checkMotionProfile(*info);
    std::printf("result=%s\n", tilanux::media::describe(result));
    return result == MotionProfileResult::Conforming ? 0 : 2;
}

// The VA plugin registers the elements of its first render device plainly
// (vaav1dec) and those of every other device after its node
// (varenderD129av1dec). Whichever is found, its device-path must be the
// compositor's render node: frames decoded on another GPU would not import.
ElementPtr makeDeviceElement(const std::string &device, const char *suffix, const char *name)
{
    const size_t slash = device.rfind('/');
    const std::string node = slash == std::string::npos ? device : device.substr(slash + 1);
    std::vector<std::string> factories;
    if (node.rfind("renderD", 0) == 0 && node.find_first_not_of("renderD0123456789") == std::string::npos)
        factories.push_back("va" + node + suffix);
    factories.push_back(std::string("va") + suffix);
    for (const std::string &factory : factories) {
        GstElement *made = gst_element_factory_make(factory.c_str(), name);
        if (!made)
            continue;
        ElementPtr element(GST_ELEMENT(gst_object_ref_sink(made)));
        gchar *path = nullptr;
        if (g_object_class_find_property(G_OBJECT_GET_CLASS(element.get()), "device-path"))
            g_object_get(element.get(), "device-path", &path, nullptr);
        const CharPtr owned(path);
        if (path && device == path)
            return element;
        std::fprintf(stderr, "tilanux-motion-decoder: %s decodes on %s, not %s\n", factory.c_str(),
                     path ? path : "an unknown device", device.c_str());
    }
    return nullptr;
}

ElementPtr makeElement(const char *factory, const char *name = nullptr)
{
    GstElement *element = gst_element_factory_make(factory, name);
    return element ? ElementPtr(GST_ELEMENT(gst_object_ref_sink(element))) : nullptr;
}

// qtdemux's pads come once the file is parsed; its video pad joins the chain.
void linkDemuxedVideo(GstElement *, GstPad *pad, gpointer data)
{
    auto *next = static_cast<GstElement *>(data);
    GstPad *sink = gst_element_get_static_pad(next, "sink");
    if (!gst_pad_is_linked(sink)) {
        const CapsPtr caps(gst_pad_get_current_caps(pad));
        const GstStructure *structure = caps ? gst_caps_get_structure(caps.get(), 0) : nullptr;
        if (structure && gst_structure_has_name(structure, "video/x-av1"))
            gst_pad_link(pad, sink);
    }
    gst_object_unref(sink);
}

struct Pipeline {
    ElementPtr pipeline;
    GstElement *sink = nullptr;
    motion::Failure failure = motion::Failure::None;
};

// file ! qtdemux ! queue ! av1parse ! hardware decoder ! [tail...]: the
// chain every mode shares, `tail` linked after the decoder in order.
Pipeline buildPipeline(const char *path, const std::string &device, std::vector<ElementPtr> tail)
{
    Pipeline result;
    ElementPtr source = makeElement("filesrc");
    ElementPtr demux = makeElement("qtdemux");
    ElementPtr queue = makeElement("queue");
    ElementPtr parse = makeElement("av1parse");
    const bool tailMissing = std::any_of(tail.begin(), tail.end(), [](const ElementPtr &element) { return !element; });
    if (!source || !demux || !queue || !parse || tailMissing) {
        std::fprintf(stderr, "tilanux-motion-decoder: filesrc, qtdemux, queue, av1parse or a sink element is "
                             "missing (gstreamer1.0-plugins-base, -good and -bad)\n");
        result.failure = motion::Failure::PluginMissing;
        return result;
    }
    ElementPtr decoder = makeDeviceElement(device, "av1dec", "decoder");
    if (!decoder) {
        std::fprintf(stderr, "tilanux-motion-decoder: no VA-API AV1 decoder on %s\n", device.c_str());
        result.failure = motion::Failure::NoHardwareDecoder;
        return result;
    }
    result.pipeline = ElementPtr(GST_ELEMENT(gst_object_ref_sink(gst_pipeline_new("motion"))));
    g_object_set(source.get(), "location", path, nullptr);
    g_object_set(queue.get(), "max-size-buffers", guint(4), "max-size-bytes", guint(0), "max-size-time",
                 guint64(0), nullptr);
    std::vector<GstElement *> chain {queue.get(), parse.get(), decoder.get()};
    for (const ElementPtr &element : tail)
        chain.push_back(element.get());
    GstBin *bin = GST_BIN(result.pipeline.get());
    gst_bin_add_many(bin, source.get(), demux.get(), nullptr);
    for (GstElement *element : chain)
        gst_bin_add(bin, element);
    bool linked = gst_element_link(source.get(), demux.get());
    for (size_t i = 1; linked && i < chain.size(); ++i)
        linked = gst_element_link(chain[i - 1], chain[i]);
    if (!linked) {
        std::fprintf(stderr, "tilanux-motion-decoder: the decoder's output cannot link to its sink\n");
        result.failure = motion::Failure::NegotiationFailed;
        return result;
    }
    g_signal_connect(demux.get(), "pad-added", G_CALLBACK(linkDemuxedVideo), queue.get());
    result.sink = chain.back();
    return result;
}

// An error message off the bus, logged with its domain, code and debug
// detail, and classed: a refused caps or allocation stops the stream with
// not-negotiated.
motion::Failure reportError(GstMessage *message, const char *stage)
{
    GError *error = nullptr;
    gchar *debug = nullptr;
    gst_message_parse_error(message, &error, &debug);
    const ErrorPtr ownedError(error);
    const CharPtr ownedDebug(debug);
    std::fprintf(stderr, "tilanux-motion-decoder: %s: %s error %d from %s: %s (%s)\n", stage,
                 error ? g_quark_to_string(error->domain) : "unknown", error ? error->code : 0,
                 GST_OBJECT_NAME(GST_MESSAGE_SRC(message)), error ? error->message : "no message",
                 debug ? debug : "no detail");
    const bool negotiation = (error && error->domain == GST_STREAM_ERROR
                              && (error->code == GST_STREAM_ERROR_FORMAT
                                  || error->code == GST_STREAM_ERROR_WRONG_TYPE))
            || (debug && std::strstr(debug, "not-negotiated"));
    return negotiation ? motion::Failure::NegotiationFailed : motion::Failure::DecodeError;
}

bool waitForState(GstElement *pipeline, GstState state)
{
    if (gst_element_set_state(pipeline, state) == GST_STATE_CHANGE_FAILURE)
        return false;
    GstState current = GST_STATE_NULL;
    return gst_element_get_state(pipeline, &current, nullptr, kPrerollTimeout) == GST_STATE_CHANGE_SUCCESS
            && current == state;
}

int runPoster(const char *path, const char *output, const std::string &device)
{
    const std::optional<MotionStreamInfo> info = probe(path);
    if (!info || tilanux::media::checkMotionProfile(*info) != MotionProfileResult::Conforming) {
        std::fprintf(stderr, "%s: not a motion wallpaper\n", path);
        return 2;
    }
    std::vector<ElementPtr> tail;
    tail.push_back(makeDeviceElement(device, "postproc", "postproc"));
    tail.push_back(makeElement("videoconvert"));
    tail.push_back(makeElement("jpegenc"));
    tail.push_back(makeElement("filesink"));
    if (tail[2] && tail[3]) {
        // One frame, then end of stream.
        g_object_set(tail[2].get(), "quality", 92, "snapshot", TRUE, nullptr);
        g_object_set(tail[3].get(), "location", output, nullptr);
    }
    Pipeline pipeline = buildPipeline(path, device, std::move(tail));
    if (pipeline.failure != motion::Failure::None)
        return 1;
    gst_element_set_state(pipeline.pipeline.get(), GST_STATE_PLAYING);
    const BusPtr bus(gst_element_get_bus(pipeline.pipeline.get()));
    const MessagePtr message(gst_bus_timed_pop_filtered(
            bus.get(), kPrerollTimeout, GstMessageType(GST_MESSAGE_EOS | GST_MESSAGE_ERROR)));
    if (message && GST_MESSAGE_TYPE(message.get()) == GST_MESSAGE_ERROR)
        reportError(message.get(), "poster");
    gst_element_set_state(pipeline.pipeline.get(), GST_STATE_NULL);
    if (!message || GST_MESSAGE_TYPE(message.get()) != GST_MESSAGE_EOS) {
        unlink(output);
        return 1;
    }
    return 0;
}

// The decoding session behind descriptor 3.
class Player
{
public:
    Player(Pipeline pipeline, int64_t duration)
        : m_pipeline(std::move(pipeline))
        , m_duration(std::max<int64_t>(1, duration))
        , m_bus(gst_element_get_bus(m_pipeline.pipeline.get()))
    {
    }

    ~Player()
    {
        m_outstanding.clear();
        gst_element_set_state(m_pipeline.pipeline.get(), GST_STATE_NULL);
    }

    // Prerolls (the first frame negotiated, allocated and decoded), seeks
    // to `position` and plays; None, or why not, from the bus while the
    // pipeline still stands.
    motion::Failure start(int64_t position)
    {
        if (!waitForState(m_pipeline.pipeline.get(), GST_STATE_PAUSED)
            || (position > 0 && !seek(position))
            || gst_element_set_state(m_pipeline.pipeline.get(), GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
            if (const std::optional<motion::Failure> failure = busFailure("preroll"))
                return *failure;
            std::fprintf(stderr, "tilanux-motion-decoder: preroll: the pipeline did not pause within %u s\n",
                         unsigned(kPrerollTimeout / GST_SECOND));
            return motion::Failure::NegotiationFailed;
        }
        return motion::Failure::None;
    }

    int run()
    {
        GPollFD busFd {};
        gst_bus_get_pollfd(m_bus.get(), &busFd);
        for (;;) {
            const bool wantFrame = m_credits > 0 && m_outstanding.size() < motion::kMaxFramesInFlight;
            pollfd fds[2] = {{kSocketFd, POLLIN, 0}, {busFd.fd, POLLIN, 0}};
            int ready = 0;
            do {
                ready = poll(fds, 2, wantFrame ? 0 : -1);
            } while (ready < 0 && errno == EINTR);
            if (ready < 0)
                return 1;
            if (fds[0].revents & (POLLHUP | POLLERR | POLLNVAL))
                return 0;
            if ((fds[0].revents & POLLIN) && !readRequests())
                return 0;
            if (const std::optional<motion::Failure> failure = busFailure("playback")) {
                fail(*failure);
                return 1;
            }
            if (wantFrame && !deliverFrame())
                return 1;
        }
    }

    void fail(motion::Failure failure)
    {
        motion::Message message;
        message.type = uint32_t(motion::MessageType::Failed);
        message.failure = uint32_t(failure);
        motion::send(kSocketFd, message);
    }

private:
    bool seek(int64_t position)
    {
        m_serial = position / m_duration;
        const gint64 within = position % m_duration;
        if (!gst_element_seek_simple(m_pipeline.pipeline.get(), GST_FORMAT_TIME,
                                     GstSeekFlags(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE), within))
            return false;
        GstState state = GST_STATE_NULL;
        gst_element_get_state(m_pipeline.pipeline.get(), &state, nullptr, kPrerollTimeout);
        return true;
    }

    bool readRequests()
    {
        for (;;) {
            motion::Message message;
            std::vector<tilanux::ScopedFd> fds;
            switch (motion::receive(kSocketFd, message, fds)) {
            case motion::Receive::WouldBlock:
                return true;
            case motion::Receive::Closed:
                return false;
            case motion::Receive::Invalid:
                fail(motion::Failure::ProtocolError);
                return false;
            case motion::Receive::Message:
                break;
            }
            switch (motion::MessageType(message.type)) {
            case motion::MessageType::Next:
                m_credits = std::min(m_credits + 1, motion::kMaxFramesInFlight);
                break;
            case motion::MessageType::Release:
                release(message.frameId, fds.empty() ? -1 : fds.front().get());
                break;
            default:
                fail(motion::Failure::ProtocolError);
                return false;
            }
        }
    }

    // The decoder may write into the surface again once the GPU has read it.
    void release(uint64_t id, int fence)
    {
        if (fence >= 0) {
            pollfd entry {fence, POLLIN, 0};
            int result = 0;
            do {
                result = poll(&entry, 1, kFenceTimeoutMs);
            } while (result < 0 && errno == EINTR);
        }
        m_outstanding.erase(id);
    }

    // Every message is taken off the bus, so its descriptor stops polling
    // readable; only the first error matters.
    std::optional<motion::Failure> busFailure(const char *stage)
    {
        std::optional<motion::Failure> failure;
        while (const MessagePtr message {gst_bus_pop(m_bus.get())}) {
            if (!failure && GST_MESSAGE_TYPE(message.get()) == GST_MESSAGE_ERROR)
                failure = reportError(message.get(), stage);
        }
        return failure;
    }

    bool deliverFrame()
    {
        GstAppSink *sink = GST_APP_SINK(m_pipeline.sink);
        SamplePtr sample(gst_app_sink_try_pull_sample(sink, kPullTimeout));
        if (!sample) {
            if (gst_app_sink_is_eos(sink)) {
                // The loop: back to the start, one serial on.
                const int64_t next = (m_serial + 1) * m_duration;
                return seek(next);
            }
            return true;
        }
        motion::FrameLayout layout = motion::describeFrame(sample.get());
        if (layout.failure != motion::Failure::None) {
            std::fprintf(stderr, "tilanux-motion-decoder: %s\n", layout.reason.c_str());
            fail(layout.failure);
            return false;
        }
        motion::Message &message = layout.message;
        message.frameId = ++m_lastId;
        GstBuffer *buffer = gst_sample_get_buffer(sample.get());
        const GstSegment *segment = gst_sample_get_segment(sample.get());
        GstClockTime time = GST_BUFFER_PTS(buffer);
        if (segment && GST_CLOCK_TIME_IS_VALID(time))
            time = gst_segment_to_stream_time(segment, GST_FORMAT_TIME, time);
        message.position = m_serial * m_duration + (GST_CLOCK_TIME_IS_VALID(time) ? int64_t(time) : 0);
        if (!motion::send(kSocketFd, message, std::span<const int>(layout.fds, message.planeCount)))
            return false;
        --m_credits;
        m_outstanding.emplace(message.frameId, std::move(sample));
        return true;
    }

    Pipeline m_pipeline;
    const int64_t m_duration;
    BusPtr m_bus;
    int64_t m_serial = 0;
    uint64_t m_lastId = 0;
    uint32_t m_credits = 0;
    std::map<uint64_t, SamplePtr> m_outstanding;
};

int runPlay(const char *path, const std::string &device, const std::vector<std::pair<uint32_t, uint64_t>> &formats,
            int64_t start)
{
    const auto failEarly = [](motion::Failure failure) {
        motion::Message message;
        message.type = uint32_t(motion::MessageType::Failed);
        message.failure = uint32_t(failure);
        motion::send(kSocketFd, message);
        return 1;
    };
    if (fcntl(kSocketFd, F_GETFD) < 0)
        return 1;
    const std::optional<MotionStreamInfo> info = probe(path);
    if (!info)
        return failEarly(motion::Failure::Unreadable);
    if (tilanux::media::checkMotionProfile(*info) != MotionProfileResult::Conforming)
        return failEarly(motion::Failure::UnsupportedProfile);
    if (formats.empty())
        return failEarly(motion::Failure::NoImportableFormat);

    // Only layouts the compositor said it can import are negotiated.
    const CapsPtr caps(motion::frameCaps(formats));
    if (!caps)
        return failEarly(motion::Failure::NoImportableFormat);
    std::vector<ElementPtr> tail;
    tail.push_back(makeElement("capsfilter"));
    tail.push_back(makeElement("appsink", "frames"));
    if (tail[0] && tail[1]) {
        g_object_set(tail[0].get(), "caps", caps.get(), nullptr);
        motion::configureFrameSink(tail[1].get());
    }
    Pipeline pipeline = buildPipeline(path, device, std::move(tail));
    if (pipeline.failure != motion::Failure::None)
        return failEarly(pipeline.failure);

    Player player(std::move(pipeline), int64_t(info->duration.count()));
    if (const motion::Failure failure = player.start(start); failure != motion::Failure::None)
        return failEarly(failure);

    motion::Message ready;
    ready.type = uint32_t(motion::MessageType::Ready);
    ready.position = int64_t(info->duration.count());
    ready.width = uint32_t(info->width);
    ready.height = uint32_t(info->height);
    ready.frameRateNumerator = uint32_t(info->frameRateNumerator);
    ready.frameRateDenominator = uint32_t(info->frameRateDenominator);
    if (!motion::send(kSocketFd, ready))
        return 1;
    return player.run();
}

std::optional<std::pair<uint32_t, uint64_t>> parseFormat(std::string_view text)
{
    const size_t colon = text.find(':');
    if (colon == std::string_view::npos)
        return std::nullopt;
    const std::string fourcc(text.substr(0, colon));
    const std::string modifier(text.substr(colon + 1));
    char *end = nullptr;
    errno = 0;
    const unsigned long long code = std::strtoull(fourcc.c_str(), &end, 0);
    if (errno || *end || code > UINT32_MAX)
        return std::nullopt;
    const unsigned long long layout = std::strtoull(modifier.c_str(), &end, 0);
    if (errno || *end)
        return std::nullopt;
    return std::pair<uint32_t, uint64_t>(uint32_t(code), uint64_t(layout));
}

int usage()
{
    std::fprintf(stderr, "usage: tilanux-motion-decoder --probe FILE\n"
                         "       tilanux-motion-decoder --poster FILE OUT [--device DEV]\n"
                         "       tilanux-motion-decoder --play FILE --device DEV [--format FOURCC:MODIFIER]..."
                         " [--start NS]\n");
    return 64;
}

} // namespace

int main(int argc, char **argv)
{
    restrictProcess();
    gst_init(&argc, &argv);
    if (argc < 3)
        return usage();
    const std::string_view mode = argv[1];
    const char *path = argv[2];
    std::string device = "/dev/dri/renderD128";
    std::vector<std::pair<uint32_t, uint64_t>> formats;
    int64_t start = 0;
    const char *output = nullptr;
    int index = 3;
    if (mode == "--poster") {
        if (argc < 4)
            return usage();
        output = argv[3];
        index = 4;
    }
    for (; index < argc; ++index) {
        const std::string_view option = argv[index];
        if (index + 1 >= argc)
            return usage();
        const char *value = argv[++index];
        if (option == "--device") {
            device = value;
        } else if (option == "--format") {
            const auto format = parseFormat(value);
            if (!format)
                return usage();
            formats.push_back(*format);
        } else if (option == "--start") {
            char *end = nullptr;
            start = std::strtoll(value, &end, 10);
            if (*end || start < 0)
                return usage();
        } else {
            return usage();
        }
    }
    if (mode == "--probe")
        return runProbe(path);
    if (mode == "--poster")
        return runPoster(path, output, device);
    if (mode == "--play")
        return runPlay(path, device, formats, start);
    return usage();
}
