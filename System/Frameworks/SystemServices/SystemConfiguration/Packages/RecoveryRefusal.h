// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <sys/types.h>

namespace tilanux::packagekit {

// Recovery protection (tilanux-recovery) snapshots the system before APT
// changes packages and refuses a change it cannot protect; its APT hook
// then exits unsuccessfully and APT stops before dpkg runs. It records
// each decision in a world-readable status file. This is the client's
// side of that file; tilanux-recovery's RecoveryStatus.h owns its format:
//   {"state": "enabled" | "unavailable" | "disabled" | "unknown",
//    "decision": "<word>", "reason": "<one line>",
//    "timestamp": "YYYY-MM-DDTHH:MM:SSZ", ["snapshots": [...]]}
inline constexpr char kRecoveryStatusPath[] = "/run/tilanux-recovery/status.json";
// tilanux-recovery never writes a larger file.
inline constexpr std::size_t kMaximumRecoveryStatusBytes = 1024 * 1024;

// PK_ERROR_ENUM_TRANSACTION_ERROR (packagekit 1.3.1's pk-enum.h): what
// PackageKit's APT backend reports when the process that ran APT's package
// manager exited unsuccessfully without a dpkg error of its own
// (AptJob::installPackages in backends/apt/apt-job.cpp), as it does when
// a DPkg::Pre-Install-Pkgs hook stopped the transaction.
inline constexpr uint32_t kErrorTransactionError = 16;

// A package change the recovery hook refused, as the file records it.
struct RecoveryRefusal
{
    // Complete sentences on one line, in the hook's words.
    std::string reason;
    // To the second.
    std::chrono::system_clock::time_point time;
};

// The refusal a status text records. None unless the text is a well-formed
// record (an object with the members above and no other, each of its type
// and form) whose decision is "refused". The text is untrusted input.
std::optional<RecoveryRefusal> parseRecoveryRefusal(std::string_view text);

// The status file and the owner it must have: root, which tilanux-recovery
// runs as, on the system.
struct RecoveryStatusFile
{
    std::string path = kRecoveryStatusPath;
    uid_t owner = 0;

    // The refusal the file records. None when there is no file, or when it
    // is a symbolic link, not a regular file, owned by anyone but `owner`,
    // writable by anyone else, larger than kMaximumRecoveryStatusBytes or
    // not a refusal. It reads one small file in /run, synchronously.
    std::optional<RecoveryRefusal> readRefusal() const;

    // The recorded reason when the recovery hook refused the transaction
    // that started at `started` and failed with PackageKit's error
    // `errorCode`: the error must be kErrorTransactionError and the record
    // a refusal made no earlier than the second the transaction started.
    // APT runs one transaction's hook at a time under its lock, and the
    // hook records every decision it reaches on a protected system, so a
    // later transaction's hook would have replaced an earlier refusal.
    std::optional<std::string> refusalOf(uint32_t errorCode, std::chrono::system_clock::time_point started) const;
};

} // namespace tilanux::packagekit
