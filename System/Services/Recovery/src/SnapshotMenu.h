// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

namespace tilanux::recovery {

// Debian's GRUB configuration generator (grub2-common). It runs every
// script of /etc/grub.d, among them grub-btrfs's 41_snapshots-btrfs, which
// writes the snapshot submenu.
inline constexpr char kUpdateGrubProgram[] = "/usr/sbin/update-grub";

// Regenerates the GRUB configuration and with it the snapshot submenu,
// after snapshots were created, deleted or restored. A failing or hanging
// update-grub is a failure. grub-btrfs itself reports its own problems
// ("No snapshots found", a missing kernel) on its error output and exits 0
// so that it never breaks update-grub; its success therefore cannot be read
// from the exit status, and the snapshot boot work verifies the generated
// submenu itself. Needs root.
Status regenerateSnapshotMenu();

} // namespace tilanux::recovery
