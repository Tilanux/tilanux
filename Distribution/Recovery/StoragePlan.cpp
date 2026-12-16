// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Install.h"
#include "Deployment.h"
#include <cstring>
#include <cctype>
#include <cstdio>

#include <algorithm>
#include <blkid/blkid.h>
#include <charconv>
#include <fcntl.h>
#include <libfdisk/libfdisk.h>
#include <linux/fs.h>
#include <memory>
#include <set>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

namespace tilanux::recovery {
namespace {
constexpr uint64_t MiB = 1ULL << 20;
constexpr auto espType = "c12a7328-f81f-11d2-ba4b-00a0c93ec93b";
constexpr auto poolType = "9274d304-d613-471b-a95d-2f3f2573cc85";
constexpr auto rescueType = "e7d586d4-e82c-4e29-a8d7-a5262d3f19b0";
const Path esp = work / "esp";
const Path rescue = work / "recovery";
const Path pool = "/sysroot";

struct Handle {
    int fd;
    explicit Handle(const Path &path, int flags = O_RDONLY)
        : fd(open(path.c_str(), flags | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600))
    {
        if (fd < 0)
            throw std::system_error(errno, std::generic_category(), path.string());
    }
    ~Handle() { close(fd); }
    Handle(const Handle &) = delete;
    Handle &operator=(const Handle &) = delete;
    std::string pinned() const { return "/proc/" + std::to_string(getpid()) + "/fd/" + std::to_string(fd); }
};

uint64_t number(const Path &file)
{
    const auto value = line(file);
    const auto end = value.data() + value.size();
    uint64_t n = 0;
    const auto result = std::from_chars(value.data(), end, n);
    require(result.ec == std::errc{} && result.ptr == end, "Invalid device attribute");
    return n;
}

std::string attribute(const Path &directory, const std::string &key)
{
    if (!fs::exists(directory / key))
        return {};
    auto value = read(directory / key);
    value.erase(value.find_last_not_of(" \t\r\n") + 1);
    require(value.size() <= 128 && std::all_of(value.begin(), value.end(), [](char c) {
        return c >= 32 && c <= 126;
    }), "Invalid device identity");
    return value;
}

std::string guid(const char *value)
{
    require(value && strlen(value) == 36, "Invalid GPT identifier");
    std::string id(value);
    for (size_t i = 0; i < id.size(); ++i) {
        const bool separator = i == 8 || i == 13 || i == 18 || i == 23;
        require(separator ? id[i] == '-' : isxdigit(static_cast<unsigned char>(id[i])), "Malformed GPT ID");
        id[i] = static_cast<char>(tolower(static_cast<unsigned char>(id[i])));
    }
    return id;
}

Path node(const Disk &disk, unsigned part)
{
    return disk.node.string() + (isdigit(disk.node.string().back()) ? "p" : "") + std::to_string(part);
}

std::string device(const Handle &file)
{
    struct stat info {};
    require(!fstat(file.fd, &info) && S_ISBLK(info.st_mode), "Not a block device");
    return std::to_string(major(info.st_rdev)) + ":" + std::to_string(minor(info.st_rdev));
}

void sameDisk(const Disk &disk, const Handle &file)
{
    uint64_t generation = 0, bytes = 0;
    require(!ioctl(file.fd, BLKGETDISKSEQ, &generation) && generation == disk.generation
            && !ioctl(file.fd, BLKGETSIZE64, &bytes) && bytes == disk.bytes
            && device(file) == disk.device && fs::canonical(Path("/sys/block") / disk.node.filename()) == disk.topology,
            "Disk removed or replaced");
}

void samePartition(const Disk &disk, const Partition &part, const Handle &file)
{
    const auto sys = fs::canonical(Path("/sys/dev/block") / device(file));
    require(sys.parent_path() == disk.topology && number(sys / "partition") == part.number
            && number(sys / "start") == part.range.start / 512 && number(sys / "size") == part.range.bytes / 512
            && fs::is_empty(sys / "holders") && number(disk.topology / "diskseq") == disk.generation,
            "Partition changed or in use");
}

void identify(Partition &part, const Handle &file)
{
    std::unique_ptr<blkid_struct_probe, decltype(&blkid_free_probe)> probe(blkid_new_probe(), blkid_free_probe);
    require(probe && !blkid_probe_set_device(probe.get(), file.fd, 0, 0), "Volume probe");
    const auto result = blkid_do_safeprobe(probe.get());
    require(result == 0 || result == 1, "Ambiguous or unreadable filesystem");
    if (result == 1)
        return;
    const char *value = nullptr;
    require(!blkid_probe_lookup_value(probe.get(), "TYPE", &value, nullptr) && value, "Unknown format");
    part.format = value;
    if (!blkid_probe_lookup_value(probe.get(), "UUID", &value, nullptr) && value)
        part.uuid = value;
}

using Table = std::unique_ptr<fdisk_context, decltype(&fdisk_unref_context)>;
Table table(const Handle &file, const Disk &disk, bool writable)
{
    Table context(fdisk_new_context(), fdisk_unref_context);
    require(context && !fdisk_disable_dialogs(context.get(), 1)
            && !fdisk_assign_device_by_fd(context.get(), file.fd, disk.node.c_str(), !writable)
            && fdisk_get_sector_size(context.get()) == disk.sector
            && fdisk_get_nsectors(context.get()) == disk.bytes / disk.sector, "Cannot read disk geometry");
    return context;
}

Disk snapshot(const Path &path)
{
    Disk disk{};
    disk.node = path;
    const Handle file(path);
    const auto sys = fs::canonical(Path("/sys/block") / path.filename());
    disk.topology = sys;
    disk.device = line(sys / "dev");
    disk.generation = number(sys / "diskseq");
    require(!ioctl(file.fd, BLKGETSIZE64, &disk.bytes) && !ioctl(file.fd, BLKSSZGET, &disk.sector)
            && !ioctl(file.fd, BLKPBSZGET, &disk.physical)
            && (disk.sector == 512 || disk.sector == 4096) && disk.physical >= disk.sector
            && disk.physical <= 4096 && MiB % disk.physical == 0 && disk.bytes >= 2 * MiB
            && disk.bytes % disk.sector == 0 && fs::is_empty(sys / "slaves") && fs::is_empty(sys / "holders"),
            "Unsupported geometry or storage stack");
    sameDisk(disk, file);
    disk.model = attribute(sys, "device/model");
    disk.serial = attribute(sys, "serial");
    if (disk.serial.empty())
        disk.serial = attribute(sys, "device/serial");
    disk.wwn = attribute(sys, "wwid");
    if (disk.wwn.empty())
        disk.wwn = attribute(sys, "device/wwid");
    auto context = table(file, disk, false);
    auto *c = context.get();
    if (!fdisk_has_label(c)) {
        // No partition table is never inferred just from a failed probe.
        Partition whole{};
        identify(whole, file);
        require(!fdisk_get_collision(c) && whole.format.empty(), "Unsupported disk signature");
        return disk;
    }
    require(fdisk_is_label(c, GPT) && !fdisk_verify_disklabel(c)
            && !fdisk_label_is_changed(fdisk_get_label(c, nullptr)) && fdisk_get_npartitions(c) <= 128,
            "Requires an intact GPT");
    char *raw = nullptr;
    require(!fdisk_get_disklabel_id(c, &raw), "Missing GPT identity");
    std::unique_ptr<char, decltype(&free)> id(raw, free);
    disk.guid = guid(id.get());
    for (size_t i = 0; i < fdisk_get_npartitions(c); ++i) {
        const int used = fdisk_is_partition_used(c, i);
        require(used >= 0, "Cannot read GPT entry");
        if (!used)
            continue;
        fdisk_partition *entry = nullptr;
        require(!fdisk_get_partition(c, i, &entry) && entry, "Invalid GPT partition");
        std::unique_ptr<fdisk_partition, decltype(&fdisk_unref_partition)> owner(entry, fdisk_unref_partition);
        const auto start = fdisk_partition_get_start(entry);
        const auto length = fdisk_partition_get_size(entry);
        require(start && length && start < disk.bytes / disk.sector && length <= disk.bytes / disk.sector - start,
                "Partition out of range");
        const auto *type = fdisk_partition_get_type(entry);
        require(type, "Missing partition type");
        const auto *attrs = fdisk_partition_get_attrs(entry);
        Partition part{static_cast<unsigned>(i + 1), guid(fdisk_parttype_get_string(type)),
                       guid(fdisk_partition_get_uuid(entry)), {start * disk.sector, length * disk.sector},
                       attrs ? attrs : "", {}, {}};
        Handle volume(node(disk, part.number));
        samePartition(disk, part, volume);
        identify(part, volume);
        disk.parts.push_back(std::move(part));
    }
    return disk;
}

std::vector<Disk> inventory()
{
    std::vector<Disk> disks;
    std::set<std::string> ids;
    for (const auto &entry : fs::directory_iterator("/sys/block")) {
        const auto name = entry.path().filename().string();
        if (!(name.starts_with("sd") || name.starts_with("vd") || name.starts_with("nvme")
              || name.starts_with("mmcblk")) || number(entry.path() / "size") == 0)
            continue;
        auto disk = snapshot(Path("/dev") / name);
        const auto unique = [&](const std::string &value) {
            require(value.empty() || ids.insert(value).second, "Duplicate disk or volume identity");
        };
        unique(disk.guid);
        unique(disk.wwn);
        for (const auto &part : disk.parts) {
            unique(part.guid);
            unique(part.uuid);
        }
        disks.push_back(std::move(disk));
    }
    return disks;
}

const Partition *role(const Disk &disk, const char *type)
{
    const Partition *result = nullptr;
    for (const auto &part : disk.parts) {
        if (part.type == type) {
            require(!result, "Ambiguous partition roles");
            result = &part;
        }
    }
    return result;
}

struct Mounts {
    std::vector<Path> paths;
    Mounts() { paths.reserve(5); }
    Mounts(const Mounts &) = delete;
    Mounts &operator=(const Mounts &) = delete;

    void attach(const Path &path, const Path &target, const char *type, bool ro)
    {
        fs::create_directory(target);
        const char *options = !type ? nullptr : std::string_view(type) == "vfat" ? "umask=0077" : ro ? "noload" : nullptr;
        const unsigned long flags = !type ? MS_BIND : MS_NOSUID | MS_NODEV | MS_NOEXEC | (ro ? MS_RDONLY : 0);
        require(fs::canonical(target) == target && !mount(path.c_str(), target.c_str(), type, flags, options),
                "Cannot mount " + target.string());
        paths.push_back(target);
    }
    void close()
    {
        while (!paths.empty()) {
            const auto path = paths.back();
            flush(path);
            require(!umount(path.c_str()), "Cannot unmount " + path.string());
            paths.pop_back();
        }
    }
    ~Mounts()
    {
        for (auto it = paths.rbegin(); it != paths.rend(); ++it) {
            if (umount(it->c_str()))
                perror("Recovery mount teardown");
        }
    }
};

void mountRole(Mounts &mounts, const Disk &disk, const Partition &part, const Path &where, bool ro)
{
    Handle volume(node(disk, part.number));
    samePartition(disk, part, volume);
    mounts.attach(volume.pinned(), where, part.type == espType ? "vfat" : "ext4", ro);
    struct stat mounted{}, block{};
    require(!stat(where.c_str(), &mounted) && !fstat(volume.fd, &block) && mounted.st_dev == block.st_rdev,
            "Mounted volume changed");
}

std::string sizeText(Extent range)
{
    return std::to_string(range.bytes / MiB) + " MiB at byte " + std::to_string(range.start);
}

void addPlan(std::vector<Plan> &plans, const Disk &disk, Mode mode, const std::string &title,
             std::vector<Partition> roles, const std::string &effect)
{
    const auto identity = disk.model + " " + disk.serial + " " + disk.wwn + " " + disk.node.string();
    const auto size = std::to_string(disk.bytes / MiB) + " MiB";
    std::string description = identity + " " + size + "\n" + disk.topology.string() + "\n" + effect;
    for (const auto &part : disk.parts)
        description += "\nPartition " + std::to_string(part.number) + " " + part.guid + " " + part.format + " " + sizeText(part.range);
    for (const auto &part : roles) {
        const char *label = part.type == espType ? "EFI" : part.type == poolType ? "System"
            : part.type == rescueType ? "Recovery" : "Diagnostics";
        description += "\n" + std::string(label) + " #" + std::to_string(part.number) + " " + part.guid
            + " " + sizeText(part.range);
    }
    plans.push_back({disk, mode, std::move(roles), title + " · " + identity + " " + size,
                     description, line("/proc/sys/kernel/random/uuid").substr(0, 8)});
}

void newPlan(std::vector<Plan> &plans, const Disk &disk, Extent space, const Partition *shared,
             const Release &release, bool erase)
{
    const auto need = requiredSpace(release, true);
    std::vector<Extent> existing;
    std::set<unsigned> taken;
    if (!erase) {
        for (const auto &part : disk.parts) {
            existing.push_back(part.range);
            taken.insert(part.number);
        }
    }
    const auto layout = allocateRoles(disk.bytes, disk.sector, space, existing,
                                      shared ? std::optional(shared->range) : std::nullopt, need);
    if (shared) {
        Mounts mounts;
        require(shared->format == "vfat", "Invalid shared ESP");
        mountRole(mounts, disk, *shared, esp, true);
        require(fs::space(esp).available >= need.esp && !fs::exists(esp / "loader/loader.conf")
                && !fs::exists(esp / "EFI/Tilanux"), "Insufficient or conflicting shared ESP");
        mounts.close();
    }
    const auto make = [&](const char *type, Extent range) {
        unsigned n = 1;
        while (taken.contains(n))
            ++n;
        require(n <= 128, "GPT full");
        taken.insert(n);
        return Partition{n, type, line("/proc/sys/kernel/random/uuid"), range, {}, {}, {}};
    };
    std::vector<Partition> roles{shared ? *shared : make(espType, layout.esp),
                                 make(poolType, layout.pool), make(rescueType, layout.recovery)};
    const auto title = erase ? "Erase entire disk" : "Free space at " + std::to_string(space.start / MiB) + " MiB";
    std::string effects = erase ? "Erase ALL partitions and data on this disk." : "Preserve every listed partition.";
    effects += shared ? " Reuse EFI without formatting." : " Create FAT32 EFI.";
    effects += " Create unencrypted ext4 system and recovery (in order).";
    addPlan(plans, disk, erase ? Mode::Whole : Mode::Free, title, std::move(roles), effects);
}

bool supported(const Disk &disk)
{
    for (const auto &part : disk.parts) {
        if (part.type == "ca7d7ccb-63ed-4c53-861c-1742536059cc" || part.type == "5808c8aa-7e8f-42e0-85d2-e1e90434cfb3"
            || part.type == "e6d6d379-f507-44c2-a23c-238f2a3df928" || part.type == "a19d880f-05fc-4d3b-a006-743f0f84911e"
            || part.type == "af9b60a0-1431-4f62-bc68-3311714a69ad" || part.format.starts_with("crypto")
            || part.format.ends_with("_member") || part.format == "BitLocker")
            return false;
    }
    return true;
}

void checkManaged(const Disk &disk, const Partition &boot, const Partition &system, const Partition &recoveryPart)
{
    require(!disk.guid.empty() && boot.format == "vfat" && system.format == "ext4"
            && recoveryPart.format == "ext4", "Unsupported managed roles");
    const auto state = pool / "ostree/tilanux";
    const auto data = pool / "ostree/deploy/tilanux/var/lib/tilanux";
    require(fs::canonical(state) == state && fs::canonical(data) == data && line(data / "schema") == "1"
            && !fs::exists(state / "trial") && checksum(line(state / "initial-manager")),
            "Not an accepted schema 1 installation");
    const auto version = std::to_string(number(state / "accepted"));
    const auto commit = line(state / ("tilanux-" + version));
    require(checksum(commit) && fs::exists(esp / "loader/entries" / ("tilanux-" + version + ".conf"))
            && fs::exists(esp / "EFI/Tilanux" / ("tilanux-" + version + ".efi"))
            && line(state / "disk") == disk.guid + " " + boot.guid + " " + system.guid + " " + recoveryPart.guid,
            "Managed storage identity changed");
}

void managedPlans(std::vector<Plan> &plans, const Disk &disk, bool local, Source source, const Release *release)
{
    const auto *boot = role(disk, espType);
    const auto *system = role(disk, poolType);
    const auto *recoveryPart = role(disk, rescueType);
    require(boot && system && recoveryPart, "Missing managed roles");
    Mounts mounts;
    mountRole(mounts, disk, *boot, esp, true);
    mountRole(mounts, disk, *system, pool, true);
    checkManaged(disk, *boot, *system, *recoveryPart);
    const std::vector<Partition> roles{*boot, *system, *recoveryPart};
    const auto state = pool / "ostree/tilanux";
    if (source == Source::Startup) {
        if (fs::exists(state / "previous"))
            addPlan(plans, disk, Mode::Previous, "Previous Tilanux " + std::to_string(number(state / "previous")),
                    roles, "Boot the previous accepted version once. It may lack security fixes.");
        addPlan(plans, disk, Mode::Default, "Automatic startup", roles, "Restore automatic Tilanux boot selection.");
    } else {
        require(release && release->sequence >= number(state / "highest"), "Release is older than the installation");
        const auto space = requiredSpace(*release, false);
        require(fs::space(pool).available >= space.pool && fs::space(esp).available >= space.esp,
                "Insufficient reinstall capacity");
        addPlan(plans, disk, Mode::Preserve, "Reinstall and keep data", roles,
                "Preserve accounts, setup, settings, apps and data. No formatting. Unencrypted ext4.");
        if (!local && system->range.bytes >= requiredSpace(*release, true).pool)
            addPlan(plans, disk, Mode::EraseSystem, "Erase Tilanux only", roles,
                    "Erase all Tilanux accounts, applications and data on the system role. Preserve EFI, recovery and other partitions.");
    }
    mounts.close();
}

void proposals(std::vector<Plan> &plans, const Disk &disk, Source source, const Release *release,
               const Volumes &running, std::string &diagnostics)
{
    const bool local = disk.node == running.disk;
    require(number(disk.topology / "ro") == 0 && supported(disk), "Read-only or unsupported encryption/storage stack");
    if (local) {
        require(!running.pool.empty() && source != Source::Export, "Protected recovery source");
        const Handle system(running.pool, O_RDONLY | O_EXCL);
        const Handle boot(running.esp, O_RDONLY | O_EXCL);
    } else {
        const Handle available(disk.node, O_RDONLY | O_EXCL);
    }
    if (source == Source::Export) {
        require(!local && number(disk.topology / "removable") == 1, "Requires separate removable storage");
        for (const auto &part : disk.parts) {
            if (part.format == "vfat" && part.type == "ebd0a0a2-b9e5-4433-87c0-68b6b72699c7")
                addPlan(plans, disk, Mode::Export, "Export to partition " + std::to_string(part.number), {part},
                        "Create one redacted diagnostic file. Do not format or replace files.");
        }
        return;
    }
    const auto attempt = [&](auto action) {
        try {
            action();
        } catch (const std::exception &error) {
            diagnostics += disk.node.string() + " " + error.what() + "\n";
        }
    };
    if (local || role(disk, poolType) || role(disk, rescueType) || source == Source::Startup) {
        attempt([&] { managedPlans(plans, disk, local, source, release); });
    } else if (!disk.guid.empty()) {
        const auto *shared = role(disk, espType);
        auto ordered = disk.parts;
        std::sort(ordered.begin(), ordered.end(), [](const Partition &a, const Partition &b) {
            return a.range.start < b.range.start;
        });
        uint64_t start = MiB;
        const auto gap = [&](uint64_t end) {
            if (end > start && end - start >= requiredSpace(*release, true).pool)
                attempt([&] { newPlan(plans, disk, {start, end - start}, shared, *release, false); });
        };
        for (const auto &part : ordered) {
            gap(part.range.start);
            start = part.range.start + part.range.bytes;
        }
        gap(disk.bytes - MiB);
    }
    if (!local && release)
        attempt([&] { newPlan(plans, disk, {MiB, disk.bytes - 2 * MiB}, nullptr, *release, true); });
}

void partition(const Plan &plan)
{
    const auto &disk = plan.disk;
    {
        Handle file(disk.node, O_RDWR | O_EXCL);
        sameDisk(disk, file);
        auto context = table(file, disk, true);
        auto *c = context.get();
        if (plan.mode == Mode::Whole)
            require(!fdisk_create_disklabel(c, "gpt"), "GPT creation failed");
        else
            require(fdisk_is_label(c, GPT), "Missing shared GPT");
        for (const auto &part : plan.roles) {
            if (!part.format.empty())
                continue;
            std::unique_ptr<fdisk_partition, decltype(&fdisk_unref_partition)> item(fdisk_new_partition(),
                                                                                    fdisk_unref_partition);
            std::unique_ptr<fdisk_parttype, decltype(&fdisk_unref_parttype)> type(
                fdisk_label_parse_parttype(fdisk_get_label(c, nullptr), part.type.c_str()), fdisk_unref_parttype);
            size_t index = 0;
            require(type && item && !fdisk_partition_set_partno(item.get(), part.number - 1)
                    && !fdisk_partition_set_start(item.get(), part.range.start / disk.sector)
                    && !fdisk_partition_set_size(item.get(), part.range.bytes / disk.sector)
                    && !fdisk_partition_size_explicit(item.get(), 1)
                    && !fdisk_partition_set_type(item.get(), type.get())
                    && !fdisk_partition_set_uuid(item.get(), part.guid.c_str())
                    && !fdisk_add_partition(c, item.get(), &index) && index == part.number - 1, "Cannot add role");
        }
        require(!fdisk_verify_disklabel(c), "Invalid planned GPT");
        sameDisk(disk, file);
        require(!fdisk_write_disklabel(c) && !fsync(file.fd) && !fdisk_reread_partition_table(c),
                "GPT write incomplete. Inspect the disk before retrying.");
    }
    run({"/usr/bin/udevadm", "settle", "--timeout=45"});
}

void validateRoles(const Disk &current, const Plan &plan)
{
    const auto &expected = plan.disk;
    require(current.topology == expected.topology && current.device == expected.device
            && current.generation == expected.generation && current.bytes == expected.bytes
            && current.sector == expected.sector && current.physical == expected.physical
            && current.serial == expected.serial && current.wwn == expected.wwn, "Target replaced");
    if (plan.mode != Mode::Whole) {
        require(current.guid == expected.guid, "GPT identity changed");
        for (const auto &part : expected.parts) {
            if (plan.mode == Mode::EraseSystem && part.type == poolType)
                continue;
            require(std::find(current.parts.begin(), current.parts.end(), part) != current.parts.end(),
                    "Existing partition changed");
        }
    }
    for (const auto &part : plan.roles) {
        const auto *actual = role(current, part.type.c_str());
        require(actual && actual->number == part.number && actual->guid == part.guid
                && actual->range == part.range, "Role differs from confirmed plan");
    }
}

void format(const Plan &plan, const Partition &part)
{
    validateRoles(snapshot(plan.disk.node), plan);
    const auto path = node(plan.disk, part.number);
    {
        Handle available(path, O_RDONLY | O_EXCL);
        samePartition(plan.disk, part, available);
    }
    Handle volume(path);
    samePartition(plan.disk, part, volume);
    if (part.type == espType)
        run({"/usr/sbin/mkfs.fat", "-F", "32", "-s", plan.disk.sector == 4096 ? "1" : "8",
             "-h", std::to_string(part.range.start / plan.disk.sector), volume.pinned()});
    else
        run({"/usr/sbin/mkfs.ext4", "-q", "-F", "-O", "verity", volume.pinned()});
    require(!fsync(volume.fd), "Filesystem sync failed");
    samePartition(plan.disk, part, volume);
}
} // namespace

std::vector<Plan> inspect(Source source, const Release *release, std::string &diagnostics)
{
    const auto running = discover(variable("LoaderDevicePartUUID"));
    require(fs::equivalent(running.recovery, "/dev/block/" + line(work / "pool")), "Recovery source changed");
    std::vector<Plan> plans;
    for (const auto &disk : inventory()) {
        try {
            proposals(plans, disk, source, release, running, diagnostics);
        } catch (const std::exception &error) {
            diagnostics += disk.node.string() + " " + error.what() + "\n";
        }
    }
    require(plans.size() <= 128 && diagnostics.size() < 16384, "Too many devices");
    return plans;
}

void executePlan(const Plan &plan, const Release *release, Source source, const std::string &job,
                 const Progress &progress)
{
    const Handle lock(work / "deployment.lock", O_RDWR | O_CREAT);
    require(!flock(lock.fd, LOCK_EX | LOCK_NB), "Another deployment is active");
    Mounts mounts;
    if (release) {
        const auto origin = source == Source::Offline ? offlineDirectory() : downloads;
        mounts.attach(origin, work / "source", nullptr, true);
        const auto checked = verify(work / "source", 0, {});
        require(checked.manifest == release->manifest, "Release changed");
        checked.checkOffline(work / "source");
    }
    const auto running = discover(variable("LoaderDevicePartUUID"));
    require(fs::equivalent(running.recovery, "/dev/block/" + line(work / "pool")), "Source device changed");
    const auto &disk = plan.disk;
    const bool local = disk.node == running.disk;
    require(!local || plan.mode == Mode::Preserve || plan.mode == Mode::Previous || plan.mode == Mode::Default,
            "Protected source disk");
    const auto disks = inventory();
    require(std::find(disks.begin(), disks.end(), disk) != disks.end(), "Disk changed. Select the target again.");
    std::vector<Plan> current;
    std::string diagnostics;
    proposals(current, disk, source, release, running, diagnostics);
    require(std::any_of(current.begin(), current.end(), [&](const Plan &candidate) {
        if (candidate.mode != plan.mode || candidate.roles.size() != plan.roles.size())
            return false;
        for (size_t i = 0; i < plan.roles.size(); ++i) {
            if (candidate.roles[i].number != plan.roles[i].number || candidate.roles[i].type != plan.roles[i].type
                || candidate.roles[i].range != plan.roles[i].range)
                return false;
        }
        return true;
    }), "No longer eligible. " + diagnostics);

    const Handle whole(disk.node);
    sameDisk(disk, whole);
    if (plan.mode == Mode::Export) {
        mountRole(mounts, disk, plan.roles.at(0), esp, false);
        publish(esp / ("Tilanux-" + job + ".txt"), "Tilanux Recovery\nBuild " + line("/usr/lib/tilanux/sequence")
                + "\nSecure Boot " + line(work / "secure") + "\nCommit " + line(work / "commit") + "\n", false);
        mounts.close();
        return;
    }
    const auto &boot = plan.roles.at(0);
    const auto &system = plan.roles.at(1);
    const auto &backup = plan.roles.at(2);
    if (plan.mode == Mode::Previous || plan.mode == Mode::Default) {
        mountRole(mounts, disk, boot, esp, true);
        mountRole(mounts, disk, system, pool, true);
        checkManaged(disk, boot, system, backup);
        selectStartup(plan.mode == Mode::Previous);
        mounts.close();
        return;
    }
    require(release, "Missing verified release");
    const auto intent = job + " " + release->id + " " + boot.guid + " " + system.guid + " " + backup.guid;
    publish(work / "installation", intent);
    const bool fresh = plan.mode == Mode::Whole || plan.mode == Mode::Free;
    if (fresh) {
        partition(plan);
        for (const auto &part : plan.roles) {
            if (part.format.empty())
                format(plan, part);
        }
    } else if (plan.mode == Mode::EraseSystem) {
        format(plan, system);
    }
    sameDisk(disk, whole);
    const auto target = snapshot(disk.node);
    validateRoles(target, plan);
    mountRole(mounts, disk, boot, esp, false);
    if (local)
        mounts.attach(pool, rescue, nullptr, true);
    else
        mountRole(mounts, disk, backup, rescue, false);
    mountRole(mounts, disk, system, pool, false);
    publish(pool / ".tilanux-install", intent, false);
    progress(Stage::Deploy, "Importing the verified system and local recovery");
    const auto identity = target.guid + " " + boot.guid + " " + system.guid + " " + backup.guid;
    installSystem(*release, identity, fresh, plan.mode == Mode::EraseSystem);
    progress(Stage::Verify, "Verifying installed files and startup entries");
    sameDisk(disk, whole);
    validateRoles(snapshot(disk.node), plan);
    const auto state = pool / "ostree/tilanux";
    require(line(state / "disk") == identity, "Target identity mismatch");
    const auto deployed = fs::canonical(pool / "ostree" / ("tilanux-" + release->commit));
    require(deployed.parent_path() == pool / "ostree/deploy/tilanux/deploy"
            && deployed.stem() == release->commit, "Target deployment mismatch");
    release->identity.check(deployed / "usr/lib/tilanux/release.json");
    release->modules.check(deployed / "usr/lib/tilanux/modules");
    for (const auto *name : {"usr/bin/tilanux-installer", "usr/bin/apt-get", "usr/sbin/grub-install", "usr/lib/live"})
        require(!fs::exists(deployed / name), "Unexpected installed content");
    if (fresh || plan.mode == Mode::EraseSystem)
        require(read(deployed / "etc/passwd", 65536) == read(deployed / "usr/etc/passwd", 65536),
                "Unexpected personal accounts on fresh install");
    publish(state / "installation", intent + " verified");
    require(fs::remove(pool / ".tilanux-install"), "Cannot complete installation record");
    mounts.close();
    publish(work / "installation", intent + " unmounted");
}
} // namespace tilanux::recovery
