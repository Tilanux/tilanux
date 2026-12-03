// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <cstdint>

namespace store {

// PK_INFO_ENUM as PackageKit 1.3 answers it: the low 16 bits of the
// package's info value carry the enumeration (the high bits carry a
// severity only 1.3 adds). The planned actions of a simulated transaction
// answer the plain values; older versions reported the progress values of
// the same actions. Both are accepted; both are documented here, once, for
// every page that classifies packages.
namespace packagekit_info {

constexpr uint32_t kInstalled = 1;
constexpr uint32_t kInstalling = 12;
constexpr uint32_t kRemoving = 13;
constexpr uint32_t kObsoleting = 15;
constexpr uint32_t kInstall = 27;
constexpr uint32_t kRemove = 28;
constexpr uint32_t kObsolete = 29;

// The enumeration PackageKit 1.3 answers: the low 16 bits of the info
// value, the high bits carrying a severity only 1.3 adds.
inline uint32_t enumeration(uint32_t info) { return info & 0xffff; }

inline bool isInstalled(uint32_t info) { return enumeration(info) == kInstalled; }

// What a simulated transaction says it would install.
inline bool plannedInstall(uint32_t info)
{
    const uint32_t value = enumeration(info);
    return value == kInstalling || value == kInstall;
}

// What a simulated transaction says it would remove, directly or by
// obsoleting.
inline bool plannedRemoval(uint32_t info)
{
    const uint32_t value = enumeration(info);
    return value == kRemoving || value == kRemove || value == kObsoleting || value == kObsolete;
}

} // namespace packagekit_info

} // namespace store
