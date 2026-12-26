// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationCommands.h"

#include "DiskLayoutReading.h"

#include "base/File.h"
#include "base/Strings.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>

namespace file = tilanux::base::file;
namespace fs = std::filesystem;
namespace strings = tilanux::base::strings;

// What every command runs with, the install's own and not the service's.
static const char* const kEnvironment[] = {
        "PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
        "LC_ALL=C.UTF-8",
        "HOME=/root",
        "DEBIAN_FRONTEND=noninteractive",
        nullptr,
};

// The lines kept for the error message of a command that failed.
static constexpr size_t kErrorLines = 4;

// The command as a shell would read it. No installation command carries
// account data: the installer creates no account.
static std::string quoted(const std::vector<std::string>& command)
{
    std::string text;
    for (const std::string& argument : command) {
        if (!text.empty())
            text += ' ';
        const bool plain = !argument.empty()
                && argument.find_first_of(" \t\n'\"\\$`*?&;|<>()") == std::string::npos;
        text += plain ? argument : '\'' + strings::replaceAll(argument, "'", "'\\''") + '\'';
    }
    return text;
}

InstallationCommands::InstallationCommands(std::string target, std::string logPath, std::string disk,
                                           uint64_t diskSequence, std::string sys)
    : m_target(std::move(target))
    , m_logPath(std::move(logPath))
    , m_disk(std::move(disk))
    , m_diskSequence(diskSequence)
    , m_sys(std::move(sys))
{
}

InstallationCommands::~InstallationCommands()
{
    if (m_log)
        std::fclose(m_log);
}

void InstallationCommands::openLog()
{
    m_log = std::fopen(m_logPath.c_str(), "ae");
    if (m_log)
        ::fchmod(fileno(m_log), 0600);
}

void InstallationCommands::log(std::string_view text)
{
    if (!m_log)
        return;
    std::fwrite(text.data(), 1, text.size(), m_log);
    std::fflush(m_log);
}

bool InstallationCommands::copyLogToTarget()
{
    if (!m_log || std::fflush(m_log) != 0)
        return fail("Cannot write the installation log " + m_logPath + '.');
    std::error_code error;
    fs::create_directories(inTarget("/var/log/installer"), error);
    const std::string destination = inTarget("/var/log/installer/tilanux-installer.log");
    if (!fs::copy_file(m_logPath, destination, fs::copy_options::overwrite_existing, error)
        || ::chmod(destination.c_str(), 0600) != 0)
        return fail("Cannot copy the installation log into the installed system: "
                    + (error ? error.message() : std::string(std::strerror(errno))));
    return true;
}

bool InstallationCommands::exec(const std::vector<std::string>& command, const std::string& input,
                                const std::function<void(std::string_view line)>& line, std::string* output)
{
    return run(command, input, line, output, 0);
}

bool InstallationCommands::execWithFile(const std::vector<std::string>& command, int file,
                                        const std::function<void(std::string_view line)>& line)
{
    // The standard streams are the command's own; the file is never one of them.
    if (file <= STDERR_FILENO)
        return fail("No file to give " + (command.empty() ? std::string("the command") : command.front()) + '.');
    return run(command, {}, line, nullptr, 0, file);
}

std::optional<int> InstallationCommands::chrootExitStatus(std::vector<std::string> command, std::string* output)
{
    command.insert(command.begin(), {"chroot", m_target});
    int exitStatus = -1;
    // Every exit status counts as run; only one that cannot be had fails.
    if (!run(command, {}, {}, output, 255, -1, &exitStatus))
        return std::nullopt;
    return exitStatus;
}

bool InstallationCommands::run(const std::vector<std::string>& command, const std::string& input,
                               const std::function<void(std::string_view line)>& line, std::string* output,
                               int highestSuccess, int file, int* exitStatus)
{
    if (command.empty())
        return fail("No command to run.");
    // diskSequence() is 0 for a disk that is gone, so a reviewed sequence of
    // 0 would let every command through for a disconnected disk.
    if (command.front() != "umount" && (m_diskSequence == 0 || diskSequence(m_disk, m_sys) != m_diskSequence))
        return fail("The destination disk was disconnected or replaced.");
    log("$ " + quoted(command) + '\n');

    int in[2] = {-1, -1};
    int out[2] = {-1, -1};
    if (::pipe2(in, O_CLOEXEC) != 0)
        return fail(std::string("Cannot start ") + command.front() + ": " + std::strerror(errno));
    if (::pipe2(out, O_CLOEXEC) != 0) {
        const int error = errno;
        ::close(in[0]);
        ::close(in[1]);
        return fail(std::string("Cannot start ") + command.front() + ": " + std::strerror(error));
    }

    std::vector<char*> argv;
    for (const std::string& argument : command)
        argv.push_back(const_cast<char*>(argument.c_str()));
    argv.push_back(nullptr);

    const pid_t pid = ::fork();
    if (pid == 0) {
        ::dup2(in[0], STDIN_FILENO);
        ::dup2(out[1], STDOUT_FILENO);
        ::dup2(out[1], STDERR_FILENO);
        // The given file as descriptor 3, open across exec. dup2 onto the
        // same number would keep close-on-exec, so that case clears it.
        if (file >= 0 && (file == 3 ? ::fcntl(3, F_SETFD, 0) != 0 : ::dup2(file, 3) != 3))
            ::_exit(127);
        ::close_range(file >= 0 ? 4 : 3, ~0U, 0);
        ::execvpe(argv[0], argv.data(), const_cast<char* const*>(kEnvironment));
        ::_exit(127);
    }
    ::close(in[0]);
    ::close(out[1]);
    if (pid < 0) {
        ::close(in[1]);
        ::close(out[0]);
        return fail(std::string("Cannot start ") + command.front() + ": " + std::strerror(errno));
    }

    // Small enough for the pipe: a partition table or debconf selections.
    const bool sent = input.empty()
            || file::writeWithoutSigpipe(in[1], input.data(), input.size()) == ssize_t(input.size());
    ::close(in[1]);

    std::string pending;
    std::vector<std::string> tail;
    const auto takeLine = [&](std::string text) {
        if (text.empty())
            return;
        log(text + '\n');
        if (output)
            *output += text + '\n';
        if (line)
            line(text);
        tail.push_back(std::move(text));
        if (tail.size() > kErrorLines)
            tail.erase(tail.begin());
    };
    char buffer[4096];
    for (;;) {
        const ssize_t read = ::read(out[0], buffer, sizeof buffer);
        if (read < 0 && errno == EINTR)
            continue;
        if (read <= 0)
            break;
        for (ssize_t i = 0; i < read; ++i) {
            // unsquashfs and mkfs redraw their progress with carriage returns.
            if (buffer[i] == '\n' || buffer[i] == '\r')
                takeLine(std::exchange(pending, {}));
            else
                pending += buffer[i];
        }
    }
    takeLine(std::move(pending));
    ::close(out[0]);

    int status = 0;
    while (::waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR)
            return fail("Cannot confirm completion of " + command.front());
    }
    if (!sent)
        return fail("Could not send all input to " + command.front());
    if (WIFEXITED(status) && exitStatus)
        *exitStatus = WEXITSTATUS(status);
    if (WIFEXITED(status) && WEXITSTATUS(status) <= highestSuccess)
        return true;

    std::string message = command.front() + " failed";
    if (WIFEXITED(status))
        message += " with exit code " + std::to_string(WEXITSTATUS(status));
    if (!tail.empty())
        message += ":\n" + strings::join(tail, "\n");
    return fail(message);
}

bool InstallationCommands::chroot(std::vector<std::string> command, const std::string& input, std::string* output)
{
    command.insert(command.begin(), {"chroot", m_target});
    return exec(command, input, {}, output);
}

bool InstallationCommands::writeFile(const std::string& path, const std::string& contents, unsigned mode)
{
    if (!file::writeAtomically(path, contents))
        return fail("Cannot write " + path.substr(m_target.size()) + '.');
    ::chmod(path.c_str(), mode);
    return true;
}

std::string InstallationCommands::uuidOf(const std::string& device)
{
    std::string output;
    if (!exec({"blkid", "--match-tag", "UUID", "--output", "value", device}, {}, {}, &output))
        return {};
    return std::string(strings::trimmed(output));
}

bool InstallationCommands::fail(std::string message)
{
    m_error = std::move(message);
    return false;
}
