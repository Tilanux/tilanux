// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Application.h"

#include "tilanux/udisks/Bus.h"
#include "tilanux/udisks/Model.h"
#include "tilanux/udisks/Operations.h"
#include "tilanux/udisks/System.h"

#include "base/DBus.h"
#include "base/EventLoop.h"
#include "base/Paths.h"
#include "base/URL.h"

#include <filesystem>
#include <optional>

Application::Application()
    : m_model(std::make_unique<udisks::Model>())
    , m_backend(std::make_unique<udisks::BusClient>(*m_model, tilanux::base::dbus::Connection::system()))
    , m_operations(std::make_unique<udisks::Operations>(*m_model, *m_backend))
    , m_configPath(tilanux::base::paths::tilanuxConfig("disk-utility"))
    , m_probes(true)
{
    // A mount or a new swap device changes what holds the system.
    m_subscriptions.push_back(m_model->changed.connect([this] { scheduleProbe(); }));
    m_model->setSystemDevices(udisks::probeSystemDevices());
}

Application::Application(std::unique_ptr<udisks::Backend> backend)
    : m_model(std::make_unique<udisks::Model>())
    , m_backend(std::move(backend))
    , m_operations(std::make_unique<udisks::Operations>(*m_model, *m_backend))
{
}

Application::~Application() = default;

void Application::scheduleProbe()
{
    if (!m_probes || m_probeScheduled)
        return;
    m_probeScheduled = true;
    tilanux::base::EventLoop::current()->post([this, alive = std::weak_ptr<bool>(m_alive)] {
        if (alive.expired())
            return;
        m_probeScheduled = false;
        m_model->setSystemDevices(udisks::probeSystemDevices());
    });
}

void Application::open(const std::vector<std::string>& paths, const std::string& directory)
{
    std::vector<std::string> files;
    for (const std::string& path : paths) {
        std::filesystem::path file;
        if (path.find("://") != std::string::npos) {
            const std::optional<std::string> local = tilanux::base::url::toLocalFile(path);
            if (!local)
                continue;
            file = *local;
        } else {
            file = path;
        }
        if (file.is_relative()) {
            if (directory.empty() || std::filesystem::path(directory).is_relative())
                continue;
            file = std::filesystem::path(directory) / file;
        }
        files.push_back(file.lexically_normal().string());
    }
    if (!files.empty())
        openRequested.emit(files);
}

bool Application::publish(tilanux::base::dbus::Connection* bus)
{
    if (!bus)
        return false;
    m_object = std::make_unique<tilanux::base::dbus::Object>(bus, kPath, kService);
    m_object->addMethod(
        "open",
        [this](const std::vector<std::string>& paths, const std::string& activationToken) {
            activateRequested.emit(activationToken);
            open(paths);
        },
        tilanux::base::dbus::ArgumentNames{{"paths", "activationToken"}, {}});
    return m_object->publish();
}
