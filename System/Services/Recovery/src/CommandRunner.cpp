// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "CommandRunner.h"

#include "RecoveryConfiguration.h"

#include "base/EventLoop.h"
#include "base/Process.h"

namespace tilanux::recovery {

Outcome<CommandResult> runCommand(const std::string& program, const std::vector<std::string>& arguments,
                                  std::chrono::seconds deadline)
{
    CommandResult result;
    bool finished = false;
    base::EventLoop loop;
    // Declared after the result it reports into, so it is gone first; its
    // destructor kills and reaps a program still running.
    base::Process process(&loop);
    process.setEnvironment({"LC_ALL=C", "PATH=/usr/sbin:/usr/bin:/sbin:/bin"});
    process.onFinished = [&result, &finished](int exitCode, bool crashed) {
        result.exitCode = exitCode;
        result.crashed = crashed;
        finished = true;
    };
    if (!process.start(program, arguments))
        return Failure{"cannot start " + program};
    if (!process.waitForFinished(deadline) || !finished)
        return Failure{program + " did not finish within " + std::to_string(deadline.count())
                       + " seconds and was stopped"};
    result.output = process.standardOutput();
    result.errors = process.standardError();
    return result;
}

std::string describeCommandFailure(const std::string& name, const CommandResult& result)
{
    std::string message = result.crashed ? name + " was ended by signal " + std::to_string(result.exitCode)
                                         : name + " exited with status " + std::to_string(result.exitCode);
    // The last non-empty line of its errors is usually the reason.
    std::string_view errors = result.errors;
    while (!errors.empty() && (errors.back() == '\n' || errors.back() == '\r' || errors.back() == ' '))
        errors.remove_suffix(1);
    const auto lineStart = errors.rfind('\n');
    const std::string last = singleLine(lineStart == std::string_view::npos ? errors : errors.substr(lineStart + 1));
    if (!last.empty())
        message += ": " + last;
    return message;
}

} // namespace tilanux::recovery
