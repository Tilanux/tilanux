// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_COMPOSITION_INSTALLATION_JOB_WATCH_H_
#define TILANUX_SHELL_COMPOSITION_INSTALLATION_JOB_WATCH_H_

#include "base/DBus.h"
#include "base/Signal.h"
#include "Shells/Composition/PresentationTransition.h"

namespace tilanux::shell {

// The installation job as org.tilanux.Installer reports it, from its Running
// property, which covers authorization and the run itself. The service going
// away during a job, or an unanswered query, is Uncertain until a running
// service answers again.
class InstallationJobWatch
{
public:
    // A null bus leaves the job Idle.
    explicit InstallationJobWatch(base::dbus::Connection *system);
    InstallationJobWatch(const InstallationJobWatch &) = delete;
    InstallationJobWatch &operator=(const InstallationJobWatch &) = delete;
    ~InstallationJobWatch();

    JobState state() const { return m_state; }
    base::Signal<JobState> changed;

private:
    void set(JobState state);
    static JobState fromRunning(const base::dbus::Variant *running);

    base::dbus::Proxy m_service;
    base::dbus::Match m_propertiesChanged;
    base::dbus::NameWatch m_watch;
    base::dbus::PendingCall m_query;
    JobState m_state = JobState::Idle;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_COMPOSITION_INSTALLATION_JOB_WATCH_H_
