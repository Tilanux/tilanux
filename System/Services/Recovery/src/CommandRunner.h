// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <chrono>
#include <string>
#include <vector>

namespace tilanux::recovery {

// How a finished program ended and what it wrote.
struct CommandResult
{
    int exitCode = -1;    // the exit status, or the signal number when crashed
    bool crashed = false; // ended by a signal
    std::string output;
    std::string errors;

    bool succeeded() const { return !crashed && exitCode == 0; }
};

// Runs `program` (an absolute path) with `arguments` to its end and
// collects its output. It runs in the C locale with a fixed system PATH and
// nothing else of this process's environment, so its output is the
// untranslated text the parsers expect and a caller's environment cannot
// redirect it. Its standard input is empty and closed. The deadline only
// detects a program that hangs: the program is then killed and the run is
// a failure. A program that cannot be started is a failure. A program that
// ran is reported as it ended; the caller judges its exit status.
Outcome<CommandResult> runCommand(const std::string& program, const std::vector<std::string>& arguments,
                                  std::chrono::seconds deadline);

// "<name> exited with status N" or "<name> was ended by signal N", with the
// last line it wrote to its error output, for a failure message.
std::string describeCommandFailure(const std::string& name, const CommandResult& result);

} // namespace tilanux::recovery
