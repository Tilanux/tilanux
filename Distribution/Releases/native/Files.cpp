// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Release.h"

#include <fcntl.h>
#include <openssl/evp.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace tilanux::installation {
std::string uuid() { return line("/proc/sys/kernel/random/uuid"); }

namespace {
void writeBytes(int fd, const char *data, size_t count)
{
    while (count) {
        const auto n = write(fd, data, count);
        if (n < 0 && errno == EINTR)
            continue;
        require(n > 0, "Storage write failed");
        data += n;
        count -= static_cast<size_t>(n);
    }
}

void store(const Path &path, mode_t mode, auto writer, const std::string &reservation = {})
{
    const auto temporary = path.parent_path() / (".new-" + (reservation.empty() ? uuid() : reservation));
    // Exclusive creation in a previously checked, root-only directory.
    const Handle file(temporary, O_CREAT | O_EXCL | O_WRONLY, 0600);
    try {
        writer(file.fd);
        // The service umask must protect new files. Install the requested
        // final mode on the pinned inode before atomic publication.
        if (mode != 0600)
            require(!fchmod(file.fd, mode), "Cannot set installed file permissions");
        require(!fsync(file.fd) && !rename(temporary.c_str(), path.c_str()), "Cannot publish durable file");
        flush(path.parent_path());
    } catch (...) {
        unlink(temporary.c_str());
        throw;
    }
}
} // namespace

void flush(const Path &path)
{
    const Handle file(path, O_RDONLY);
    require(!fsync(file.fd), "Storage sync failed");
}

void publish(const Path &path, const std::string &content, mode_t mode)
{
    store(path, mode, [&](int fd) { writeBytes(fd, content.data(), content.size()); });
}

void privateDirectory(const Path &path)
{
    if (mkdir(path.c_str(), 0700))
        require(errno == EEXIST, "Cannot create maintenance directory");
    const Handle dir(path, O_DIRECTORY | O_RDONLY);
    struct stat s{};
    require(!fstat(dir.fd, &s) && !s.st_uid && (s.st_mode & 07777) == 0700, "Unsafe maintenance directory");
    flush(path.parent_path());
}

std::string readFile(const Path &path, size_t limit)
{
    const Handle file(path, O_RDONLY);
    struct stat s{};
    require(!fstat(file.fd, &s) && S_ISREG(s.st_mode) && s.st_nlink == 1 && s.st_size >= 0
            && static_cast<uint64_t>(s.st_size) <= limit, "Unsafe file or size");
    std::string result(static_cast<size_t>(s.st_size), '\0');
    size_t offset = 0;
    while (offset < result.size()) {
        const auto n = read(file.fd, result.data() + offset, result.size() - offset);
        require(n > 0, "Short file read");
        offset += static_cast<size_t>(n);
    }
    return result;
}

Json parse(const std::string &raw)
{
    auto value = Json::parse(raw, [](int depth, auto, auto &) {
        require(depth <= 12, "Metadata nesting limit");
        return true;
    }, false);
    require(value.is_object() && value.dump() + "\n" == raw, "Malformed or duplicate metadata");
    return value;
}

std::string run(std::vector<std::string> args, size_t limit, int input, int expected)
{
    require(!args.empty() && args.front().starts_with('/'), "Invalid executable");
    std::vector<char *> argv;
    for (auto &s : args) {
        require(s.find('\0') == std::string::npos, "Invalid argument");
        argv.push_back(s.data());
    }
    argv.push_back(nullptr);
    int pipefd[2];
    require(!pipe2(pipefd, O_CLOEXEC), "Cannot create command pipe");
    const pid_t pid = fork();
    if (!pid) {
        if ((input < 0 || dup2(input, STDIN_FILENO) >= 0) && dup2(pipefd[1], STDOUT_FILENO) >= 0)
            execv(argv.front(), argv.data());
        _exit(127);
    }
    close(pipefd[1]);
    std::array<char, 16384> buffer{};
    std::string output;
    ssize_t n = 0;
    while (output.size() <= limit) {
        n = read(pipefd[0], buffer.data(), buffer.size());
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        output.append(buffer.data(), static_cast<size_t>(n));
    }
    close(pipefd[0]);
    int status = 0;
    pid_t result = -1;
    if (pid > 0) {
        do { result = waitpid(pid, &status, 0); } while (result < 0 && errno == EINTR);
    }
    require(result > 0 && n == 0 && output.size() <= limit && WIFEXITED(status) && WEXITSTATUS(status) == expected,
            args.front() + " failed (status " + std::to_string(status) + ")");
    return output;
}

std::string digest(int fd, uint64_t bytes, std::stop_token cancel)
{
    struct stat st{};
    require(!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size >= 0
            && static_cast<uint64_t>(st.st_size) == bytes, "Artifact size changed");
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> hash(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    require(hash && EVP_DigestInit_ex(hash.get(), EVP_sha256(), nullptr), "SHA-256 unavailable");
    std::vector<char> buffer(MiB);
    for (uint64_t i = 0; i < bytes;) {
        require(!cancel.stop_requested(), "Verification cancelled");
        const auto n = pread(fd, buffer.data(), std::min(bytes - i, MiB), static_cast<off_t>(i));
        require(n > 0 && EVP_DigestUpdate(hash.get(), buffer.data(), static_cast<size_t>(n)), "Artifact read failed");
        i += static_cast<uint64_t>(n);
    }
    std::array<unsigned char, 32> data{};
    require(EVP_DigestFinal_ex(hash.get(), data.data(), nullptr), "SHA-256 failed");
    std::string result;
    constexpr auto hex = "0123456789abcdef";
    for (auto byte : data) {
        result += hex[byte >> 4];
        result += hex[byte & 15];
    }
    return result;
}

void Artifact::check(const Path &path, std::stop_token cancel) const
{
    const Handle file(path, O_RDONLY);
    require(digest(file.fd, size, cancel) == hash, "Invalid digest for " + path.filename().string());
}

void Artifact::copy(const Path &source, const Path &target, const std::string &reservation) const
{
    const Handle file(source, O_RDONLY);
    store(target, 0600, [&](int fd) {
        std::vector<char> buffer(MiB);
        for (uint64_t i = 0; i < size;) {
            const auto n = read(file.fd, buffer.data(), std::min(size - i, MiB));
            require(n > 0, "Short transfer");
            writeBytes(fd, buffer.data(), static_cast<size_t>(n));
            i += static_cast<uint64_t>(n);
        }
    }, reservation);
    check(target);
}
} // namespace tilanux::installation
