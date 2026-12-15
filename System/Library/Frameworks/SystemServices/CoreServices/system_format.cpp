// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "tilanux/system/system_format.h"
#include "base/i18n.h"

#include <cmath>
#include <cstdio>

using tilanux::i18n::format;
using tilanux::i18n::tr;
using tilanux::i18n::trNoop;

namespace tilanux::system {

std::string formatByteSize(double size)
{
    static const char* const units[] = {trNoop("B"), trNoop("KB"), trNoop("MB"), trNoop("GB"), trNoop("TB"),
                                        trNoop("PB"), trNoop("EB"), trNoop("ZB"), trNoop("YB")};
    int unit = 0;
    while (std::abs(size) >= 1024 && unit < 8) {
        size /= 1024;
        ++unit;
    }
    char number[64];
    snprintf(number, sizeof(number), "%.0f", size);
    // TRANSLATORS: a size, such as "16 GB".
    return format(tr("{value} {unit}"), {{"value", number}, {"unit", tr(units[unit])}});
}

std::string processor(const tilanux::system::ProcessorInfo& cpu)
{
    if (cpu.model.empty())
        return tr("Unknown");
    if (!cpu.logicalProcessors)
        return cpu.model;
    return format(tr("{model} x {count}"), {{"model", cpu.model}, {"count", std::to_string(cpu.logicalProcessors)}});
}

std::string storage(const std::optional<tilanux::system::StorageInfo>& root)
{
    if (!root)
        return tr("Unknown");
    return format(tr("{used} / {total}"), {{"used", formatByteSize(root->usedBytes)},
                                          {"total", formatByteSize(root->totalBytes)}});
}

} // namespace tilanux::system
