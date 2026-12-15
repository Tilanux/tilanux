// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SYSTEM_COMMON_PROCESS_INFO_H_
#define TILANUX_SYSTEM_COMMON_PROCESS_INFO_H_

#include <cstdint>
#include <string>
#include <string_view>

namespace tilanux::system {

struct ProcessCommand {
    std::string program;
    std::string name;
};

// Empty when /proc cannot say; a script started through its shebang reports the
// script, not the interpreter.
ProcessCommand processCommand(int64_t pid);
ProcessCommand parseCommand(std::string_view commandLine);

// The parent process, or 0.
int64_t parentProcess(int64_t pid);

} // namespace tilanux::system

#endif // TILANUX_SYSTEM_COMMON_PROCESS_INFO_H_
