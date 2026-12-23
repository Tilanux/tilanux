// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "common/Installer.h"
#include "common/Partitioning.h"

#include "base/DBus.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct DiskInfo
{
    std::string path;
    std::string model;
    uint64_t size = 0;
    bool removable = false;
    std::string snapshot;

    bool operator==(const DiskInfo&) const = default;
    bool automatic() const { return !snapshot.empty() && size >= installer::kMinimumDiskSize; }
};

// The installer service on the system bus, which does the work as root. While
// it installs, the display stays on through the session's screen saver.
class Backend
{
public:
    explicit Backend(tilanux::base::dbus::Connection* systemBus,
                     tilanux::base::dbus::Connection* sessionBus = nullptr);
    ~Backend();

    // The disks, or the error that kept them back.
    void loadDisks(std::function<void(std::vector<DiskInfo> disks, std::string error)> done);
    // The disk's partitions and the file systems that can be made, or the
    // error that kept them back.
    void loadLayout(const std::string& disk,
                    std::function<void(installer::DiskLayout layout, std::vector<std::string> fileSystems,
                                       std::string error)> done);
    void install(const installer::Options& options);
    void reconcile();
    bool uncertain() const { return m_uncertain; }
    const std::string& destination() const { return m_destination; }
    bool isRunning() const { return m_running; }

    std::function<void()> onStorageChanged;

    // While installing.
    std::function<void(const std::string& stage, double fraction)> onProgress;
    std::function<void(bool success, const std::string& error)> onFinished;

private:
    void waiting();
    void finish(bool success, const std::string& error);
    void keepDisplayOn(bool on);

    tilanux::base::dbus::Connection* m_bus;
    std::unique_ptr<tilanux::base::dbus::Proxy> m_proxy;
    tilanux::base::dbus::PendingCall m_disksCall;
    tilanux::base::dbus::PendingCall m_layoutCall;
    tilanux::base::dbus::PendingCall m_fileSystemsCall;
    tilanux::base::dbus::PendingCall m_installCall;
    tilanux::base::dbus::Match m_storage;
    tilanux::base::dbus::Match m_progress;
    tilanux::base::dbus::Match m_finished;
    tilanux::base::dbus::NameWatch m_owner;
    tilanux::base::dbus::Match m_changed;
    tilanux::base::dbus::PendingCall m_query;
    tilanux::base::dbus::UnixFd m_session;
    std::string m_destination;
    std::string m_rejection;
    bool m_uncertain = false;
    bool m_observed = false;
    std::unique_ptr<tilanux::base::dbus::Proxy> m_screenSaver;
    tilanux::base::dbus::PendingCall m_screenSaverCall;
    uint32_t m_screenSaverCookie = 0;
    bool m_running = false;
};
