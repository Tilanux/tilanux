// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Storage.h"

#include <iostream>
#include <fcntl.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace tilanux::deployment {
namespace {
// Check before initramfs-tools parses even the first argument.
void start()
{
    fs::create_directory("/proc");
    require(!mount("proc", "/proc", "proc", MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr), "proc");
    require(read("/proc/cmdline") == read("/policy"), "UKI command line mismatch");
    require(!umount("/proc"), "proc teardown");
    execl("/init.debian", "/init.debian", nullptr);
    throw std::runtime_error("initramfs-tools unavailable");
}

// POSIX account tools atomically replace files under /etc. A file bind
// would break those renames. Switch writers only while both roots are
// quiescent, with the old instance authoritative until the final sync.
void transferMachineState(const Path &target)
{
    const Path marker = "/sysroot/var/lib/tilanux/writer";
    const Path destination = "/sysroot/etc";
    require(fs::canonical(marker.parent_path()) == marker.parent_path()
            && line(marker.parent_path() / "schema") == "1", "unsupported machine state");
    if (fs::exists(marker)) {
        const Path previous = line(marker);
        if (previous == target.filename())
            return;
        require(previous == previous.filename() && checksum(previous.stem().string())
                && previous.extension().string().size() > 1
                && previous.extension().string().find_first_not_of("0123456789", 1) == std::string::npos, "invalid machine state owner");
        const Path source = "/sysroot/sysroot/ostree/deploy/tilanux/deploy" / previous / "etc";
        require(fs::canonical(source) == source, "machine state unavailable");
        for (const auto &name : {"passwd", "shadow", "group", "gshadow", "machine-id", "subuid", "subgid",
                                 "hostname", "hosts", "localtime", "timezone", "locale.conf", "default/keyboard",
                                 "NetworkManager/system-connections", "adjtime"}) {
            const auto from = source / name;
            const auto to = destination / name;
            const auto type = fs::symlink_status(from).type();
            if (type == fs::file_type::not_found) {
                require(std::string_view(name) != "shadow" && std::string_view(name) != "passwd"
                        && std::string_view(name) != "machine-id" && std::string_view(name) != "group"
                        && std::string_view(name) != "gshadow", "required account state absent");
            } else {
                require(type == fs::file_type::regular
                        || (type == fs::file_type::symlink && std::string_view(name) == "localtime")
                        || (type == fs::file_type::directory && std::string_view(name) == "NetworkManager/system-connections"),
                        "unexpected machine state file type " + from.string());
            }
            require(fs::canonical(from.parent_path()) == from.parent_path()
                    && fs::canonical(to.parent_path()) == to.parent_path(), "unsafe state path");
            // The destination is inactive. A cut here repeats from the old writer.
            fs::remove_all(to);
            if (type != fs::file_type::not_found)
                run({"/usr/bin/cp", "-a", from, to});
        }
        flush(destination);
    }
    fs::remove(marker.string() + ".pending");
    publish(marker, target.filename());
}

void selectRoot()
{
    run({"/usr/bin/udevadm", "settle", "--timeout=45"});
    if (!fs::exists("/sys/firmware/efi/efivars/LoaderInfo-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f"))
        require(!mount("efivarfs", "/sys/firmware/efi/efivars", "efivarfs", MS_NOSUID | MS_NODEV | MS_NOEXEC,
                       nullptr), "UEFI variables unavailable");
    require(line("/sys/firmware/efi/fw_platform_size") == "64"
            && variable("LoaderInfo").starts_with("systemd-boot "), "requires AMD64 UEFI systemd-boot");
    const auto secure = read("/sys/firmware/efi/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c", 5);
    require(secure.size() == 5 && (secure.back() == 0 || secure.back() == 1), "unknown firmware trust");
    const auto entry = line("/entry");
    const auto commit = line("/commit");
    require(checksum(commit) && variable("LoaderEntrySelected") == entry + ".conf", "UKI entry mismatch");
    const auto disk = discover(variable("LoaderDevicePartUUID"));
    const bool recovery = entry.starts_with("tilanux-recovery-");
    const auto &device = recovery ? disk.recovery : disk.pool;
    require(!device.empty() && fs::is_block_file(device), "missing deployment volume");
    fs::create_directory("/sysroot");
    require(!mount(device.c_str(), "/sysroot", "ext4", MS_NOATIME, nullptr), "ext4 deployment mount");
    const Path base = "/sysroot/ostree";
    const auto target = fs::canonical(base / ("tilanux-" + commit));
    const auto serial = target.extension().string();
    require(target.parent_path() == base / "deploy/tilanux/deploy" && target.stem() == commit
            && serial.size() > 1 && serial.find_first_not_of("0123456789", 1) == std::string::npos,
            "deployment locator mismatch");
    const auto object = base / "repo/objects" / commit.substr(0, 2) / (commit.substr(2) + ".commit");
    require(fs::canonical(object) == object && digest(object) == commit, "commit object mismatch");

    run({"/usr/lib/ostree/ostree-prepare-root", "/sysroot"});
    struct statvfs info {};
    require(!statvfs("/sysroot", &info) && (info.f_flag & ST_RDONLY)
            && read("/sysroot/usr/lib/tilanux/release.json") == read("/identity"), "wrong verified root");
    if (recovery) {
        // Never source recovery policy, account data or credentials from a
        // mutable deployment checkout. Each session starts from verified defaults.
        require(!umount("/sysroot/etc"), "Detach OSTree deployment configuration");
        for (const auto *targetPath : {"/sysroot/etc", "/sysroot/var"}) {
            require(!mount("tmpfs", targetPath, "tmpfs", MS_NODEV | MS_NOSUID, "mode=0755,size=256M"),
                    "temporary recovery state");
        }
        run({"/usr/bin/cp", "-a", "/sysroot/usr/etc/.", "/sysroot/etc"});
        run({"/usr/bin/cp", "-a", "/sysroot/usr/lib/tilanux/recovery-var/.", "/sysroot/var"});
    } else {
        const auto state = "/sysroot/sysroot/ostree/deploy/tilanux/var";
        require(fs::canonical(state) == state && !mount(state, "/sysroot/var", nullptr, MS_BIND, nullptr),
                "stateroot mount");
    }
    require(!mount(nullptr, "/sysroot/var", nullptr, MS_SLAVE, nullptr)
            && !mount(nullptr, "/sysroot/var", nullptr, MS_SHARED, nullptr), "var mount propagation");
    if (!recovery)
        transferMachineState(target);
    require(!mount("/sysroot", "/root", nullptr, MS_MOVE, nullptr), "root handoff");
    fs::create_directory("/run/tilanux");
    if (recovery)
        publish("/run/tilanux/recovery-session", commit, false);
    publish("/run/tilanux/commit", commit);
    publish("/run/tilanux/pool", line(Path("/sys/class/block") / Path(device).filename() / "dev"));
    publish("/run/tilanux/instance", target.filename().string());
    if (!recovery && fs::exists("/sys/firmware/efi/efivars/LoaderBootCountPath-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f"))
        publish("/run/tilanux/counted", entry);
    publish("/run/tilanux/secure", std::to_string(secure.back()));
    std::cerr << "Tilanux verified " << entry << " " << commit << " secure=" << int(secure.back()) << '\n';
}
} // namespace
} // namespace tilanux::deployment

int main()
{
    using namespace tilanux::deployment;
    try {
        if (getpid() == 1)
            start();
        selectRoot();
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "Tilanux boot refused: " << error.what() << std::endl;
        if (getpid() == 1) {
            mkdir("/dev", 0755);
            mount("devtmpfs", "/dev", "devtmpfs", MS_NOSUID, nullptr);
        }
        const int serial = open("/dev/ttyS0", O_WRONLY | O_NONBLOCK | O_NOCTTY);
        if (serial >= 0) {
            dprintf(serial, "Tilanux boot refused: %s\n", error.what());
            close(serial);
        }
        sync();
        reboot(RB_AUTOBOOT);
        return 1;
    }
}
