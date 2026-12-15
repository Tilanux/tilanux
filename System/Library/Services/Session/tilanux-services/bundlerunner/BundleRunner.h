// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <memory>
#include <string>

#include "base/DBus.h"
#include "base/AppLauncher.h"
#include "base/WeakPtr.h"
#include "base/Signal.h"

class InstallDialog;

// org.tilanux.Services.BundleRunner: offers to install the program that runs
// application bundles, then opens the bundle.
class BundleRunner
{
public:
    explicit BundleRunner(tilanux::base::dbus::Connection *session);
    ~BundleRunner();

    BundleRunner(const BundleRunner &) = delete;
    BundleRunner &operator=(const BundleRunner &) = delete;

    bool publish();

    // False once the package sources turned out not to have it.
    bool isInstallable() const { return m_installable; }
    // False when the program cannot be had.
    bool offer(const std::string &path, const std::string &activationToken);

private:
    void open(const std::string &path);
    void installed();
    void setUnavailable();
    void dialogDone();

    tilanux::base::dbus::Connection *m_session;
    tilanux::base::ApplicationLauncher m_launcher;
    std::unique_ptr<tilanux::base::dbus::Object> m_object;
    std::unique_ptr<InstallDialog> m_dialog;
    std::string m_path;
    bool m_installable = true;
    tilanux::base::Subscription m_registryChanged;
    tilanux::base::WeakPtrFactory<BundleRunner> m_weak{this};
};
