// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Storage.h"

#include <algorithm>
#include <array>
#include <blkid/blkid.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <openssl/evp.h>
#include <stdexcept>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace tilanux::deployment {
namespace {
class File {
public:
    File(const Path &path, int flags) : fd(open(path.c_str(), flags | O_CLOEXEC | O_NOFOLLOW, 0600))
    {
        if (fd < 0)
            throw std::system_error(errno, std::generic_category(), path.string());
    }
    ~File() { close(fd); }
    File(const File &) = delete;
    File &operator=(const File &) = delete;
    const int fd;
};

size_t take(int fd, char *buffer, size_t capacity)
{
    ssize_t count;
    do {
        count = ::read(fd, buffer, capacity);
    } while (count < 0 && errno == EINTR);
    if (count < 0)
        throw std::system_error(errno, std::generic_category(), "read");
    return static_cast<size_t>(count);
}
} // namespace

void require(bool ok, const std::string &operation)
{
    if (!ok)
        throw std::runtime_error(operation);
}

std::string read(const Path &path, size_t limit)
{
    File file(path, O_RDONLY | O_NONBLOCK);
    struct stat info {};
    require(fstat(file.fd, &info) == 0 && S_ISREG(info.st_mode), "expected file " + path.string());
    std::string value(limit + 1, '\0');
    size_t used = 0;
    while (used <= limit) {
        const auto n = take(file.fd, value.data() + used, value.size() - used);
        if (!n)
            break;
        used += n;
    }
    require(used <= limit, "oversized " + path.string());
    value.resize(used);
    return value;
}

std::string line(const Path &path)
{
    auto value = read(path);
    if (value.ends_with('\n'))
        value.pop_back();
    require(!value.empty() && value.find_first_of("\r\n\0", 0, 3) == std::string::npos,
            "invalid line " + path.string());
    return value;
}

void flush(const Path &path)
{
    File file(path, O_RDONLY);
    require(fsync(file.fd) == 0 && syncfs(file.fd) == 0, "sync failed " + path.string());
}

void publish(const Path &path, const std::string &contents, bool replace)
{
    const Path temporary = path.string() + ".pending";
    // Replacement is used only for serialized, Tilanux-owned state.
    // Recover an interrupted write without following a stale symlink.
    if (replace)
        fs::remove(temporary);
    File file(temporary, O_WRONLY | O_CREAT | O_EXCL);
    try {
        require(write(file.fd, contents.data(), contents.size()) == static_cast<ssize_t>(contents.size())
                && fsync(file.fd) == 0, "write failed " + path.string() + ": " + strerror(errno));
        require(renameat2(AT_FDCWD, temporary.c_str(), AT_FDCWD, path.c_str(),
                          replace ? 0 : RENAME_NOREPLACE) == 0, "cannot publish " + path.string());
    } catch (...) {
        fs::remove(temporary);
        throw;
    }
    flush(path.parent_path());
    require(read(path, contents.size()) == contents, "readback failed " + path.string());
}

bool checksum(const std::string &value)
{
    return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == std::string::npos;
}

std::string digest(const Path &path, uint64_t size)
{
    File file(path, O_RDONLY | O_NONBLOCK);
    struct stat info {};
    require(fstat(file.fd, &info) == 0 && S_ISREG(info.st_mode) && info.st_size > 0
            && static_cast<uint64_t>(info.st_size) == (size ? size : fs::file_size(path))
            && (size || info.st_size <= 16 * 1024 * 1024), "invalid size " + path.string());
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    require(ctx && EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) == 1, "SHA256 init");
    std::array<char, 131072> buffer;
    auto remaining = static_cast<uint64_t>(info.st_size);
    while (remaining) {
        const size_t n = take(file.fd, buffer.data(), std::min(remaining, buffer.size()));
        require(n && EVP_DigestUpdate(ctx.get(), buffer.data(), n) == 1, "incomplete " + path.string());
        remaining -= n;
    }
    std::array<unsigned char, 32> hash;
    require(!take(file.fd, buffer.data(), 1) && EVP_DigestFinal_ex(ctx.get(), hash.data(), nullptr) == 1,
            "SHA256 final");
    std::string value;
    constexpr auto hex = "0123456789abcdef";
    for (const auto byte : hash) {
        value += hex[byte >> 4];
        value += hex[byte & 15];
    }
    return value;
}

void run(const std::vector<std::string> &args)
{
    std::vector<char *> argv;
    for (const auto &arg : args)
        argv.push_back(const_cast<char *>(arg.c_str()));
    argv.push_back(nullptr);
    const auto pid = fork();
    require(pid >= 0, "fork");
    if (pid == 0) {
        execv(argv[0], argv.data());
        _exit(127);
    }
    int status = 0;
    pid_t result;
    do {
        result = waitpid(pid, &status, 0);
    } while (result < 0 && errno == EINTR);
    require(result == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0,
            args.front() + " failed, wait status " + std::to_string(status));
}

std::string variable(const std::string &name)
{
    const auto bytes = read("/sys/firmware/efi/efivars/" + name + "-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f", 516);
    std::string result;
    for (size_t i = 4; i + 1 < bytes.size(); i += 2) {
        if (bytes[i + 1] || bytes[i] < 0)
            break;
        if (!bytes[i] && i + 2 == bytes.size())
            return result;
        result += bytes[i];
    }
    throw std::runtime_error("invalid loader variable " + name);
}

Volumes discover(const std::string &uuid)
{
    require(uuid.size() == 36, "invalid ESP identifier");
    Volumes match;
    for (const auto &entry : fs::directory_iterator("/sys/block")) {
        const auto name = entry.path().filename().string();
        if (!(name.starts_with("sd") || name.starts_with("vd") || name.starts_with("nvme")
              || name.starts_with("mmcblk")) || line(entry.path() / "size") == "0")
            continue;
        Volumes disk;
        disk.disk = "/dev/" + name;
        std::unique_ptr<blkid_struct_probe, decltype(&blkid_free_probe)> probe(
            blkid_new_probe_from_filename(disk.disk.c_str()), blkid_free_probe);
        require(bool(probe), "cannot probe " + name);
        // An unpartitioned filesystem (including a removable FAT volume)
        // has no partition list. Distinguish that from a failed probe.
        require(!blkid_probe_enable_superblocks(probe.get(), 0)
                && !blkid_probe_enable_partitions(probe.get(), 1), "partition probing");
        const int result = blkid_do_fullprobe(probe.get());
        require(result >= 0, "partition I/O error on " + name);
        if (result == 1 || !blkid_probe_has_value(probe.get(), "PTTYPE"))
            continue;
        const auto list = blkid_probe_get_partitions(probe.get());
        require(list != nullptr, "cannot enumerate " + name);
        const auto table = blkid_partlist_get_table(list);
        if (!table || strcmp(blkid_parttable_get_type(table), "gpt"))
            continue;
        bool ambiguous = false;
        for (int i = 0; i < blkid_partlist_numof_partitions(list); ++i) {
            const auto part = blkid_partlist_get_partition(list, i);
            const auto type = blkid_partition_get_type_string(part);
            const auto id = blkid_partition_get_uuid(part);
            const int number = blkid_partition_get_partno(part);
            const auto device = disk.disk + (isdigit(name.back()) ? "p" : "") + std::to_string(number);
            require(type && id && number > 0, "invalid GPT partition");
            if (!strcasecmp(id, uuid.c_str())) {
                require(disk.esp.empty() && !strcasecmp(type, "c12a7328-f81f-11d2-ba4b-00a0c93ec93b"),
                        "invalid ESP");
                disk.esp = device;
                disk.partition = number;
            }
            if (!strcasecmp(type, "9274d304-d613-471b-a95d-2f3f2573cc85")) {
                ambiguous |= !disk.pool.empty();
                disk.pool = device;
            }
            if (!strcasecmp(type, "e7d586d4-e82c-4e29-a8d7-a5262d3f19b0")) {
                ambiguous |= !disk.recovery.empty();
                disk.recovery = device;
            }
        }
        if (!disk.esp.empty()) {
            require(match.esp.empty() && !ambiguous, "ambiguous Tilanux disk");
            match = disk;
        }
    }
    require(!match.esp.empty(), "boot ESP unavailable");
    return match;
}
} // namespace tilanux::deployment
