// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Hosting/ProcessIdentity.h"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

namespace tilanux::shell {

namespace {

std::string procPath(int64_t pid, const char *entry)
{
    return "/proc/" + std::to_string(pid) + "/" + entry;
}

} // namespace

std::optional<uint64_t> processStartTime(int64_t pid)
{
    if (pid <= 0)
        return std::nullopt;
    std::ifstream file(procPath(pid, "stat"));
    const std::string stat((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    // The command name before the fields may hold spaces and parentheses.
    const size_t name = stat.rfind(')');
    if (name == std::string::npos)
        return std::nullopt;
    std::istringstream fields(stat.substr(name + 1));
    std::string field;
    // Fields 3 to 21 come first.
    for (int index = 3; index <= 22; ++index) {
        if (!(fields >> field))
            return std::nullopt;
    }
    uint64_t ticks = 0;
    const auto [end, error] = std::from_chars(field.data(), field.data() + field.size(), ticks);
    if (error != std::errc() || end != field.data() + field.size())
        return std::nullopt;
    return ticks;
}

bool runsExecutable(int64_t pid, const char *executable)
{
    if (pid <= 0 || !executable)
        return false;
    std::error_code error;
    return std::filesystem::equivalent(procPath(pid, "exe"), executable, error);
}

std::optional<ProcessIdentity> ProcessIdentity::pin(int64_t pid, const char *executable)
{
    if (pid <= 0 || pid > int64_t(UINT32_MAX))
        return std::nullopt;
    const std::optional<uint64_t> startTime = processStartTime(pid);
    if (!startTime || !runsExecutable(pid, executable) || processStartTime(pid) != startTime)
        return std::nullopt;
    return ProcessIdentity {uint32_t(pid), *startTime};
}

bool ProcessIdentity::isRunning() const
{
    return pid != 0 && processStartTime(pid) == startTime;
}

bool ProcessIdentity::matches(int64_t candidate) const
{
    return candidate == int64_t(pid) && isRunning();
}

} // namespace tilanux::shell
