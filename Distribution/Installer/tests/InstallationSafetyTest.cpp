// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The installation service's storage-safety mechanisms against fixtures: a
// fake sysfs stands in for the destination disk, and the mounts are made in
// a user and mount namespace of the test's own, so no real disk is touched.

#include "InstallationCommands.h"
#include "InstallationRequestHandler.h"
#include "StorageDeviceDiscovery.h"
#include "TargetMounts.h"
#include "TargetPackages.h"

#include "base/File.h"

#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <filesystem>
#include <functional>
#include <gtest/gtest.h>
#include <sched.h>
#include <string>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#include <unistd.h>

namespace file = tilanux::base::file;
namespace fs = std::filesystem;

namespace {

constexpr char kDisk[] = "/dev/vdz";
constexpr uint64_t kSequence = 41;

void write(const fs::path& path, const std::string& contents)
{
    fs::create_directories(path.parent_path());
    ASSERT_TRUE(file::writeAtomically(path, contents));
}

size_t count(const std::string& text, const std::string& part)
{
    size_t found = 0;
    for (size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size()))
        ++found;
    return found;
}

// A sysfs with the destination disk at kSequence, a log and a target root.
struct Fixture
{
    file::TemporaryDirectory directory {"/tmp", "installer-safety"};
    std::string sys = directory.path() + "/sys";
    std::string log = directory.path() + "/install.log";
    std::string target = directory.path() + "/target";

    Fixture()
    {
        // Without its directory the paths would be the system's own.
        if (!directory.isValid())
            return;
        write(sys + "/block/vdz/diskseq", std::to_string(kSequence) + '\n');
        fs::create_directories(target);
    }

    std::string logText() const { return file::read(log).value_or(""); }
};

bool writeProc(const char* path, const std::string& text)
{
    const int fd = ::open(path, O_WRONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    const bool written = ::write(fd, text.data(), text.size()) == ssize_t(text.size());
    ::close(fd);
    return written;
}

// `steps` in a child that is root of a user and mount namespace of its own,
// where it may mount; the child's exit status, or 77 when such namespaces are
// unavailable. `steps` exits with the number of the first check that fails.
int inMountNamespace(const std::function<void()>& steps)
{
    const uid_t uid = ::getuid();
    const gid_t gid = ::getgid();
    const pid_t pid = ::fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        if (::unshare(CLONE_NEWUSER | CLONE_NEWNS) != 0
            || !writeProc("/proc/self/uid_map", "0 " + std::to_string(uid) + " 1")
            || !writeProc("/proc/self/setgroups", "deny")
            || !writeProc("/proc/self/gid_map", "0 " + std::to_string(gid) + " 1"))
            ::_exit(77);
        try {
            steps();
        } catch (...) {
            ::_exit(99);
        }
        ::_exit(0);
    }
    int status = 0;
    if (::waitpid(pid, &status, 0) != pid || !WIFEXITED(status))
        return -1;
    return WEXITSTATUS(status);
}

} // namespace

// 9.4: every command but umount runs only while the destination is the disk
// that was reviewed; a replaced or disconnected disk stops the next one.
TEST(InstallationSafety, commandsRunOnlyOnTheReviewedDisk)
{
    Fixture fixture;
    ASSERT_TRUE(fixture.directory.isValid());
    InstallationCommands commands(fixture.target, fixture.log, kDisk, kSequence, fixture.sys);
    commands.openLog();
    EXPECT_TRUE(commands.exec({"true"}));
    EXPECT_EQ(commands.error(), "");

    // Replaced: the kernel gave the device node a new disk.
    write(fixture.sys + "/block/vdz/diskseq", std::to_string(kSequence + 1) + '\n');
    EXPECT_FALSE(commands.exec({"true"}));
    EXPECT_EQ(commands.error(), "The destination disk was disconnected or replaced.");
    // Refused before it ran: the log records every command it starts.
    EXPECT_EQ(count(fixture.logText(), "$ true\n"), 1u);

    // Disconnected.
    fs::remove_all(fixture.sys + "/block/vdz");
    commands.clearError();
    EXPECT_FALSE(commands.exec({"true"}));
    EXPECT_EQ(commands.error(), "The destination disk was disconnected or replaced.");
    EXPECT_EQ(count(fixture.logText(), "$ true\n"), 1u);

    // Unmounting still runs, so that the target's mounts can be released.
    const std::string mountPoint = fixture.directory.path() + "/not-mounted";
    commands.exec({"umount", mountPoint});
    EXPECT_EQ(count(fixture.logText(), "$ umount " + mountPoint + '\n'), 1u);
}

// A disk that was never identified has sequence 0, which is also what a
// disconnected disk reads as: no command may run for it.
TEST(InstallationSafety, aNeverIdentifiedDiskRunsNothing)
{
    Fixture fixture;
    ASSERT_TRUE(fixture.directory.isValid());
    fs::remove_all(fixture.sys + "/block/vdz");
    InstallationCommands commands(fixture.target, fixture.log, kDisk, 0, fixture.sys);
    commands.openLog();
    EXPECT_FALSE(commands.exec({"true"}));
    EXPECT_EQ(commands.error(), "The destination disk was disconnected or replaced.");
    EXPECT_FALSE(commands.chroot({"true"}));
    EXPECT_EQ(count(fixture.logText(), "$ "), 0u);
}

// 9.8: a command that exits unsuccessfully stops with its exit status and the
// last lines it wrote; one that cannot be started fails as well.
TEST(InstallationSafety, aFailedCommandReportsItsStatusAndOutput)
{
    Fixture fixture;
    ASSERT_TRUE(fixture.directory.isValid());
    InstallationCommands commands(fixture.target, fixture.log, kDisk, kSequence, fixture.sys);
    commands.openLog();
    EXPECT_FALSE(commands.exec({"sh", "-c", "echo line1; echo line2; echo line3 >&2; echo line4; echo line5; "
                                            "echo line6 >&2; exit 3"}));
    const std::string error = commands.error();
    EXPECT_TRUE(error.starts_with("sh failed with exit code 3:\n")) << error;
    for (const char* kept : {"line3", "line4", "line5", "line6"})
        EXPECT_NE(error.find(kept), std::string::npos) << kept;
    for (const char* dropped : {"line1", "line2"})
        EXPECT_EQ(error.find(dropped), std::string::npos) << dropped;
    // Every line is in the log, whatever the error keeps.
    EXPECT_NE(fixture.logText().find("line1\n"), std::string::npos);

    commands.clearError();
    EXPECT_FALSE(commands.exec({"tilanux-installer-test-no-such-program"}));
    EXPECT_TRUE(commands.error().starts_with("tilanux-installer-test-no-such-program failed with exit code 127"))
            << commands.error();
}

// 9.9: a target file system that stays busy is not reported as unmounted, so
// the installation cannot report success; an idle one is released.
TEST(InstallationSafety, aBusyTargetMountIsNotReportedAsReleased)
{
    Fixture fixture;
    ASSERT_TRUE(fixture.directory.isValid());
    const std::string busy = fixture.target + "/busy";
    const std::string idle = fixture.target + "/idle";
    fs::create_directories(busy);
    fs::create_directories(idle);
    const int status = inMountNamespace([&] {
        InstallationCommands commands(fixture.target, fixture.log, kDisk, kSequence, fixture.sys);
        commands.openLog();
        {
            TargetMounts mounts(commands);
            if (!mounts.mount({"-t", "tmpfs", "tmpfs"}, busy))
                ::_exit(10);
            // Held open by this process, never by the umount it starts.
            if (!file::writeAtomically(busy + "/open", "") || ::open((busy + "/open").c_str(), O_RDONLY) < 0)
                ::_exit(1);
            if (mounts.unmountAll())
                ::_exit(2);
            if (!commands.error().starts_with("Cannot unmount " + busy + ": umount failed"))
                ::_exit(3);
        }
        commands.clearError();
        {
            TargetMounts mounts(commands);
            if (!mounts.mount({"-t", "tmpfs", "tmpfs"}, idle) || !file::writeAtomically(idle + "/closed", ""))
                ::_exit(4);
            if (!mounts.unmountAll() || !commands.error().empty())
                ::_exit(5);
            // Unmounted: the file went with the file system.
            if (fs::exists(idle + "/closed"))
                ::_exit(6);
        }
    });
    if (status == 77)
        GTEST_SKIP() << "Mounting in an unprivileged user namespace is unavailable";
    EXPECT_EQ(status, 0);
}

// 9.10: a medium without its boot loader pool fails before any command runs;
// with it, the pool on the medium is APT's only source, by file path.
TEST(InstallationSafety, bootLoaderPackagesComeOnlyFromTheMedium)
{
    Fixture fixture;
    ASSERT_TRUE(fixture.directory.isValid());
    {
        InstallationCommands commands(fixture.target, fixture.log, kDisk, kSequence, fixture.sys);
        commands.openLog();
        TargetMounts mounts(commands);
        EXPECT_FALSE(installFromOfflinePool(commands, mounts, fixture.directory.path() + "/no-pool", {"grub-pc"}));
        EXPECT_NE(commands.error().find("no boot loader packages"), std::string::npos) << commands.error();
        EXPECT_EQ(count(fixture.logText(), "$ "), 0u);
    }

    const std::string pool = fixture.directory.path() + "/pool";
    fs::create_directories(pool + "/dists/trixie");
    write(fixture.target + "/etc/os-release", "ID=debian\nVERSION_CODENAME=trixie\n");
    const int status = inMountNamespace([&] {
        InstallationCommands commands(fixture.target, fixture.log, kDisk, kSequence, fixture.sys);
        commands.openLog();
        TargetMounts mounts(commands);
        // The target has no apt-get, so the update fails inside it.
        if (installFromOfflinePool(commands, mounts, pool, {"grub-pc"}))
            ::_exit(1);
        if (!commands.error().starts_with("chroot failed with exit code 127"))
            ::_exit(2);
        if (!mounts.unmountAll())
            ::_exit(3);
    });
    if (status == 77)
        GTEST_SKIP() << "Mounting in an unprivileged user namespace is unavailable";
    ASSERT_EQ(status, 0);
    EXPECT_EQ(file::read(fixture.target + "/run/tilanux-installer/offline-pool.list"),
              "deb [trusted=yes] file:/run/tilanux-installer/offline-pool trixie main\n");
    const std::string log = fixture.logText();
    EXPECT_NE(log.find("$ mount --bind " + pool + ' ' + fixture.target + "/run/tilanux-installer/offline-pool\n"),
              std::string::npos)
            << log;
    EXPECT_NE(log.find("$ chroot " + fixture.target
                       + " apt-get -o Dir::Etc::SourceList=/run/tilanux-installer/offline-pool.list"
                         " -o Dir::Etc::SourceParts=- -o Dir::State::Lists=/run/tilanux-installer/apt-lists"
                         " -o Dir::Cache::pkgcache= -o Dir::Cache::srcpkgcache= update\n"),
              std::string::npos)
            << log;
    // Nothing is fetched from anywhere but that source.
    for (const char* network : {"http:", "https:", "ftp:"})
        EXPECT_EQ(log.find(network), std::string::npos) << network;
}

// 9.5: an active udisks2 job on the destination, on a device that cannot be
// placed, or on a mapped device blocks the installation; one elsewhere not.
TEST(InstallationSafety, storageJobsOnTheDestinationBlockIt)
{
    namespace dbus = tilanux::base::dbus;
    const auto device = [](const std::string& node) {
        std::vector<uint8_t> bytes(node.begin(), node.end());
        bytes.push_back(0);
        return dbus::Variant(bytes);
    };
    const auto jobOn = [&](const std::string& node) {
        InstallationRequestHandler::StorageObjects objects;
        const dbus::ObjectPath block {"/block_devices/target"};
        objects[block]["org.freedesktop.UDisks2.Block"]["Device"] = device(node);
        objects[{"/jobs/1"}]["org.freedesktop.UDisks2.Job"]["Objects"]
                = dbus::Variant(std::vector<dbus::ObjectPath> {block});
        return objects;
    };
    EXPECT_FALSE(InstallationRequestHandler::jobsAllowInstallation(jobOn("/dev/nvme0n1"), "/dev/nvme0n1"));
    EXPECT_FALSE(InstallationRequestHandler::jobsAllowInstallation(jobOn("/dev/nvme0n1p3"), "/dev/nvme0n1"));
    // A mapped device may lie on any disk.
    EXPECT_FALSE(InstallationRequestHandler::jobsAllowInstallation(jobOn("/dev/dm-0"), "/dev/nvme0n1"));
    EXPECT_FALSE(InstallationRequestHandler::jobsAllowInstallation(jobOn("relative"), "/dev/nvme0n1"));
    EXPECT_TRUE(InstallationRequestHandler::jobsAllowInstallation(jobOn("/dev/nvme0n10p1"), "/dev/nvme0n1"));
    EXPECT_TRUE(InstallationRequestHandler::jobsAllowInstallation(jobOn("/dev/sda1"), "/dev/nvme0n1"));

    // A job on an object udisks2 does not list, or on one without a block.
    InstallationRequestHandler::StorageObjects unknown = jobOn("/dev/sda1");
    unknown[{"/jobs/2"}]["org.freedesktop.UDisks2.Job"]["Objects"]
            = dbus::Variant(std::vector<dbus::ObjectPath> {dbus::ObjectPath {"/block_devices/gone"}});
    EXPECT_FALSE(InstallationRequestHandler::jobsAllowInstallation(unknown, "/dev/nvme0n1"));
    InstallationRequestHandler::StorageObjects noBlock = jobOn("/dev/sda1");
    noBlock[{"/drives/disk"}]["org.freedesktop.UDisks2.Drive"]["Id"] = dbus::Variant(std::string("disk"));
    noBlock[{"/jobs/2"}]["org.freedesktop.UDisks2.Job"]["Objects"]
            = dbus::Variant(std::vector<dbus::ObjectPath> {dbus::ObjectPath {"/drives/disk"}});
    EXPECT_FALSE(InstallationRequestHandler::jobsAllowInstallation(noBlock, "/dev/nvme0n1"));
}

// 9.2: the disk holding the installation medium is not offered, whether the
// medium is on one of its partitions or on the whole disk.
TEST(InstallationSafety, theMediumDiskIsNotOffered)
{
    const fs::path executable = fs::read_symlink("/proc/self/exe");
    struct stat info {};
    ASSERT_EQ(::stat(executable.c_str(), &info), 0);
    if (major(info.st_dev) == 0)
        GTEST_SKIP() << "The test executable is on no block device to stand in for the medium";

    for (const bool onPartition : {true, false}) {
        file::TemporaryDirectory sys("/tmp", "installer-medium");
        ASSERT_TRUE(sys.isValid());
        const fs::path root(sys.path());
        for (const char* name : {"sdm", "sdn"}) {
            write(root / "devices/pci/block" / name / "size", "62914560\n");
            fs::create_directories(root / "block");
            fs::create_directory_symlink(root / "devices/pci/block" / name, root / "block" / name);
        }
        fs::path medium = root / "devices/pci/block/sdm";
        if (onPartition) {
            medium /= "sdm1";
            write(medium / "partition", "1\n");
        }
        fs::create_directories(root / "dev/block");
        fs::create_directory_symlink(medium, root / "dev/block"
                                                     / (std::to_string(major(info.st_dev)) + ':'
                                                        + std::to_string(minor(info.st_dev))));

        // The medium stands at the executable's place.
        const std::string excluded = diskOfMount(executable, sys.path());
        EXPECT_EQ(excluded, "sdm") << onPartition;
        const std::vector<Disk> disks = listDisks(sys.path(), excluded);
        ASSERT_EQ(disks.size(), 1u) << onPartition;
        EXPECT_EQ(disks.front().path, "/dev/sdn");
    }
}
