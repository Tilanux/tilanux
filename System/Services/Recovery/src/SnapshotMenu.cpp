// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "SnapshotMenu.h"

#include "CommandRunner.h"

namespace tilanux::recovery {
namespace {

// It probes every disk and reads every snapshot's /boot; a run this long
// has hung.
constexpr std::chrono::seconds kUpdateGrubDeadline{600};

} // namespace

Status regenerateSnapshotMenu()
{
    const auto run = runCommand(kUpdateGrubProgram, {}, kUpdateGrubDeadline);
    if (!run)
        return Failure{"cannot regenerate the GRUB menu: " + run.error()};
    if (!run.value().succeeded())
        return Failure{"cannot regenerate the GRUB menu: " + describeCommandFailure("update-grub", run.value())};
    return Done{};
}

} // namespace tilanux::recovery
