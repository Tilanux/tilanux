// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Transaction.h"
#include "Deploy.h"
#include "Preservation.h"

#include <algorithm>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace tilanux::installation {
namespace {
void checkDisk(Target &target, const Inspection &inspection, int changed = -1)
{
    const auto current = inventory();
    const auto &disk = target.disk;
    require(current.size() == inspection.disks.size(), "Device count changed");
    for (const auto &other : inspection.disks)
        if (other.node != disk.node)
            require(std::find(current.begin(), current.end(), other) != current.end(), "Device topology changed");
    const auto it = std::find_if(current.begin(), current.end(), [&](const Disk &d) { return d.node == disk.node; });
    require(it != current.end(), "Missing selected disk");
    auto expected = disk;
    if (changed == 4) {
        if (expected.guid.empty())
            expected.guid = it->guid;
        expected.parts.insert(expected.parts.end(), target.parts.begin(), target.parts.end());
        std::sort(expected.parts.begin(), expected.parts.end(), [](auto &a, auto &b) { return a.number < b.number; });
    } else if (changed >= 0) {
        auto &part = target.parts.at(static_cast<size_t>(changed));
        const auto found = std::find_if(it->parts.begin(), it->parts.end(), [&](auto &p) { return p.guid == part.guid; });
        require(found != it->parts.end() && found->format == (changed ? "ext4" : "vfat"), "Missing formatted role");
        part.format = found->format;
        part.uuid = found->uuid;
        part.version = found->version;
        for (auto &p : expected.parts)
            if (p.guid == part.guid)
                p = part;
    }
    require(*it == expected, "Partition table or filesystem changed unexpectedly");
    target.disk = expected;
}

void verifyRoot(const Release &release, const Path &inputs)
{
    const auto expected = parse(release.manifest).at("identity");
    require(parse(readFile(systemRoot / "usr/lib/tilanux/release.json")) == expected
            && fs::is_directory(systemRoot / "usr/lib/modules" / release.abi)
            && readFile(systemRoot / "etc/machine-id").empty() && fs::is_empty(systemRoot / "home"),
            "Unclean or incompatible System");
    release["stock.kernel"].check(systemRoot / "boot" / ("vmlinuz-" + release.abi));
    release["installed.initramfs"].check(systemRoot / "boot" / ("initrd.img-" + release.abi));
    auto sorted = [](const std::string &text) {
        std::vector<std::string> rows;
        std::istringstream in(text);
        for (std::string row; std::getline(in, row);)
            rows.push_back(row);
        std::sort(rows.begin(), rows.end());
        return rows;
    };
    const auto installed = run({"/usr/bin/dpkg-query", "--admindir=" + (systemRoot / "var/lib/dpkg").string(),
                                "-W", "-f=${binary:Package}\t${Version}\t${Architecture}\t${source:Package}\t"
                                "${source:Version}\t${db:Status-Status}\n"}, 4 * MiB);
    require(sorted(installed) == sorted(readFile(inputs / "installed.packages", 4 * MiB)), "Package inventory mismatch");
    // Debian account order is not an identity. Read the named local
    // entry and check the lock through shadow-utils as well.
    std::istringstream shadow(readFile(systemRoot / "etc/shadow"));
    unsigned roots = 0;
    for (std::string row; std::getline(shadow, row);) {
        if (row.starts_with("root:")) {
            ++roots;
            require(row.starts_with("root:!") || row.starts_with("root:*"), "Root account must remain locked");
        }
    }
    require(roots == 1 && run({"/usr/sbin/chroot", systemRoot, "/usr/bin/passwd", "-S", "root"}).starts_with("root L "),
            "Missing or ambiguous locked root account");
}

void normalBoot(const Release &release, const Path &inputs, const ResolvedLayout &layout, bool fresh)
{
    const auto volume = systemRoot / "boot/efi";
    MountedRole boot(layout, Role::Esp, volume);
    boot.verify(256 * MiB);
    const auto efi = volume / "EFI/Tilanux";
    const auto version = efi / release.id;
    const auto kernel = systemRoot / "boot" / ("vmlinuz-" + release.abi);
    const auto initramfs = systemRoot / "boot" / ("initrd.img-" + release.abi);
    ensureBootFile(boot, release["stock.kernel"], kernel, version / "linux");
    ensureBootFile(boot, release["installed.initramfs"], initramfs, version / "initrd");
    ensureBootFile(boot, release["stock.loader"], inputs / "stock.loader", efi / "loader.efi");
    const auto prefix = "/EFI/Tilanux/" + release.id + "/";
    const auto entry = "title Tilanux\nlinux " + prefix + "linux\ninitrd " + prefix
        + "initrd\noptions root=UUID=" + layout[Role::System].uuid + " ro quiet splash\n";
    boot.verify(256 * MiB);
    publishEntry(boot, volume / "loader/entries/tilanux.conf", entry);
    publishEntry(boot, volume / "loader/loader.conf", "default tilanux.conf\ntimeout 0\neditor no\nauto-entries no\n");
    const auto &part = layout[Role::Esp];
    auto installed = [&] {
        const auto entries = run({"/usr/bin/efibootmgr", "-v"});
        std::istringstream lines(entries);
        for (std::string row; std::getline(lines, row);)
            if (row.starts_with("Boot") && row.find(part.guid) != row.npos
                && row.find("\\EFI\\Tilanux\\loader.efi") != row.npos)
                return true;
        return false;
    };
    if (!installed()) {
        require(fresh, "Existing Tilanux firmware entry missing");
        run({"/usr/bin/efibootmgr", "--create", "--disk", layout.disk().node, "--part", std::to_string(part.number),
             "--label", "Tilanux", "--loader", "\\EFI\\Tilanux\\loader.efi"});
        require(installed(), "Firmware did not retain the Tilanux boot entry");
    }
}

void configure(const Parts &parts, const Json &next, Policy policy, const Preservation &preserved)
{
    const auto etc = systemRoot / "etc";
    const auto mounts = "UUID=" + parts[1].uuid + " / ext4 defaults 0 1\nUUID=" + parts[2].uuid
        + " /home ext4 defaults 0 2\nUUID=" + parts[0].uuid + " /boot/efi vfat umask=0077 0 2\nUUID="
        + parts[3].uuid + " /var/lib/tilanux-recovery ext4 noauto,nodev,nosuid,noexec 0 2\n";
    publish(etc / "fstab", mounts, 0644);
    publish(etc / "hostname", "tilanux\n", 0644);
    auto machine = uuid();
    std::erase(machine, '-');
    publish(etc / "machine-id", machine + "\n", 0444);
    const auto state = systemRoot / "var/lib/tilanux";
    privateDirectory(state);
    std::string setup = "required";
    if (policy == Policy::PreserveUserData) {
        preserved.restore();
        setup = preserved.complete ? "complete" : "reconcile";
        publish(state / "previous-packages.json", Json(preserved.additions).dump() + "\n");
    }
    const Json record{{"schema", 1}, {"state", setup}, {"installation", next.at("installation")}};
    publish(state / "setup.json", record.dump() + "\n");
    require(readFile(etc / "fstab") == mounts && readFile(etc / "machine-id") == machine + "\n"
            && parse(readFile(state / "setup.json")) == record, "Invalid installed configuration");
}
} // namespace

void Plan::cancel()
{
    if (inspection.source.external)
        return;
    inspection.verify();
    auto &selected = target();
    checkRoles(selected, inspection.source, release.measurements);
    Mounts mounts;
    mounts.attach(selected.disk, selected.parts[2], home, false);
    discard(staging);
    mounts.close();
}

void Plan::acquireFiles(std::stop_token token, const Progress &progress)
{
    inspection.verify();
    auto &selected = target();
    const bool external = inspection.source.external;
    const auto &dir = external ? offline : staging;
    Mounts mounts;
    if (!selected.fresh())
        checkRoles(selected, inspection.source, release.measurements);
    if (!external || policy == Policy::PreserveUserData)
        mounts.attach(selected.disk, selected.parts[2], home, external);
    try {
        if (!external && selected.dataFormatted())
            privateDirectory(home / ".tilanux");
        acquire(release, dir, token, progress);
        const auto preserved = capture(*this, dir);
        accountState = preserved.summary();
        summary["accounts"] = preserved.users.size();
        summary["restored"] = preserved.complete;
        summary["additions"] = preserved.additions.size();
        auto &offers = summary["offers"] = Json::array();
        if (!external) {
            for (const auto &package : preserved.additions) {
                // Old kernels, loaders and the image package are never replayed.
                // APT also interprets a trailing plus or minus as an operation.
                if (package.starts_with("linux-") || package.starts_with("grub") || package.starts_with("shim")
                    || package.starts_with("systemd-boot") || package.starts_with("tilanux-recovery")
                    || package.ends_with('+') || package.ends_with('-'))
                    continue;
                if (offers.size() >= 64)
                    break;
                offers.push_back(package);
            }
        }
        inspection.verify();
    } catch (...) {
        if (!external)
            discard(staging);
        throw;
    }
    mounts.close();
}

void Plan::selectPackages(const std::string &selection)
{
    require(policy == Policy::PreserveUserData && !inspection.source.external && selection.size() <= 8192,
            "Only online preservation can request packages");
    const auto &available = summary.at("offers");
    std::istringstream input(selection);
    std::vector<std::string> approved;
    for (std::string item; std::getline(input, item);) {
        require(std::find(available.begin(), available.end(), item) != available.end()
                && std::find(approved.begin(), approved.end(), item) == approved.end() && approved.size() < 64,
                "Unsupported or stale package selection");
        approved.push_back(std::move(item));
    }
    require(!approved.empty(), "No previous packages selected");
    requested = std::move(approved);
}

void Plan::commit(std::stop_token token, const Progress &progress)
{
    inspection.verify();
    auto &selected = target();
    auto &disk = selected.disk;
    auto &parts = selected.parts;
    const bool external = inspection.source.external;
    const bool fresh = policy == Policy::Fresh;
    const bool clean = policy == Policy::CleanInstallation;
    const auto &dir = external ? offline : staging;
    const auto &f = release.measurements;
    // udev takes a shared flock on the whole disk while probing new
    // partitions. Keep the lease separate across udevadm settle.
    const Handle lock(work / ("disk-" + disk.device), O_CREAT | O_RDWR, 0600);
    require(!flock(lock.fd, LOCK_EX | LOCK_NB), "Another storage operation is active");
    const Handle device(disk.node, O_RDONLY);
    sameDisk(disk, device);
    if (!selected.fresh())
        checkRoles(selected, inspection.source, f);
    Mounts data;
    if (!fresh)
        data.attach(disk, parts[2], home, external && clean);
    progress("Revalidating signed payload and target");
    verifySource(release, dir, token);
    const auto preserved = capture(*this, dir);
    require(accountState == preserved.summary(), "Account or software state changed. Review again.");
    inspection.verify();
    require(!token.stop_requested(), "Cancelled before storage changes");

    const auto &prior = selected.interrupted;
    auto nextParts = parts;
    for (size_t i = 0; i < 4; ++i) {
        if (fresh || i == 1 || (clean && i == 2)) {
            auto value = uuid();
            if (!i) {
                value = value.substr(0, 4) + "-" + value.substr(4, 4);
                std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return char(toupper(c)); });
            }
            nextParts[i].uuid = prior.is_null() ? value : prior.at("after").at("roles")[i].at("filesystem").get<std::string>();
        }
    }
    if (selected.fresh()) {
        progress("Writing confirmed GPT and creating Recovery");
        createRoles(disk, selected.gap, f, overhead, parts);
        run({"/usr/bin/udevadm", "settle", "--timeout=45"});
        checkDisk(selected, inspection, 4);
        format(disk, parts[3], nextParts[3].uuid);
        checkDisk(selected, inspection, 3);
    }
    const auto volume = external ? rescue : medium;
    Mounts recovery;
    if (external)
        recovery.attach(disk, parts[3], volume, false);
    else
        recovery.manageSource();
    checkVolume(disk, parts[3], volume, release["recovery.deb"].size + GiB);
    privateDirectory(volume / "metadata");
    const auto installation = !prior.is_null() ? prior.at("after").at("installation").get<std::string>()
        : fresh || clean ? uuid() : selected.association.at("installation").get<std::string>();
    const auto next = association(disk, nextParts, installation);
    const auto before = selected.fresh() ? association(disk, parts, installation) : selected.association;
    const auto record = volume / "metadata/transaction.json";
    Json journal{{"operation", id}, {"policy", name(policy)}, {"before", before}, {"after", next}, {"release", release.id},
                 {"system", release["system.tar.zst"].hash}, {"package", release["recovery.deb"].hash}};
    const auto stage = [&](const std::string &value) {
        checkDisk(selected, inspection);
        checkVolume(disk, parts[3], volume);
        journal["stage"] = value;
        publish(record, journal.dump() + "\n");
        // fsync can leave ext4 metadata only in the journal. Cold discovery
        // deliberately uses noload on untrusted volumes. Checkpoint our
        // owned mount before crossing each independent write boundary.
        recovery.close();
        if (external)
            recovery.attach(disk, parts[3], volume, false);
        else if (value != "complete")
            recovery.manageSource();
        checkVolume(disk, parts[3], volume);
        require(parse(readFile(record, 16384)) == journal, "Journal checkpoint failed");
        progress(value);
    };
    const auto make = [&](int index) {
        const auto i = static_cast<size_t>(index);
        checkDisk(selected, inspection);
        require(parse(readFile(record)) == journal, "Transaction consent changed");
        format(disk, parts[i], nextParts[i].uuid);
        checkDisk(selected, inspection, index);
    };

    stage("Storage authorized");
    if (fresh) {
        if (parts[0].uuid.empty())
            make(0);
        if (parts[2].uuid.empty())
            make(2);
        data.attach(disk, parts[2], home, false);
    }
    Mounts boot;
    boot.attach(disk, parts[0], esp, false);
    checkVolume(disk, parts[0], esp, f.normalPairs / 2 + f.recoveryPairs / 2 + 256 * MiB);
    stage("Replacing System");
    make(1);
    Mounts system;
    system.attach(disk, parts[1], systemRoot, false, true);
    checkVolume(disk, parts[1], systemRoot, f.expandedSystem + f.systemWorkspace + 2 * GiB);
    stage("Extracting System");
    systemArchive(release, dir, systemRoot, {});
    verifyRoot(release, dir);
    stage("System verified");

    const auto transfer = systemRoot / ".tilanux-installation";
    const auto remaining = clean && !external ? transfer : dir;
    if (clean) {
        if (!external) {
            checkVolume(disk, parts[1], systemRoot, f.systemWorkspace);
            privateDirectory(transfer);
            stage("Transferring Recovery package before Data erasure");
            for (auto file : {"recovery.deb", "stock.loader"})
                release[file].copy(dir / file, transfer / file);
            flush(transfer);
            flush(systemRoot);
            checkVolume(disk, parts[1], systemRoot);
        } else {
            require(runningSource() == inspection.source, "External Recovery changed");
        }
        for (auto file : {"recovery.deb", "stock.loader"})
            release[file].check(remaining / file);
        checkVolume(disk, parts[2], home);
        if (!external)
            discard(staging);
        data.close();
        require(journal.at("policy") == "CleanInstallation", "Clean confirmation missing");
        if (!selected.dataFormatted()) {
            require(parts[2].uuid != nextParts[2].uuid, "Missing new Data identity");
            stage("Data erasure authorized");
            make(2);
            stage("Data formatted");
        } else {
            require(parts[2].uuid == nextParts[2].uuid, "Reformatted Data changed");
            stage("Reusing reformatted Data");
        }
        data.attach(disk, parts[2], home, false);
    }

    require(association(disk, parts, installation) == next, "Unexpected post-format identity");
    const Association actual{disk.guid, {{{parts[0].guid, parts[0].uuid}, {parts[1].guid, parts[1].uuid},
                                        {parts[2].guid, parts[2].uuid}, {parts[3].guid, parts[3].uuid}}}};
    const auto layout = resolve(inventory(), actual, f);
    stage("Configuring System");
    if (fresh || clean)
        for (const auto &item : fs::directory_iterator(home))
            require(item.path().filename() == "lost+found" || item.path().filename() == ".tilanux", "Unexpected home data");
    privateDirectory(home / ".tilanux");
    configure(parts, next, policy, preserved);
    if (policy == Policy::PreserveUserData) {
        preserved.reconcile(requested, progress);
        summary["remaining"] = Json::parse(readFile(systemRoot / "var/lib/tilanux/previous-packages.json", 2 * MiB));
    }
    const auto management = systemRoot / "var/lib/tilanux-recovery";
    fs::create_directory(management);
    fs::create_directory(systemRoot / "boot/efi");
    Mounts targetMounts;
    targetMounts.bind(home, systemRoot / "home");
    targetMounts.bind(esp, systemRoot / "boot/efi");
    MountedRole(layout, Role::Data, systemRoot / "home").verify(0);
    stage("Deploying Recovery");
    targetMounts.bind(volume, management);
    deploy(release, layout, systemRoot, remaining / "recovery.deb", progress);
    require(run({"/usr/bin/dpkg", "--root=" + systemRoot.string(), "--audit"}).empty(), "Package audit failed");
    run({"/usr/sbin/chroot", systemRoot, "/usr/bin/apt-get", "check"});
    targetMounts.release(management);
    stage("Publishing boot files");
    normalBoot(release, remaining, layout, fresh);
    targetMounts.close();
    if (!external && clean) {
        fs::remove(transfer / "recovery.deb");
        fs::remove(transfer / "stock.loader");
        fs::remove(transfer);
    } else if (!external)
        discard(staging);
    stage("Verifying associations");
    for (const auto &path : {home / ".tilanux", esp / "EFI/Tilanux", volume / "metadata"}) {
        publish(path / associationFile, next.dump() + "\n");
        require(parse(readFile(path / associationFile)) == next, "Failed to publish installation association");
    }
    for (const auto &path : {systemRoot, home, esp, volume}) {
        const Handle fd(path, O_DIRECTORY | O_RDONLY);
        require(!syncfs(fd.fd), "Storage sync failed");
    }
    system.close();
    data.close();
    boot.close();
    stage("complete");
    recovery.close();
}
} // namespace tilanux::installation
