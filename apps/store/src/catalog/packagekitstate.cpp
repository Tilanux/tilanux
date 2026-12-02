// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include "catalog/packagekitstate.h"

using namespace tilanux::base;

namespace store {

PackageKitState::PackageKitState(tilanux::base::dbus::Connection* bus)
    : m_catalog(bus)
    , m_updates(bus)
{
    m_subscriptions.push_back(m_updates.changed.connect([this] {
        m_updatable.clear();
        for (const tilanux::packagekit::Package& package : m_updates.packages())
            m_updatable[package.name()] = package.version();
        changed.emit();
    }));
    m_subscriptions.push_back(m_updates.installed.connect([this] {
        // The system changed underneath: what is installed now is not what
        // was listed before.
        if (m_installedAsked)
            listInstalled();
    }));
}

void PackageKitState::load()
{
    m_updates.load();
    listInstalled();
}

void PackageKitState::check(bool interactive)
{
    m_updates.check(interactive);
    // The check refetches the lists; the installed set follows with them.
    listInstalled();
}

void PackageKitState::listInstalled()
{
    m_installedAsked = true;
    m_catalog.packages(tilanux::packagekit::filter::installed | tilanux::packagekit::filter::arch,
                       [this](const std::vector<tilanux::packagekit::Package>& packages,
                              const tilanux::packagekit::Transaction::Result&) {
                           std::map<std::string, std::string> installed;
                           for (const tilanux::packagekit::Package& package : packages)
                               installed[package.name()] = package.version();
                           if (installed == m_installed)
                               return;
                           m_installed = std::move(installed);
                           changed.emit();
                       });
}

} // namespace store
