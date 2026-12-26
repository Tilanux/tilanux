// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Runs an installation's commands one after the other, in the installation's
// own environment, and logs them. Every command but umount first checks that
// the destination is still the disk that was reviewed; a disk that was never
// identified (sequence 0) is not one. The last problem is kept as the
// installation's error.
class InstallationCommands
{
public:
    // `target` is the root the system is installed below; `diskSequence` is
    // the kernel's sequence number of `disk` when it was reviewed, as `sys`
    // reports it.
    InstallationCommands(std::string target, std::string logPath, std::string disk, uint64_t diskSequence,
                         std::string sys = "/sys");
    ~InstallationCommands();

    InstallationCommands(const InstallationCommands&) = delete;
    InstallationCommands& operator=(const InstallationCommands&) = delete;

    // Opens the log for appending, readable by root only.
    void openLog();
    void log(std::string_view text);
    // The log so far, into the installed system's /var/log/installer.
    bool copyLogToTarget();

    // The program with its arguments, its input on stdin; every line it writes to stdout or stderr is
    // logged and passed to `line`. True only for exit status 0.
    bool exec(const std::vector<std::string>& command, const std::string& input = {},
              const std::function<void(std::string_view line)>& line = {}, std::string* output = nullptr);
    // exec() with the open file `file` as the command's descriptor 3, which
    // the command is given as kInheritedFile. It reopens that very file, so
    // a path that comes to name another one meanwhile does not matter.
    bool execWithFile(const std::vector<std::string>& command, int file,
                      const std::function<void(std::string_view line)>& line = {});
    static constexpr char kInheritedFile[] = "/proc/self/fd/3";
    // The command run inside the target.
    bool chroot(std::vector<std::string> command, const std::string& input = {}, std::string* output = nullptr);
    // A command run inside the target whose exit statuses each mean
    // something to the caller: the status it exited with, or empty, with the
    // reason as the error, when it could not be run or did not exit.
    std::optional<int> chrootExitStatus(std::vector<std::string> command, std::string* output);
    // `path` is one of inTarget(); the error names it as the installed system
    // sees it.
    bool writeFile(const std::string& path, const std::string& contents, unsigned mode = 0644);
    // Empty when the device has no file system UUID.
    std::string uuidOf(const std::string& device);

    const std::string& target() const { return m_target; }
    std::string inTarget(const std::string& path) const { return m_target + path; }

    // Keeps the message as the error; false, for returning.
    bool fail(std::string message);
    const std::string& error() const { return m_error; }
    void clearError() { m_error.clear(); }

private:
    // exec() with exit statuses up to `highestSuccess` counted as success,
    // unless it is -1 `file` as the command's descriptor 3, and the exit
    // status, when the command exited, in `exitStatus`.
    bool run(const std::vector<std::string>& command, const std::string& input,
             const std::function<void(std::string_view line)>& line, std::string* output, int highestSuccess,
             int file = -1, int* exitStatus = nullptr);

    std::string m_target;
    std::string m_logPath;
    std::string m_disk;
    uint64_t m_diskSequence = 0;
    std::string m_sys;
    std::string m_error;
    std::FILE* m_log = nullptr;
};
