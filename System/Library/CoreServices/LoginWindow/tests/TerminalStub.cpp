// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

// The daemon under test never touches a VT or logind: every VT is taken at
// once and every switch succeeds.

#include "daemon/Terminal.h"

namespace dm {

bool setGraphicsMode(int)
{
    return true;
}

void restoreTextMode(int)
{
}

vt_mode vtModeOf(int)
{
    vt_mode state{};
    state.mode = VT_PROCESS;
    return state;
}

bool isControlled(int vt)
{
    return vtModeOf(vt).mode == VT_PROCESS;
}

int activeVt()
{
    return 0;
}

bool activateSession(const std::string &)
{
    return true;
}

} // namespace dm
