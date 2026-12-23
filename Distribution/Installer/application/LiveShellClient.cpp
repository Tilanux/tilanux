// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "LiveShellClient.h"

#include <optional>
#include <utility>

namespace dbus = tilanux::base::dbus;

static const char* const kService = "org.tilanux.LiveShell";
static const char* const kPath = "/LiveShell";

LiveShellClient::LiveShellClient(dbus::Connection* sessionBus)
{
    if (!sessionBus)
        return;
    m_proxy = std::make_unique<dbus::Proxy>(sessionBus, kService, kPath, kService);
    m_tryRequested = m_proxy->onSignal("TryRequested", [this](const dbus::Message&) {
        if (onTryRequested)
            onTryRequested();
    });
    m_installationRequested = m_proxy->onSignal("InstallationRequested", [this](const dbus::Message& message) {
        uint32_t generation = 0;
        if (message.read(generation) && generation != 0 && onInstallationRequested)
            onInstallationRequested(generation);
    });
}

void LiveShellClient::requestInstallation()
{
    if (!m_proxy)
        return;
    m_presentation = m_proxy->callAsync("presentation", [this](const dbus::Reply& reply) {
        const std::optional<std::string> state = reply.value<std::string>();
        if (state != "DesktopActive")
            return;
        // Refused or failed, the shell says so itself; the next activation asks again.
        m_showInstallation = m_proxy->callAsync("showInstallation", [](const dbus::Reply&) {});
    });
}

void LiveShellClient::tryDesktop(std::function<void(bool committed)> done)
{
    if (m_proxy)
        m_tryDesktop = m_proxy->callAsync("tryDesktop", [done](const dbus::Reply& reply) {
            done(reply.value<bool>().value_or(false));
        });
    if (!m_proxy || m_tryDesktop.isNull())
        done(false);
}

void LiveShellClient::installationPrepared(uint32_t generation)
{
    if (m_proxy)
        m_proxy->send("installationPrepared", generation);
}

void LiveShellClient::launchUtility(const std::string& id, std::function<void(bool started)> done)
{
    if (m_proxy)
        m_launchUtility = m_proxy->callAsync("launchUtility", [done](const dbus::Reply& reply) {
            done(reply.value<bool>().value_or(false));
        }, id);
    if (!m_proxy || m_launchUtility.isNull())
        done(false);
}
