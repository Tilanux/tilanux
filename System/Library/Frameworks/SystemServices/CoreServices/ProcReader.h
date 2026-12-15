// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "DiskReader.h"
#include "GpuReader.h"
#include "Metrics.h"
#include "NetworkReader.h"
#include "ProcessRecord.h"

#include <chrono>
#include <optional>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tilanux::resources {

struct CpuCounters
{
    uint64_t total = 0;
    uint64_t idle = 0;
    uint64_t user = 0;
    uint64_t system = 0;
};

// What the details of one process read beyond its sample.
struct ProcessExtras
{
    // -1 when the descriptors cannot be listed, as another user's cannot.
    int openFiles = -1;
    // The last component of its cgroup, such as a launcher's scope.
    std::string unit;
};

struct Snapshot
{
    enum class Status { Unavailable, Baseline, Ready };
    Status status = Status::Unavailable;
    std::chrono::steady_clock::time_point sampledAt;
    Metrics metrics;
    std::vector<ProcessRecord> processes;
};

class ProcReader
{
public:
    explicit ProcReader(std::string procRoot = "/proc", std::string sysRoot = "/sys");

    Snapshot sample();
    static CpuCounters parseCpu(std::string_view line);
    static MemoryMetrics parseMemory(std::string_view contents);
    static bool parseProcess(std::string_view contents, ProcessRecord* process, int64_t pageSize);
    static bool parseUid(std::string_view status, uint32_t* uid);
    static std::string commandArguments(std::string_view commandLine, const std::string& executable);
    static std::string helperType(std::string_view commandLine);
    static std::string scopeApplication(std::string_view cgroup);
    static bool parsePss(std::string_view rollup, uint64_t* pss);
    static std::string cgroupUnit(std::string_view cgroup);
    // Seconds since the epoch, from btime; 0 when it is missing.
    static int64_t bootTime(std::string_view stat);
    // Empty when the PID no longer belongs to the process that started then.
    static ProcessExtras readExtras(const std::string& procRoot, int pid, uint64_t startTicks);
    static double cpuUsage(const CpuCounters& current, const CpuCounters& previous);

private:
    void readIdentity(const std::string& path, ProcessRecord* process) const;
    std::string userName(uint32_t uid);

    std::string m_procRoot;
    std::string m_sysRoot;
    std::chrono::steady_clock::time_point m_clock = std::chrono::steady_clock::now();
    int64_t m_previousTime = 0;
    bool m_hasPreviousSample = false;
    int64_t m_pageSize = 4096;
    uint32_t m_uid = 0;
    std::unordered_map<std::string, CpuCounters> m_previousCpu;
    std::unordered_map<int, ProcessRecord> m_previousProcesses;
    std::unordered_map<uint32_t, std::string> m_users;
    std::optional<std::string> m_cpuName;
    NetworkReader m_networks;
    DiskReader m_disks;
    GpuReader m_gpus;
};

} // namespace tilanux::resources
