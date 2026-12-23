// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "Application.h"
#include "JournalStream.h"

int main(int argc, char* argv[])
{
    useOwnJournalStream("tilanux-session");

    tilanux::base::EventLoop loop;
    Application a(argc, argv, loop);

    return a.exec();
}
