// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationClient.h"

#include "base/I18n.h"
#include "base/LiveSessionReservation.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <optional>
#include <utility>

namespace dbus = tilanux::base::dbus;
using tilanux::i18n::tr;

InstallationClient::InstallationClient(dbus::Connection* systemBus, dbus::Connection* sessionBus)
    : m_bus(systemBus)
{
    if (sessionBus)
        m_screenSaver = std::make_unique<dbus::Proxy>(sessionBus, "org.freedesktop.ScreenSaver", "/ScreenSaver",
                                                      "org.freedesktop.ScreenSaver");
    if (!m_bus)
        return;
    m_proxy = std::make_unique<dbus::Proxy>(m_bus, installer::kService, installer::kPath, installer::kInterface);
    // Authorization may ask for a password first.
    m_proxy->setInteractiveAuthorizationAllowed(true);
    m_proxy->setTimeout(std::chrono::minutes(5));
    dbus::MatchRule storage;
    storage.sender = "org.freedesktop.UDisks2";
    storage.pathNamespace = "/org/freedesktop/UDisks2";
    m_storage = m_bus->subscribe(storage, [this](const dbus::Message& message) {
        if (!m_running && onStorageChanged && (message.interface() == "org.freedesktop.DBus.ObjectManager"
                || message.path().starts_with("/org/freedesktop/UDisks2/block_devices/")))
            onStorageChanged();
    });
    m_progress = m_proxy->onSignal("Progress", [this](const dbus::Message& message) {
        std::string stage;
        double fraction = 0;
        if (m_running && message.read(stage, fraction) && std::isfinite(fraction)) {
            m_observed = true;
            m_uncertain = false;
            if (onProgress)
                onProgress(stage, fraction);
        }
    });
    m_finished = m_proxy->onSignal("Finished", [this](const dbus::Message& message) {
        bool success = false;
        std::string error;
        if (m_running && message.read(success, error))
            finish(success, error);
    });
    m_changed = m_proxy->onPropertiesChanged([this](const dbus::VariantMap& values, const auto&) {
        if (values.contains("Running"))
            reconcile();
    });
    m_owner = m_bus->watchName(installer::kService, [this](const std::string& owner) {
        if (owner.empty() && m_running) {
            m_observed = false;
            waiting();
        }
        if (!owner.empty() || m_running)
            reconcile();
    });
}

InstallationClient::~InstallationClient()
{
    keepDisplayOn(false);
}

void InstallationClient::waiting()
{
    m_uncertain = true;
    if (onProgress)
        onProgress({}, 0);
}

void InstallationClient::reconcile()
{
    if (!m_proxy)
        return;
    m_query = m_proxy->callAsync("GetState", [this](const dbus::Reply& reply) {
        std::string phase, disk, stage, error;
        double fraction = 0;
        if (!reply.read(phase, disk, stage, fraction, error) || !std::isfinite(fraction)) {
            if (m_running)
                waiting();
            return;
        }
        if (phase == "running" || phase == "authorizing") {
            m_running = true;
            m_observed = true;
            m_uncertain = false;
            m_destination = disk;
            keepDisplayOn(true);
            if (onProgress)
                onProgress(stage, fraction);
        } else if (m_running) {
            // A new owner can confirm inactivity, never the outcome of the
            // old owner's job. Do not reuse an unrelated previous success.
            if (phase == "succeeded" && m_observed && disk == m_destination)
                finish(true, {});
            else if (phase == "failed" || phase == "idle" || phase == "succeeded")
                finish(false, !m_rejection.empty() ? m_rejection :
                        phase == "failed" && !error.empty() ? error :
                        tr("The installer service stopped unexpectedly."));
            else
                waiting();
        }
    });
}

void InstallationClient::loadDisks(std::function<void(std::vector<DiskInfo> disks, std::string error)> done)
{
    if (!m_proxy) {
        done({}, tr("The system bus cannot be reached."));
        return;
    }
    m_disksCall = m_proxy->callAsync("GetDisks", [done](const dbus::Reply& reply) {
        std::vector<dbus::VariantMap> list;
        if (reply.isError() || !reply.read(list)) {
            done({}, reply.isError() ? reply.error().message : std::string(tr("The disks cannot be listed.")));
            return;
        }
        std::vector<DiskInfo> disks;
        for (const dbus::VariantMap& entry : list) {
            DiskInfo disk;
            const auto value = [&entry](const char* key) {
                const auto found = entry.find(key);
                return found == entry.end() ? dbus::Variant() : found->second;
            };
            disk.snapshot = value("snapshot").value<std::string>();
            disk.path = value("path").value<std::string>();
            disk.model = value("model").value<std::string>();
            disk.size = value("size").value<uint64_t>();
            disk.removable = value("removable").value<bool>();
            disks.push_back(std::move(disk));
        }
        done(std::move(disks), {});
    });
}

void InstallationClient::loadLayout(const std::string& disk,
                         std::function<void(installer::DiskLayout layout, std::vector<std::string> fileSystems,
                                            std::string error)> done)
{
    if (!m_proxy) {
        done({}, {}, tr("The system bus cannot be reached."));
        return;
    }
    m_fileSystemsCall = m_proxy->callAsync("GetFileSystems", [this, disk, done](const dbus::Reply& reply) {
        std::vector<std::string> fileSystems;
        if (reply.isError() || !reply.read(fileSystems)) {
            done({}, {}, reply.isError() ? reply.error().message : std::string(tr("The file systems cannot be listed.")));
            return;
        }
        m_layoutCall = m_proxy->callAsync(
                "GetLayout",
                [done, fileSystems](const dbus::Reply& reply) {
                    dbus::VariantMap map;
                    std::optional<installer::DiskLayout> layout;
                    if (!reply.isError() && reply.read(map))
                        layout = installer::layoutFromMap(map);
                    if (!layout) {
                        done({}, {}, reply.isError() ? reply.error().message
                                                     : std::string(tr("The partitions cannot be read.")));
                        return;
                    }
                    done(std::move(*layout), fileSystems, {});
                },
                disk);
    });
}

void InstallationClient::install(const installer::Options& options)
{
    if (m_running)
        return;
    if (!m_proxy) {
        finish(false, tr("The system bus cannot be reached."));
        return;
    }
    if (std::filesystem::exists("/run/live/medium")) {
        m_session = tilanux::base::reserveLiveSession(false);
        if (!m_session.isValid()) {
            finish(false, tr("The live session is ending."));
            return;
        }
    }
    m_query.reset();
    m_destination = options.disk;
    m_running = true;
    m_observed = false;
    m_rejection.clear();
    keepDisplayOn(true);
    if (onProgress)
        onProgress({}, 0);
    m_installCall = m_proxy->callAsync("Install", [this](const dbus::Reply& reply) {
        if (!m_running)
            return;
        if (reply.isError())
            m_rejection = reply.error().message;
        reconcile();
    }, installer::toMap(options));
}

void InstallationClient::finish(bool success, const std::string& error)
{
    m_query.reset();
    m_installCall.reset();
    m_running = false;
    m_uncertain = false;
    m_session = {};
    keepDisplayOn(false);
    if (onFinished)
        onFinished(success, error);
}

void InstallationClient::keepDisplayOn(bool on)
{
    if (!m_screenSaver)
        return;
    if (!on) {
        if (m_screenSaverCookie)
            m_screenSaver->send("UnInhibit", std::exchange(m_screenSaverCookie, 0u));
        return;
    }
    if (m_screenSaverCookie || !m_screenSaverCall.isNull())
        return;
    m_screenSaverCall = m_screenSaver->callAsync(
            "Inhibit",
            [this](const dbus::Reply& reply) {
                dbus::PendingCall done = std::move(m_screenSaverCall);
                const std::optional<uint32_t> cookie = reply.value<uint32_t>();
                if (!cookie)
                    return;
                if (m_running)
                    m_screenSaverCookie = *cookie;
                else
                    m_screenSaver->send("UnInhibit", *cookie);
            },
            std::string("tilanux-installer"), std::string("Installing the system"));
}
