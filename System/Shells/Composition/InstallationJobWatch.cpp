// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Composition/InstallationJobWatch.h"

namespace tilanux::shell {

namespace dbus = base::dbus;

namespace {

constexpr char kService[] = "org.tilanux.Installer";

} // namespace

InstallationJobWatch::InstallationJobWatch(dbus::Connection *system)
{
    if (!system)
        return;
    m_service = dbus::Proxy(system, kService, "/org/tilanux/Installer", kService);
    m_propertiesChanged = m_service.onPropertiesChanged([this](const dbus::VariantMap &changed, const auto &) {
        if (const auto running = changed.find("Running"); running != changed.end())
            set(fromRunning(&running->second));
    });
    m_watch = system->watchName(kService, [this](const std::string &owner) {
        m_query.reset();
        if (owner.empty()) {
            // Without its service a job in progress cannot be known to have ended.
            set(m_state == JobState::Idle ? JobState::Idle : JobState::Uncertain);
            return;
        }
        m_query = m_service.getPropertyAsync("Running", [this](const dbus::Reply &reply) {
            const std::optional<dbus::Variant> value = reply.value<dbus::Variant>();
            set(fromRunning(value ? &*value : nullptr));
        });
    });
}

InstallationJobWatch::~InstallationJobWatch()
{
    m_query.reset();
    m_propertiesChanged.reset();
}

JobState InstallationJobWatch::fromRunning(const dbus::Variant *running)
{
    const std::optional<bool> value = running ? running->get<bool>() : std::nullopt;
    if (!value)
        return JobState::Uncertain;
    return *value ? JobState::Active : JobState::Idle;
}

void InstallationJobWatch::set(JobState state)
{
    if (state == m_state)
        return;
    m_state = state;
    changed(state);
}

} // namespace tilanux::shell
