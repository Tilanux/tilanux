// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <poll.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "media/motion_profile.h"
#include "media/motion_protocol.h"

extern char **environ;

namespace motion = tilanux::media::motion;
using tilanux::ScopedFd;
using tilanux::media::MotionProfileResult;
using tilanux::media::MotionStreamInfo;

namespace {

struct SocketPair {
    ScopedFd a;
    ScopedFd b;
    SocketPair()
    {
        int fds[2] = {-1, -1};
        EXPECT_EQ(socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, fds), 0);
        a.reset(fds[0]);
        b.reset(fds[1]);
    }
};

ino_t inode(int fd)
{
    struct stat info = {};
    fstat(fd, &info);
    return info.st_ino;
}

MotionStreamInfo conforming()
{
    MotionStreamInfo info;
    info.container = "mp4";
    info.codec = "av1";
    info.profile = "main";
    info.chromaFormat = "4:2:0";
    info.bitDepth = 8;
    info.colorimetry = "bt709";
    info.colorDescribed = true;
    info.width = 3840;
    info.height = 2160;
    info.frameRateNumerator = 30;
    info.frameRateDenominator = 1;
    info.constantFrameRate = true;
    info.duration = std::chrono::seconds(20);
    info.videoStreams = 1;
    return info;
}

int runHelper(const std::vector<std::string> &arguments)
{
    std::vector<char *> argv {const_cast<char *>(TILANUX_TEST_MOTION_DECODER)};
    for (const std::string &argument : arguments)
        argv.push_back(const_cast<char *>(argument.c_str()));
    argv.push_back(nullptr);
    pid_t pid = -1;
    if (posix_spawn(&pid, TILANUX_TEST_MOTION_DECODER, nullptr, nullptr, argv.data(), environ) != 0)
        return -1;
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// Runs the helper in play mode with `socket` as its descriptor 3, as the
// compositor does, and returns the first record it sends.
std::optional<motion::Message> playAndListen(const std::vector<std::string> &arguments, SocketPair &sockets)
{
    std::vector<char *> argv {const_cast<char *>(TILANUX_TEST_MOTION_DECODER)};
    for (const std::string &argument : arguments)
        argv.push_back(const_cast<char *>(argument.c_str()));
    argv.push_back(nullptr);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, sockets.b.get(), 3);
    pid_t pid = -1;
    const int spawned = posix_spawn(&pid, TILANUX_TEST_MOTION_DECODER, &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    if (spawned != 0)
        return std::nullopt;
    sockets.b.reset();
    pollfd entry {sockets.a.get(), POLLIN, 0};
    std::optional<motion::Message> first;
    if (poll(&entry, 1, 30000) == 1) {
        motion::Message message;
        std::vector<ScopedFd> fds;
        if (motion::receive(sockets.a.get(), message, fds) == motion::Receive::Message)
            first = message;
    }
    sockets.a.reset();
    int status = 0;
    waitpid(pid, &status, 0);
    return first;
}

const std::string kAsset = std::string(TILANUX_TEST_MOTION_ASSETS) + "/steens-clouds.mp4";

} // namespace

// Without a hardware decoder on the named device the helper says so,
// specifically, over the socket: the compositor keeps the poster and the
// log names the cause.
TEST(MotionDecoderProcessTest, AMissingHardwareDecoderIsReportedAsSuch)
{
    if (!std::filesystem::exists(kAsset))
        GTEST_SKIP() << "no wallpaper assets beside this source tree";
    SocketPair sockets;
    const auto reply = playAndListen({"--play", kAsset, "--device", "/dev/dri/renderD250", "--format",
                                      "0x3231564e:0x0000000000000000"},
                                     sockets);
    ASSERT_TRUE(reply);
    EXPECT_EQ(reply->type, uint32_t(motion::MessageType::Failed));
    EXPECT_EQ(motion::Failure(reply->failure), motion::Failure::NoHardwareDecoder) << motion::describe(
            motion::Failure(reply->failure));
}

TEST(MotionDecoderProcessTest, NoOfferedLayoutIsReportedAsSuch)
{
    if (!std::filesystem::exists(kAsset))
        GTEST_SKIP() << "no wallpaper assets beside this source tree";
    SocketPair sockets;
    const auto reply = playAndListen({"--play", kAsset, "--device", "/dev/dri/renderD250"}, sockets);
    ASSERT_TRUE(reply);
    EXPECT_EQ(reply->type, uint32_t(motion::MessageType::Failed));
    EXPECT_EQ(motion::Failure(reply->failure), motion::Failure::NoImportableFormat);
}

// A frame's plane descriptors arrive as the receiver's own: new numbers for
// the same buffers, closed with the receiver's ScopedFds.
TEST(MotionProtocolTest, FramesCarryTheirPlanesAcrossTheSocket)
{
    SocketPair sockets;
    ScopedFd plane(memfd_create("plane", MFD_CLOEXEC));
    ASSERT_TRUE(plane.isValid());
    motion::Message frame;
    frame.type = uint32_t(motion::MessageType::Frame);
    frame.frameId = 7;
    frame.position = 1'000'000'000;
    frame.planeCount = 2;
    const int planes[] = {plane.get(), plane.get()};
    ASSERT_TRUE(motion::send(sockets.a.get(), frame, planes));

    motion::Message received;
    std::vector<ScopedFd> fds;
    ASSERT_EQ(motion::receive(sockets.b.get(), received, fds), motion::Receive::Message);
    EXPECT_EQ(received.frameId, 7u);
    EXPECT_EQ(received.position, 1'000'000'000);
    ASSERT_EQ(fds.size(), 2u);
    for (const ScopedFd &fd : fds) {
        EXPECT_NE(fd.get(), plane.get());
        EXPECT_EQ(inode(fd.get()), inode(plane.get()));
    }
    EXPECT_EQ(motion::receive(sockets.b.get(), received, fds), motion::Receive::WouldBlock);
}

// A record of the wrong size is refused, and whatever it carried is closed
// rather than handed on.
TEST(MotionProtocolTest, MalformedRecordsAreRefused)
{
    SocketPair sockets;
    const char garbage[5] = {1, 2, 3, 4, 5};
    ASSERT_EQ(::send(sockets.a.get(), garbage, sizeof(garbage), 0), ssize_t(sizeof(garbage)));
    motion::Message received;
    std::vector<ScopedFd> fds;
    EXPECT_EQ(motion::receive(sockets.b.get(), received, fds), motion::Receive::Invalid);
    EXPECT_TRUE(fds.empty());

    motion::Message stale;
    stale.version = motion::kVersion + 1;
    ASSERT_TRUE(motion::send(sockets.a.get(), stale));
    EXPECT_EQ(motion::receive(sockets.b.get(), received, fds), motion::Receive::Invalid);

    sockets.a.reset();
    EXPECT_EQ(motion::receive(sockets.b.get(), received, fds), motion::Receive::Closed);
}

TEST(MotionProfileTest, AcceptsOnlyTheSingleProfile)
{
    EXPECT_EQ(checkMotionProfile(conforming()), MotionProfileResult::Conforming);
    const auto with = [](auto change) {
        MotionStreamInfo info = conforming();
        change(info);
        return checkMotionProfile(info);
    };
    EXPECT_EQ(with([](auto &i) { i.container = ""; }), MotionProfileResult::NotMp4);
    EXPECT_EQ(with([](auto &i) { i.codec = "h264"; }), MotionProfileResult::NotAv1);
    EXPECT_EQ(with([](auto &i) { i.profile = "high"; }), MotionProfileResult::WrongProfile);
    EXPECT_EQ(with([](auto &i) { i.chromaFormat = "4:4:4"; }), MotionProfileResult::WrongChroma);
    EXPECT_EQ(with([](auto &i) { i.bitDepth = 10; }), MotionProfileResult::WrongBitDepth);
    EXPECT_EQ(with([](auto &i) { i.colorimetry = "bt2100-pq"; }), MotionProfileResult::NotBt709);
    // Untagged colour is not taken for BT.709.
    EXPECT_EQ(with([](auto &i) { i.colorDescribed = false; }), MotionProfileResult::NotBt709);
    EXPECT_EQ(with([](auto &i) { i.width = 4096; }), MotionProfileResult::TooLarge);
    EXPECT_EQ(with([](auto &i) { i.frameRateNumerator = 60; }), MotionProfileResult::WrongFrameRate);
    EXPECT_EQ(with([](auto &i) {
                  i.frameRateNumerator = 30000;
                  i.frameRateDenominator = 1001;
              }),
              MotionProfileResult::WrongFrameRate);
    EXPECT_EQ(with([](auto &i) { i.constantFrameRate = false; }), MotionProfileResult::WrongFrameRate);
    EXPECT_EQ(with([](auto &i) { i.audioStreams = 1; }), MotionProfileResult::ExtraStreams);
    EXPECT_EQ(with([](auto &i) { i.subtitleStreams = 1; }), MotionProfileResult::ExtraStreams);
    EXPECT_EQ(with([](auto &i) { i.duration = std::chrono::seconds(1); }), MotionProfileResult::WrongDuration);
}

// The helper's probe, on the curated collection as it ships: every video
// conforms, and a poster (a JPEG) does not pass for one.
TEST(MotionProfileTest, TheCuratedCollectionConforms)
{
    namespace fs = std::filesystem;
    const fs::path directory = TILANUX_TEST_MOTION_ASSETS;
    std::error_code error;
    if (!fs::is_directory(directory, error))
        GTEST_SKIP() << "no wallpaper assets beside this source tree";
    int videos = 0;
    for (const fs::directory_entry &entry : fs::directory_iterator(directory)) {
        if (entry.path().extension() == ".mp4") {
            ++videos;
            EXPECT_EQ(runHelper({"--probe", entry.path().string()}), 0) << entry.path();
            EXPECT_TRUE(fs::is_regular_file(fs::path(entry.path()).replace_extension(".jpg")))
                    << "no poster for " << entry.path();
        } else if (entry.path().extension() == ".jpg") {
            EXPECT_NE(runHelper({"--probe", entry.path().string()}), 0) << entry.path();
        }
    }
    EXPECT_GT(videos, 0);
}
