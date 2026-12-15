// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "tilanux/system/processrecord.h"
#include "base/signal.h"

#include <cstdint>
#include <string_view>
#include <string>
#include <vector>

enum class ProcessColumn { Name, Cpu, CpuTime, Threads, User, Pid, Rss, Pss, Read, Write, BytesRead, BytesWritten };

std::string_view columnKey(ProcessColumn column);

// The processes of one sample in PID order, and the rows shown of them:
// filtered by owner and search text, sorted by a column.
class ProcessList
{
public:
    ProcessList();

    // Takes processes sorted by PID.
    void apply(std::vector<tilanux::resources::ProcessRecord> processes);
    const tilanux::resources::ProcessRecord* find(int pid) const;
    const std::vector<tilanux::resources::ProcessRecord>& processes() const { return m_processes; }

    const std::string& search() const { return m_search; }
    void setSearch(std::string search);
    bool allUsers() const { return m_allUsers; }
    void setAllUsers(bool allUsers);
    const std::string& sortColumn() const { return m_sortColumn; }
    bool ascending() const { return m_ascending; }
    // A column sorts names and PIDs up and the rest down; again, the other way.
    void sortBy(const std::string& column);
    void setSorting(const std::string& column, bool ascending);

    size_t count() const { return m_rows.size(); }
    // Null past the end.
    const tilanux::resources::ProcessRecord* at(size_t row) const;
    // -1 when the process is not shown.
    int indexOf(int pid) const;

    // A process's own program, as named among an application's processes.
    static std::string programName(const tilanux::resources::ProcessRecord& process);

    // After the rows or their data changed.
    tilanux::base::Signal<> changed;
    tilanux::base::Signal<> sortingChanged;

private:
    bool accepts(const tilanux::resources::ProcessRecord& process) const;
    bool lessThan(const tilanux::resources::ProcessRecord& left, const tilanux::resources::ProcessRecord& right) const;
    void update();

    std::vector<tilanux::resources::ProcessRecord> m_processes;
    std::vector<size_t> m_rows;
    std::string m_search;
    bool m_allUsers = false;
    ProcessColumn m_column = ProcessColumn::Cpu;
    std::string m_sortColumn = "cpu";
    bool m_ascending = false;
    uint32_t m_uid;
};
