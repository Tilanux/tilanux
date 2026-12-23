// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "InstallationExecution.h"
#include "PowerInhibition.h"
#include "StorageDeviceDiscovery.h"

#include "base/DBus.h"
#include "base/Timer.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

// org.tilanux.Installer: lists the disks the live system can go on and
// installs it on one, for an active local session without a password. Works
// only from a live medium.
class InstallationRequestHandler
{
public:
    struct Settings
    {
        InstallationExecution::Paths paths;
        // Listed instead of the disks found, such as loop devices, for tests.
        std::vector<std::string> testDisks;
    };

    explicit InstallationRequestHandler(Settings settings);
    ~InstallationRequestHandler();

    bool exportTo(tilanux::base::dbus::Connection* bus);

    std::vector<Disk> disks() const;

    using StorageObjects = std::map<tilanux::base::dbus::ObjectPath,
                                    std::map<std::string, tilanux::base::dbus::VariantMap>>;
    static bool jobsAllowInstallation(const StorageObjects& objects, const std::string& disk);

    // Nothing called for a while and nothing being installed.
    std::function<void()> onIdle;

private:
    void getLayout(tilanux::base::dbus::MethodCall& call);
    void install(tilanux::base::dbus::MethodCall& call);
    // Empty when the options can be installed; the partitions to make go
    // into `plan`.
    std::string checkOptions(const installer::Options& options, installer::PartitionPlan* plan) const;
    void start(installer::Options options);
    void finished(const std::string& error);
    // An earlier installation's record without a job of this service: its
    // outcome is unknown.
    bool interrupted() const;
    // Empty when the record of the job about to start was made.
    std::string recordJob();

    Settings m_settings;
    tilanux::base::Timer m_idleTimer;
    tilanux::base::dbus::Connection* m_bus = nullptr;
    std::unique_ptr<tilanux::base::dbus::Object> m_object;
    std::unique_ptr<PowerInhibition> m_powerInhibition;
    tilanux::base::dbus::PendingCall m_authorization;
    tilanux::base::dbus::UnixFd m_diskLock;
    bool active() const { return m_phase == "authorizing" || m_phase == "running"; }
    tilanux::base::dbus::UnixFd m_session;
    std::string m_phase = "idle";
    std::string m_destination;
    std::string m_stage;
    double m_fraction = 0;
    std::string m_error;
    std::thread m_thread;
};
