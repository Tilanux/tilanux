// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "processlist.h"

#include "tilanux/system/fileutil.h"
#include "tilanux/system/procreader.h"
#include "textutil.h"

#include "base/i18n.h"
#include "base/locale.h"

#include <algorithm>
#include <array>
#include <unistd.h>

using namespace tilanux::resources;

ProcessList::ProcessList()
    : m_uid(getuid())
{
}

void ProcessList::apply(std::vector<ProcessRecord> processes)
{
    m_processes = std::move(processes);
    update();
}

const ProcessRecord* ProcessList::find(int pid) const
{
    const auto position = std::lower_bound(m_processes.cbegin(), m_processes.cend(), pid,
                                           [](const ProcessRecord& process, int value) { return process.pid < value; });
    return position != m_processes.cend() && position->pid == pid ? &*position : nullptr;
}

void ProcessList::setSearch(std::string search)
{
    if (m_search == search)
        return;
    m_search = std::move(search);
    update();
}

void ProcessList::setAllUsers(bool allUsers)
{
    if (m_allUsers == allUsers)
        return;
    m_allUsers = allUsers;
    update();
}

static constexpr std::array<std::string_view, 12> columnKeys{
    "name", "cpu", "time", "threads", "user", "pid", "rss", "pss", "read", "write", "bytesRead", "bytesWritten"
};

std::string_view columnKey(ProcessColumn column)
{
    return columnKeys[size_t(column)];
}

void ProcessList::sortBy(const std::string& column)
{
    setSorting(column, m_sortColumn == column ? !m_ascending : column == "name" || column == "pid" || column == "user");
}

void ProcessList::setSorting(const std::string& column, bool ascending)
{
    // The previous Memory column preferred PSS and fell back to RSS.
    const auto key = column == "memory" ? std::string_view("rss") : std::string_view(column);
    const auto found = std::find(columnKeys.begin(), columnKeys.end(), key);
    if (found == columnKeys.end())
        return;
    m_column = ProcessColumn(found - columnKeys.begin());
    m_ascending = ascending;
    m_sortColumn = column;
    update();
    sortingChanged();
}

const ProcessRecord* ProcessList::at(size_t row) const
{
    return row < m_rows.size() ? &m_processes[m_rows[row]] : nullptr;
}

int ProcessList::indexOf(int pid) const
{
    for (size_t row = 0; row < m_rows.size(); ++row) {
        if (m_processes[m_rows[row]].pid == pid)
            return int(row);
    }
    return -1;
}

std::string ProcessList::programName(const ProcessRecord& process)
{
    // The kernel cuts a process name to 15 bytes; the program or script it
    // runs names it in full. A login shell's "-bash" names nothing.
    std::string executable = process.executable;
    if (executable.ends_with(" (deleted)"))
        executable.resize(executable.size() - 10);
    std::string name = process.name;
    for (const std::string& path : {process.program, executable}) {
        const std::string candidate = fileName(path);
        if (!candidate.empty() && !candidate.starts_with('-')) {
            name = candidate;
            break;
        }
    }

    if (process.helperType.empty())
        return name;
    return tilanux::i18n::format(tilanux::i18n::tr("{name} ({helper})"),
                                  {{"name", name}, {"helper", textutil::helperName(process.helperType)}});
}

static bool matches(const ProcessRecord& process, const std::string& query)
{
    return textutil::containsIgnoringCase(process.name, query)
           || textutil::containsIgnoringCase(process.displayName, query)
           || textutil::containsIgnoringCase(process.command, query)
           || textutil::containsIgnoringCase(process.user, query)
           || std::to_string(process.pid).find(query) != std::string::npos;
}

bool ProcessList::accepts(const ProcessRecord& process) const
{
    if (!m_allUsers && process.uid != m_uid)
        return false;

    const std::string query = textutil::trimmed(m_search);
    if (query.empty())
        return true;
    return matches(process, query)
           || std::any_of(process.members.cbegin(), process.members.cend(),
                          [&query](const ProcessRecord& member) { return matches(member, query); });
}

bool ProcessList::lessThan(const ProcessRecord& left, const ProcessRecord& right) const
{
    const auto compare = [&](const auto& a, const auto& b) {
        return a == b ? left.pid < right.pid : a < b;
    };
    switch (m_column) {
    case ProcessColumn::Name:
    case ProcessColumn::User: {
        const auto& a = m_column == ProcessColumn::Name ? left.displayName : left.user;
        const auto& b = m_column == ProcessColumn::Name ? right.displayName : right.user;
        const auto order = tilanux::base::Locale::system().compare(a, b);
        return order == 0 ? left.pid < right.pid : order < 0;
    }
    case ProcessColumn::Pid: return left.pid < right.pid;
    case ProcessColumn::Threads: return compare(left.threads, right.threads);
    case ProcessColumn::Cpu: return compare(left.cpu, right.cpu);
    case ProcessColumn::CpuTime: return compare(left.cpuTicks, right.cpuTicks);
    case ProcessColumn::Rss: return compare(left.rss, right.rss);
    case ProcessColumn::Pss: return compare(left.pss, right.pss);
    case ProcessColumn::Read: return compare(left.readRate, right.readRate);
    case ProcessColumn::Write: return compare(left.writeRate, right.writeRate);
    case ProcessColumn::BytesRead: return compare(left.readBytes, right.readBytes);
    case ProcessColumn::BytesWritten: return compare(left.writeBytes, right.writeBytes);
    }
    return false;
}

void ProcessList::update()
{
    m_rows.clear();
    for (size_t index = 0; index < m_processes.size(); ++index) {
        if (accepts(m_processes[index]))
            m_rows.push_back(index);
    }
    const auto available = [this](const ProcessRecord& process) {
        switch (m_column) {
        case ProcessColumn::Cpu: return process.cpuAvailable;
        case ProcessColumn::Pss: return process.pssAvailable;
        case ProcessColumn::Read:
        case ProcessColumn::Write: return process.ratesAvailable;
        case ProcessColumn::BytesRead:
        case ProcessColumn::BytesWritten: return process.ioAvailable;
        default: return true;
        }
    };
    std::stable_sort(m_rows.begin(), m_rows.end(), [this](size_t left, size_t right) {
        const bool leftKnown = available(m_processes[left]);
        const bool rightKnown = available(m_processes[right]);
        if (leftKnown != rightKnown)
            return leftKnown;
        if (!leftKnown)
            return m_processes[left].pid < m_processes[right].pid;
        return m_ascending ? lessThan(m_processes[left], m_processes[right])
                           : lessThan(m_processes[right], m_processes[left]);
    });
    changed();
}
