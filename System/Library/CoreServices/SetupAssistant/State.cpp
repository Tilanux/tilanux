// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "State.h"

#include <blkid/blkid.h>
#include <fcntl.h>
#include <fstream>
#include <memory>
#include <pwd.h>
#include <shadow.h>
#include <sstream>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#include "base/Settings.h"

namespace tilanux::setup {
namespace {
constexpr auto recordPath = "/var/lib/tilanux/setup.json";
constexpr auto association = "/home/.tilanux/installation-association.json";
constexpr auto efi = "/boot/efi/EFI/Tilanux/installation-association.json";

bool missing(const char *path)
{
    struct stat info{};
    return lstat(path, &info) && errno == ENOENT;
}

void privateDirectory(const char *path, Result error)
{
    struct stat info{};
    require(!lstat(path, &info) && S_ISDIR(info.st_mode) && !info.st_uid && (info.st_mode & 0777) == 0700, error);
}

void checkRole(const char *path, const Json &role, const char *type)
{
    struct stat info{};
    require(!lstat(path, &info) && S_ISDIR(info.st_mode) && !info.st_uid && !(info.st_mode & 0022), Result::Storage);
    const auto device = "/dev/block/" + std::to_string(major(info.st_dev)) + ":" + std::to_string(minor(info.st_dev));
    const auto probe = std::unique_ptr<blkid_struct_probe, decltype(&blkid_free_probe)>(
        blkid_new_probe_from_filename(device.c_str()), blkid_free_probe);
    require(probe && !blkid_probe_enable_partitions(probe.get(), 1)
            && !blkid_probe_set_partitions_flags(probe.get(), BLKID_PARTS_ENTRY_DETAILS)
            && !blkid_do_safeprobe(probe.get()), Result::Storage);
    const auto verify = [&](const char *key, const Json &expected) {
        const char *value = nullptr;
        require(!blkid_probe_lookup_value(probe.get(), key, &value, nullptr) && value && expected == value,
                Result::Storage);
    };
    verify("TYPE", type);
    verify("PART_ENTRY_UUID", role.at("partition"));
    verify("UUID", role.at("filesystem"));
}

// Only for conventional systems without installed roles. Migrate the DM
// decision using an actual local home and credential. Never issue a setup
// request or manufacture a product installation identity on an upgrade.
bool conventional()
{
    if (!missing(association) || !missing(efi)
        || readFile("/etc/fstab").find("/var/lib/tilanux-recovery") != std::string::npos)
        return false;
    const auto close = [](FILE *file) { fclose(file); };
    const auto accounts = std::unique_ptr<FILE, decltype(close)>(fopen("/etc/passwd", "re"), close);
    if (!accounts)
        return false;
    const base::Settings sessions("/var/lib/tilanux-dm/state.conf");
    while (auto *pw = fgetpwent(accounts.get())) {
        if (pw->pw_uid < 1000 || pw->pw_uid > 60000 || pw->pw_gid == 0)
            continue;
        const std::string user = pw->pw_name;
        struct stat home{};
        if ("/home/" + user != pw->pw_dir || lstat(pw->pw_dir, &home)
            || !S_ISDIR(home.st_mode) || pw->pw_uid != home.st_uid)
            continue;
        auto *entry = getspnam(user.c_str());
        if (entry && (entry->sp_pwdp[0] == '$' || sessions.contains("Sessions/" + user)))
            return true;
    }
    return false;
}
} // namespace

std::string readFile(const Path &path)
{
    ScopedFd fd(open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
    struct stat info{};
    require(fd.isValid() && !fstat(fd.get(), &info) && S_ISREG(info.st_mode) && !info.st_uid
            && !(info.st_mode & 0022) && info.st_size >= 0 && info.st_size <= 16384, Result::State);
    std::string bytes(info.st_size, '\0');
    require(read(fd.get(), bytes.data(), bytes.size()) == info.st_size, Result::State);
    return bytes;
}

void publish(const Path &path, const std::string &bytes, mode_t mode)
{
    ScopedFd directory(open(path.parent_path().c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    require(directory.isValid(), Result::State);
    const auto name = path.filename().string();
    const auto temp = "." + name + ".setup";
    const int dir = directory.get();
    require(!unlinkat(dir, temp.c_str(), 0) || errno == ENOENT, Result::State);
    ScopedFd file(openat(dir, temp.c_str(), O_CREAT | O_EXCL | O_NOFOLLOW | O_WRONLY | O_CLOEXEC, mode));
    require(file.isValid() && !fchmod(file.get(), mode)
            && write(file.get(), bytes.data(), bytes.size()) == ssize_t(bytes.size())
            && !fsync(file.get()) && !renameat(dir, temp.c_str(), dir, name.c_str()) && !fsync(dir),
            Result::State);
    require(readFile(path) == bytes, Result::State);
}

Json state()
{
    privateDirectory("/var/lib/tilanux", Result::State);
    struct stat info{};
    require(!lstat(recordPath, &info) && (info.st_mode & 0777) == 0600 && info.st_nlink == 1, Result::State);
    const auto bytes = readFile(recordPath);
    const auto record = Json::parse(bytes);
    const auto phase = record.at("state").get<std::string>();
    require(record.dump() + "\n" == bytes && record.at("schema") == 1
            && record.at("installation").get<std::string>().size() == 36
            && (phase == "in-progress" || (record.size() == 3 &&
                (phase == "required" || phase == "reconcile" || phase == "complete"))), Result::State);
    return record;
}

void save(const Json &record)
{
    privateDirectory("/var/lib/tilanux", Result::State);
    publish(recordPath, record.dump() + "\n", 0600);
    require(state() == record, Result::State);
}

ScopedFd data(const Json &record)
{
    std::ifstream mounts("/proc/self/mountinfo");
    unsigned count = 0;
    for (std::string line; std::getline(mounts, line);) {
        std::istringstream row(line);
        std::string id, parent, device, root, path;
        require(bool(row >> id >> parent >> device >> root >> path), Result::Storage);
        require(!path.starts_with("/home/"), Result::Storage);
        if (path == "/home") {
            require(root == "/", Result::Storage);
            ++count;
        }
    }
    ScopedFd home(open("/home", O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    struct statvfs flags{};
    require(mounts.eof() && count == 1 && home.isValid() && !fstatvfs(home.get(), &flags)
            && !(flags.f_flag & ST_RDONLY), Result::Storage);
    privateDirectory("/home/.tilanux", Result::Storage);
    const auto bytes = readFile(association);
    require(bytes == readFile(efi), Result::Storage);
    const auto identity = Json::parse(bytes);
    require(identity.at("schema") == 1 && identity.at("architecture") == "amd64"
            && identity.at("installation") == record.at("installation"), Result::Storage);
    const auto &roles = identity.at("roles");
    require(roles.size() == 4, Result::Storage);
    checkRole("/", roles.at(1), "ext4");
    checkRole("/home", roles.at(2), "ext4");
    checkRole("/boot/efi", roles.at(0), "vfat");
    return home;
}

bool configured()
{
    if (missing(recordPath))
        return conventional();
    const auto record = state();
    if (record.at("state") != "complete")
        return false;
    data(record);
    return true;
}
} // namespace tilanux::setup
