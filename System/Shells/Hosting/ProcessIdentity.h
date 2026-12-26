// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_HOSTING_PROCESS_IDENTITY_H_
#define TILANUX_SHELL_HOSTING_PROCESS_IDENTITY_H_

#include <cstdint>
#include <optional>

namespace tilanux::shell {

// Field 22 of /proc/<pid>/stat: the clock ticks after boot the process
// started at, unique to one process of a PID. None when it cannot be read.
std::optional<uint64_t> processStartTime(int64_t pid);

// Whether /proc/<pid>/exe is `executable`.
bool runsExecutable(int64_t pid, const char *executable);

// A process told apart from any later one with the same PID by its start
// time, as the kernel reports both. Identity comes from the process's kernel
// credentials and /proc, never from an app id, a title or a bus name.
struct ProcessIdentity {
    uint32_t pid = 0;
    uint64_t startTime = 0;

    // `pid` while it runs `executable`. The start time is read before and
    // after the executable, so a PID reused in between is not pinned.
    static std::optional<ProcessIdentity> pin(int64_t pid, const char *executable);

    // The pinned process still runs: its PID has the start time pinned.
    bool isRunning() const;
    // `pid` is the pinned process, still running.
    bool matches(int64_t pid) const;

    bool operator==(const ProcessIdentity &) const = default;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_HOSTING_PROCESS_IDENTITY_H_
