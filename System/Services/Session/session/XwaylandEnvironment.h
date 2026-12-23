// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <string>

#include "base/File.h"
#include "base/FileWatcher.h"
#include "base/Timer.h"

class XwaylandEnvironment final
{
public:
    XwaylandEnvironment();
    std::string readinessFile() const;
    void waitForReady(int timeoutMs = 12000);

    std::function<void(bool available)> onResolved;
    std::function<void()> onLost;

private:
    void check();
    tilanux::base::file::TemporaryDirectory m_directory;
    tilanux::base::FileWatch m_watch;
    tilanux::base::Timer m_timeout;
    bool m_waiting = false;
    bool m_available = false;
};
