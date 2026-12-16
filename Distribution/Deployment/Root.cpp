// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Storage.h"

#include <iostream>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace tilanux::deployment {
namespace {
// Check before initramfs-tools parses even the first argument.
void start()
{
    require(!mount("proc", "/proc", "proc", MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr), "proc");
    require(read("/proc/cmdline") == read("/policy"), "UKI command line mismatch");
    require(!umount("/proc"), "proc teardown");
    execl("/init.debian", "/init.debian", nullptr);
    throw std::runtime_error("initramfs-tools unavailable");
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
    const auto state = "/sysroot/sysroot/ostree/deploy/tilanux/var";
    require(fs::canonical(state) == state && !mount(state, "/sysroot/var", nullptr, MS_BIND, nullptr),
            "stateroot mount");
    require(!mount(nullptr, "/sysroot/var", nullptr, MS_SLAVE, nullptr)
            && !mount(nullptr, "/sysroot/var", nullptr, MS_SHARED, nullptr), "var mount propagation");
    require(!mount("/sysroot", "/root", nullptr, MS_MOVE, nullptr), "root handoff");
    fs::create_directory("/run/tilanux");
    publish("/run/tilanux/commit", commit);
    publish("/run/tilanux/pool", line(Path("/sys/class/block") / Path(device).filename() / "dev"));
    publish("/run/tilanux/instance", target.filename().string());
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
        sync();
        reboot(RB_AUTOBOOT);
        return 1;
    }
}
