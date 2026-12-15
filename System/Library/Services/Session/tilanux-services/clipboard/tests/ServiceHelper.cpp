// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <chrono>

#include "base/EventLoop.h"
#include "base/Timer.h"

#include "../Clipboard.h"

// Keeps the clipboard for 15 seconds, for checks by hand.
int main()
{
    tilanux::base::EventLoop loop;
    Clipboard clipboard;
    tilanux::base::Timer quit;
    quit.setSingleShot(true);
    quit.onTimeout = [&loop] {
        loop.quit();
    };
    quit.start(std::chrono::seconds(15));
    return loop.run();
}
