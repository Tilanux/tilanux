// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <string>
#include <vector>

#include "base/Process.h"
#include "base/Timer.h"

#include "SessionRole.h"

// Session lifecycle only. No window-management or shell UI traffic crosses here.
class CompositorProcess final
{
public:
    CompositorProcess();
    ~CompositorProcess();
    // The compositor builds the shell composition of `role` (--role). A
    // non-empty `greeterSocket` reaches the compositor alone, as GREETD_SOCK.
    void start(const std::string& program, SessionRole role, const std::string& socket,
               const std::string& controlSocket, int timeoutMs = 15000,
               const std::string& xwaylandReadyFile = {}, const std::string& greeterSocket = {});
    void stop();

    bool isReady() const { return m_ready; }

    std::function<void()> onReady;
    std::function<void(const std::string& reason)> onFailed;
    std::function<void(int code)> onExited;

private:
    void closeReadyPipe();
    void fail(const std::string& reason);
    void readReady();
    tilanux::base::Process m_process;
    tilanux::base::Timer m_timeout;
    int m_readFd = -1;
    int m_readWatch = 0;
    bool m_ready = false;
    bool m_stopping = false;
    bool m_failed = false;
};
