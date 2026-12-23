// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ProcReader.h"
#include "FileUtil.h"
#include "ProcessInfo.h"
#include "SystemInfo.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <limits>
#include <charconv>
#include <dirent.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

namespace tilanux::resources {

static bool parseInt(std::string_view text, int* value)
{
    int64_t number = 0;
    if (!parseNumber(text, &number) || number < INT_MIN || number > INT_MAX)
        return false;
    *value = int(number);
    return true;
}

static int toInt(std::string_view text)
{
    int value = 0;
    return parseInt(text, &value) ? value : 0;
}

static std::string_view field(const std::vector<std::string_view>& fields, size_t index)
{
    return index < fields.size() ? fields[index] : std::string_view();
}

ProcReader::ProcReader(std::string procRoot, std::string sysRoot)
    : m_procRoot(std::move(procRoot))
    , m_sysRoot(sysRoot)
    , m_networks(m_procRoot, sysRoot)
    , m_disks(m_procRoot, sysRoot)
    , m_gpus(m_procRoot, sysRoot)
{
    m_uid = getuid();
    const long pageSize = sysconf(_SC_PAGESIZE);
    if (pageSize > 0)
        m_pageSize = pageSize;
}

CpuCounters ProcReader::parseCpu(std::string_view line)
{
    const auto values = splitFields(line);
    CpuCounters result;
    if (values.size() < 5 || !values[0].starts_with("cpu"))
        return result;

    // Guest counters are already included in user and nice time.
    for (size_t i = 1; i < std::min<size_t>(values.size(), 9); ++i)
        result.total += toUnsigned(values[i]);
    result.user = toUnsigned(values[1]) + toUnsigned(values[2]);
    result.system = toUnsigned(values[3]) + toUnsigned(field(values, 6)) + toUnsigned(field(values, 7));
    result.idle = toUnsigned(values[4]);
    if (values.size() > 5)
        result.idle += toUnsigned(values[5]);
    return result;
}

double ProcReader::cpuUsage(const CpuCounters& current, const CpuCounters& previous)
{
    const uint64_t total = counterDelta(current.total, previous.total);
    const uint64_t idle = counterDelta(current.idle, previous.idle);
    return total > 0 ? 100.0 * (total - std::min(idle, total)) / total : 0;
}

MemoryMetrics ProcReader::parseMemory(std::string_view contents)
{
    std::unordered_map<std::string, uint64_t> values;
    for (const std::string_view line : split(contents, '\n')) {
        const auto parts = splitFields(line);
        if (parts.size() >= 2)
            values[std::string(parts[0].substr(0, parts[0].size() - 1))] = toUnsigned(parts[1]) * 1024;
    }
    const auto value = [&values](const std::string& key, uint64_t fallback = 0) {
        const auto it = values.find(key);
        return it == values.end() ? fallback : it->second;
    };

    MemoryMetrics memory;
    memory.total = value("MemTotal");
    memory.cache = value("Cached") + value("SReclaimable");
    const uint64_t fallback = value("MemFree") + value("Buffers") + memory.cache
                              - std::min(memory.cache, value("Shmem"));
    memory.available = std::min(memory.total, value("MemAvailable", fallback));
    memory.used = memory.total - memory.available;
    memory.percent = memory.total > 0 ? 100.0 * (memory.total - memory.available) / memory.total : 0;
    memory.swapTotal = value("SwapTotal");
    memory.swapUsed = memory.swapTotal - std::min(memory.swapTotal, value("SwapFree"));
    memory.swapPercent = memory.swapTotal > 0 ? 100.0 * memory.swapUsed / memory.swapTotal : 0;
    return memory;
}

bool ProcReader::parseProcess(std::string_view contents, ProcessRecord* process, int64_t pageSize)
{
    const size_t opening = contents.find('(');
    const size_t closing = contents.rfind(')');
    if (opening == std::string_view::npos || opening < 1 || closing == std::string_view::npos
        || closing <= opening)
        return false;

    const auto values = splitFields(contents.substr(closing + 1));
    if (values.size() < 22)
        return false;

    const bool validPid = parseInt(trimmed(contents.substr(0, opening)), &process->pid);
    if (!validPid)
        process->pid = 0;
    process->name = validUtf8(contents.substr(opening + 1, closing - opening - 1));
    process->state = std::string(values[0]);
    process->parentPid = toInt(values[1]);
    uint64_t flags = 0;
    process->kernelThread = parseNumber(values[6], &flags) && flags <= UINT_MAX
                            && (flags & 0x00200000); // PF_KTHREAD
    process->cpuTicks = toUnsigned(values[11]) + toUnsigned(values[12]);
    process->nice = toInt(values[16]);
    process->threads = toInt(values[17]);
    const bool validStart = parseNumber(values[19], &process->startTicks);
    if (!validStart)
        process->startTicks = 0;
    process->rss = uint64_t(std::max<int64_t>(0, toSigned(values[21]))) * pageSize;
    return validPid && validStart && process->pid > 0;
}

bool ProcReader::parseUid(std::string_view status, uint32_t* uid)
{
    for (const std::string_view line : split(status, '\n')) {
        if (!line.starts_with("Uid:"))
            continue;
        // Real, effective, saved and filesystem IDs; ownership follows the effective one.
        uint64_t value = 0;
        if (!parseNumber(field(splitFields(line), 2), &value) || value > UINT_MAX)
            return false;
        *uid = uint32_t(value);
        return true;
    }
    return false;
}

std::string ProcReader::commandArguments(std::string_view commandLine, const std::string& executable)
{
    // Chromium rewrites its title as a single argument joined by spaces.
    const std::string prefix = executable + ' ';
    const size_t firstNull = commandLine.find('\0');
    const bool single = commandLine.empty() ? true : firstNull == commandLine.size() - 1;
    if (executable.empty() || !single || !commandLine.starts_with(prefix))
        return std::string(commandLine);

    std::string arguments(commandLine);
    std::replace(arguments.begin(), arguments.end(), ' ', '\0');
    return arguments;
}

std::string ProcReader::helperType(std::string_view commandLine)
{
    // Chromium starts its helpers from the browser's own binary with --type=
    // first, so every helper would otherwise carry the browser's name.
    const auto arguments = split(commandLine, '\0');
    const std::string_view first = field(arguments, 1);
    if (!first.starts_with("--type="))
        return {};

    const std::string_view type = first.substr(7);
    for (const std::string_view argument : arguments) {
        if (type == "renderer" && argument == "--extension-process")
            return "extension";
        if (type == "utility" && argument.starts_with("--utility-sub-type="))
            return validUtf8(argument.substr(19));
    }
    return validUtf8(type);
}

static int hexValue(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

std::string ProcReader::scopeApplication(std::string_view cgroup)
{
    std::string_view path;
    for (const std::string_view line : split(cgroup, '\n')) {
        if (line.starts_with("0::"))
            path = line.substr(3);
    }

    // Launchers name units app[-<launcher>]-<id>-<random>.scope or
    // app[-<launcher>]-<id>[@<random>].service, with '-' in the id escaped.
    const size_t slash = path.rfind('/');
    const std::string_view unit = slash == std::string_view::npos ? path : path.substr(slash + 1);
    if (!unit.starts_with("app-"))
        return {};
    std::string_view id;
    if (unit.ends_with(".scope")) {
        const auto parts = split(unit.substr(0, unit.size() - 6), '-');
        if (parts.size() < 3)
            return {};
        id = parts[parts.size() - 2];
    } else if (unit.ends_with(".service")) {
        const auto parts = split(unit.substr(0, unit.size() - 8), '-');
        if (parts.size() < 2)
            return {};
        id = parts.back();
        const size_t instance = id.find('@');
        if (instance != std::string_view::npos)
            id = id.substr(0, instance);
    } else {
        return {};
    }

    std::string unescaped;
    for (size_t i = 0; i < id.size(); ++i) {
        if (id[i] == '\\' && i + 3 < id.size() && id[i + 1] == 'x' && hexValue(id[i + 2]) >= 0
            && hexValue(id[i + 3]) >= 0) {
            unescaped += char(hexValue(id[i + 2]) * 16 + hexValue(id[i + 3]));
            i += 3;
        } else {
            unescaped += id[i];
        }
    }
    return validUtf8(unescaped);
}

bool ProcReader::parsePss(std::string_view rollup, uint64_t* pss)
{
    for (const std::string_view line : split(rollup, '\n')) {
        if (!line.starts_with("Pss:"))
            continue;
        uint64_t value = 0;
        const bool valid = parseNumber(field(splitFields(line), 1), &value);
        *pss = valid ? value * 1024 : 0;
        return valid;
    }
    return false;
}

std::string ProcReader::cgroupUnit(std::string_view cgroup)
{
    for (const std::string_view line : split(cgroup, '\n')) {
        if (!line.starts_with("0::"))
            continue;
        const std::string_view path = line.substr(3);
        const size_t slash = path.rfind('/');
        return validUtf8(slash == std::string_view::npos ? path : path.substr(slash + 1));
    }
    return {};
}

int64_t ProcReader::bootTime(std::string_view stat)
{
    for (const std::string_view line : split(stat, '\n')) {
        if (!line.starts_with("btime "))
            continue;
        int64_t seconds = 0;
        return parseNumber(field(splitFields(line), 1), &seconds) ? seconds : 0;
    }
    return 0;
}

ProcessExtras ProcReader::readExtras(const std::string& procRoot, int pid, uint64_t startTicks)
{
    const std::string path = procRoot + '/' + std::to_string(pid);
    ProcessExtras extras;
    if (DirectoryHandle directory{opendir((path + "/fd").c_str())}) {
        extras.openFiles = 0;
        while (const dirent* entry = readdir(directory.get())) {
            if (entry->d_name[0] != '.')
                ++extras.openFiles;
        }
    }
    extras.unit = cgroupUnit(readFile(path + "/cgroup"));

    ProcessRecord verified;
    if (!parseProcess(readFile(path + "/stat"), &verified, 1) || verified.startTicks != startTicks)
        return {};
    return extras;
}

void ProcReader::readIdentity(const std::string& path, ProcessRecord* process) const
{
    process->executable = validUtf8(symLinkTarget(path + "/exe"));
    std::string executable = process->executable;
    if (executable.ends_with(" (deleted)") && !fileExists(executable))
        executable.resize(executable.size() - 10);

    const std::string commandLine = readFile(path + "/cmdline");
    const std::string arguments = commandArguments(commandLine, executable);
    process->program = commandLine.empty() ? executable : validUtf8(system::parseCommand(arguments).program);
    process->helperType = helperType(arguments);
    std::string command = commandLine;
    std::replace(command.begin(), command.end(), '\0', ' ');
    process->command = validUtf8(trimmed(command));

    const std::string executableName = fileName(executable);
    process->displayName = executableName.empty() ? process->name : executableName;
    process->iconName = "application-x-executable";
}

std::string ProcReader::userName(uint32_t uid)
{
    auto it = m_users.find(uid);
    if (it == m_users.end()) {
        std::vector<char> buffer(16384);
        passwd entry;
        passwd* result = nullptr;
        const int error = getpwuid_r(uid, &entry, buffer.data(), buffer.size(), &result);
        it = m_users.emplace(uid, error == 0 && result ? validUtf8(entry.pw_name) : std::to_string(uid)).first;
    }
    return it->second;
}

Snapshot ProcReader::sample()
{
    Snapshot snapshot;
    const std::string stat = readFile(m_procRoot + "/stat");
    const std::string memory = readFile(m_procRoot + "/meminfo");
    if (!stat.starts_with("cpu ") || memory.empty()) {
        m_hasPreviousSample = false;
        return snapshot;
    }

    snapshot.sampledAt = std::chrono::steady_clock::now();
    const auto now = std::chrono::duration_cast<std::chrono::nanoseconds>(snapshot.sampledAt - m_clock).count();
    const double elapsed = m_hasPreviousSample ? (now - m_previousTime) / 1e9 : 0;
    Metrics& metrics = snapshot.metrics;
    metrics.bootTime = bootTime(stat);
    metrics.memory = parseMemory(memory);
    if (metrics.memory.total == 0) {
        m_hasPreviousSample = false;
        return snapshot;
    }
    const std::string pressure = readFile(m_procRoot + "/pressure/memory");
    for (auto line : split(pressure, '\n')) {
        if (!line.starts_with("some "))
            continue;
        for (auto part : splitFields(line)) {
            if (!part.starts_with("avg10="))
                continue;
            double value = 0;
            const char* end = part.data() + part.size();
            const auto result = std::from_chars(part.data() + 6, end, value);
            if (result.ec == std::errc{} && result.ptr == end && value >= 0 && value <= 100)
                metrics.memory.stallPercent = value;
        }
    }
    const auto supplies = m_sysRoot + "/class/power_supply";
    for (const auto& name : directoryEntries(supplies)) {
        const auto path = supplies + '/' + name + '/';
        if (trimmed(readFile(path + "type")) != "Battery" || trimmed(readFile(path + "present")) == "0")
            continue;
        Metrics::Battery battery{name, std::string(trimmed(readFile(path + "status"))), std::nullopt};
        int64_t microwatts = 0;
        if (parseNumber(trimmed(readFile(path + "power_now")), &microwatts))
            battery.watts = double(microwatts) / 1e6;
        metrics.batteries.push_back(std::move(battery));
    }
    std::unordered_map<std::string, CpuCounters> cpus;
    for (const std::string_view line : split(stat, '\n')) {
        if (!line.starts_with("cpu"))
            continue;
        const std::string name(splitFields(line).front());
        const CpuCounters counters = parseCpu(line);
        cpus[name] = counters;
        const auto previous = m_previousCpu.find(name);
        // A new core or a counter reset has no usable interval.
        const bool measured = m_hasPreviousSample && previous != m_previousCpu.end()
            && counters.total > previous->second.total && counters.idle >= previous->second.idle
            && counters.user >= previous->second.user && counters.system >= previous->second.system
            && counters.idle - previous->second.idle <= counters.total - previous->second.total;
        const double usage = measured ? cpuUsage(counters, previous->second)
                                      : std::numeric_limits<double>::quiet_NaN();
        if (name == "cpu")
            metrics.cpuPercent = usage;
        else
            metrics.cores.push_back({toInt(std::string_view(name).substr(3)), usage});
    }
    if (!m_cpuName)
        m_cpuName = validUtf8(system::processorInfo(m_procRoot).model);
    metrics.cpuName = *m_cpuName;

    const auto counter = [](const std::unordered_map<std::string, CpuCounters>& counters) {
        const auto it = counters.find("cpu");
        return it == counters.end() ? uint64_t(0) : it->second.total;
    };
    const uint64_t totalDelta = counterDelta(counter(cpus), counter(m_previousCpu));
    const bool sameProcessors = cpus.size() == m_previousCpu.size() && !metrics.cores.empty()
                                && std::all_of(cpus.begin(), cpus.end(), [this](const auto& cpu) {
                                       return m_previousCpu.contains(cpu.first);
                                   });
    if (totalDelta && std::isfinite(metrics.cpuPercent)) {
        const auto& current = cpus.at("cpu");
        const auto& previous = m_previousCpu.at("cpu");
        metrics.userPercent = 100.0 * counterDelta(current.user, previous.user) / totalDelta;
        metrics.systemPercent = 100.0 * counterDelta(current.system, previous.system) / totalDelta;
    } else {
        metrics.userPercent = metrics.systemPercent = std::numeric_limits<double>::quiet_NaN();
    }
    std::unordered_map<int, ProcessRecord> processes;
    for (const std::string& directory : directoryEntries(m_procRoot)) {
        int number = 0;
        if (!parseInt(directory, &number))
            continue;

        const std::string path = m_procRoot + '/' + directory;
        ProcessRecord process;
        if (!parseProcess(readFile(path + "/stat"), &process, m_pageSize))
            continue;

        // A non-dumpable process's directory belongs to root, so status has to
        // name the owner of a root-owned one. It is costly to generate.
        struct stat info;
        process.uid = ::stat(path.c_str(), &info) == 0 ? info.st_uid : uint32_t(-2);
        if (process.uid == 0 && !process.kernelThread
            && !parseUid(readFile(path + "/status"), &process.uid))
            continue;
        process.user = userName(process.uid);

        const std::string io = readFile(path + "/io");
        bool hasRead = false;
        bool hasWrite = false;
        for (const std::string_view line : split(io, '\n')) {
            const auto values = splitFields(line);
            if (values.size() < 2)
                continue;
            if (values[0] == "read_bytes:") {
                hasRead = parseNumber(values[1], &process.readBytes);
            } else if (values[0] == "write_bytes:") {
                hasWrite = parseNumber(values[1], &process.writeBytes);
            }
        }
        process.ioAvailable = hasRead && hasWrite;

        // Identity is read once per program. A second stat read proves the
        // files above did not come from a process that reused the PID.
        const auto known = m_previousProcesses.find(process.pid);
        const ProcessRecord* previous = known != m_previousProcesses.end() ? &known->second : nullptr;
        const bool sameProcess = previous && previous->pid == process.pid
                                 && previous->startTicks == process.startTicks;
        // An exec keeps the PID and start time; the name it changes tells the new program.
        if (sameProcess && previous->name == process.name && previous->uid == process.uid) {
            process.executable = previous->executable;
            process.program = previous->program;
            process.command = previous->command;
            process.helperType = previous->helperType;
            process.displayName = previous->displayName;
            process.iconName = previous->iconName;
            process.scopeId = previous->scopeId;
            process.pss = previous->pss;
            process.pssTime = previous->pssTime;
            process.pssAvailable = previous->pssAvailable;
            // The launcher moves a new process into its scope after starting
            // it, so the first read can predate that; the second one settles.
            process.scopeSettled = true;
            if (!previous->scopeSettled && process.uid == m_uid && !process.kernelThread)
                process.scopeId = scopeApplication(readFile(path + "/cgroup"));
        } else {
            readIdentity(path, &process);
            if (process.uid == m_uid && !process.kernelThread)
                process.scopeId = scopeApplication(readFile(path + "/cgroup"));
            ProcessRecord verified;
            if (!parseProcess(readFile(path + "/stat"), &verified, m_pageSize)
                || verified.startTicks != process.startTicks)
                continue;
        }
        if (sameProcess && m_hasPreviousSample) {
            // The aggregate advances by one tick per online CPU per clock tick.
            if (totalDelta && sameProcessors && std::isfinite(metrics.cpuPercent) && process.cpuTicks >= previous->cpuTicks) {
                const auto ticks = counterDelta(process.cpuTicks, previous->cpuTicks);
                process.cpu = 100.0 * metrics.cores.size() * ticks / totalDelta;
                process.cpuAvailable = true;
            }
            if (previous->ioAvailable && process.ioAvailable && elapsed > 0
                && process.readBytes >= previous->readBytes && process.writeBytes >= previous->writeBytes) {
                process.ratesAvailable = true;
                process.readRate = byteRate(process.readBytes, previous->readBytes, elapsed);
                process.writeRate = byteRate(process.writeBytes, previous->writeBytes, elapsed);
            }
        }
        metrics.threadCount += process.threads;
        processes[process.pid] = process;
        snapshot.processes.push_back(std::move(process));
    }
    std::sort(snapshot.processes.begin(), snapshot.processes.end(),
              [](const auto& left, const auto& right) { return left.pid < right.pid; });
    metrics.processCount = int(snapshot.processes.size());

    // PSS counts shared pages once across processes. Only the user's own
    // processes can be read, and the kernel walks every page table to report
    // it, so it is refreshed every few seconds rather than on every sample.
    for (ProcessRecord& process : snapshot.processes) {
        if (process.uid != m_uid || process.kernelThread) {
            process.pssAvailable = false;
            continue;
        }
        if (process.pssTime == 0 || now - process.pssTime >= 5'000'000'000) {
            const auto path = m_procRoot + '/' + std::to_string(process.pid);
            ProcessRecord verified;
            process.pssAvailable = parsePss(readFile(path + "/smaps_rollup"), &process.pss)
                                   && parseProcess(readFile(path + "/stat"), &verified, m_pageSize)
                                   && verified.startTicks == process.startTicks;
            if (!process.pssAvailable)
                process.pss = 0;
            process.pssTime = now;
            ProcessRecord& retained = processes[process.pid];
            retained.pss = process.pss;
            retained.pssTime = process.pssTime;
            retained.pssAvailable = process.pssAvailable;
        }
    }

    m_networks.sample(&metrics, elapsed);
    m_disks.sample(&metrics, elapsed);
    m_gpus.sample(&metrics, snapshot.processes, elapsed);

    m_previousCpu = std::move(cpus);
    m_previousProcesses = std::move(processes);
    m_previousTime = now;
    snapshot.status = m_hasPreviousSample ? Snapshot::Status::Ready : Snapshot::Status::Baseline;
    m_hasPreviousSample = true;
    return snapshot;
}

} // namespace tilanux::resources
