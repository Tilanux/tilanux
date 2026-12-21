// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Recovery/Utilities.h"
#include "embedded/Console.h"
#include <systemd/sd-daemon.h>

int main()
{
    return tilanux::embedded::console("tilanux-recovery", "RecoveryShell",
        "/usr/share/tilanux/recovery/default.jpg", tilanux::recovery::utilities,
        [] { sd_notify(0, "READY=1"); });
}
