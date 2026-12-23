// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/DBus.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

// The live shell's org.tilanux.LiveShell on the session bus: which
// presentation the one live session shows, and the installer's requests to
// change it. The shell takes those requests only from the verified installer
// process; without the bus or the shell every request fails. Pending calls
// and signal matches end with this object.
class LiveShellClient
{
public:
    explicit LiveShellClient(tilanux::base::dbus::Connection* sessionBus);

    LiveShellClient(const LiveShellClient&) = delete;
    LiveShellClient& operator=(const LiveShellClient&) = delete;

    // Asks for the installation presentation when the desktop is shown. The
    // live boot and a presentation already shown or being prepared need
    // nothing more.
    void requestInstallation();
    // Answered once the desktop is committed (true) or its preparation
    // failed or was refused (false); at once when the request cannot be sent.
    void tryDesktop(std::function<void(bool committed)> done);
    // The window shows the restored workflow for that generation.
    void installationPrepared(uint32_t generation);
    // Opens a utility over the installer; at once when the request cannot be
    // sent.
    void launchUtility(const std::string& id, std::function<void(bool started)> done);

    // The shell's Try Tilanux, for the installer to confirm.
    std::function<void()> onTryRequested;
    // The installation presentation is being prepared: the installer restores
    // its workflow and answers installationPrepared(generation).
    std::function<void(uint32_t generation)> onInstallationRequested;

private:
    std::unique_ptr<tilanux::base::dbus::Proxy> m_proxy;
    tilanux::base::dbus::Match m_tryRequested;
    tilanux::base::dbus::Match m_installationRequested;
    tilanux::base::dbus::PendingCall m_presentation;
    tilanux::base::dbus::PendingCall m_showInstallation;
    tilanux::base::dbus::PendingCall m_tryDesktop;
    tilanux::base::dbus::PendingCall m_launchUtility;
};
