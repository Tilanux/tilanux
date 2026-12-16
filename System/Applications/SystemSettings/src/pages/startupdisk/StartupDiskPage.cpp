// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "base/DBus.h"
#include "base/I18n.h"
#include "ui/Button.h"
#include "ui/Label.h"
#include "ui/CellLayout.h"
#include "window/Page.h"
#include "window/PageList.h"

#include <chrono>
#include <filesystem>

namespace settings {
namespace {
using namespace tilanux::ui;
using tilanux::i18n::tr;
namespace dbus = tilanux::base::dbus;

class StartupDiskPage final : public Page
{
public:
    explicit StartupDiskPage(SettingsWindow& window)
        : Page(window, tr("Startup Disk"))
    {
        m_service.setTimeout(std::chrono::seconds(140));
        m_service.setInteractiveAuthorizationAllowed(true);
        content()->addChild<Label>(tr("Choose what starts the next time you restart. "
                                     "An older system may lack security updates."))->setWrap(true);
        add(tr("Start the previous system once"), "Previous");
        add(tr("Start Recovery once"), "Recovery");
        add(tr("Make the previous system the default"), "Rollback");
        add(tr("Restore the current release as default"), "RestoreDefault");
        m_status = content()->addChild<Label>("");
        m_status->setWrap(true);
    }

private:
    void add(const std::string& label, const std::string& method)
    {
        auto* button = content()->addChild<Button>(label);
        button->onClicked = [this, method] {
            if (m_busy)
                return;
            if (!m_bus) {
                m_status->setText(tr("The system service is unavailable."));
                return;
            }
            m_busy = true;
            m_status->setText(tr("Waiting for authorization…"));
            m_pending = m_service.callAsync(method, [this](const dbus::Reply& reply) {
                m_busy = false;
                m_status->setText(reply.isError()
                    ? tr("Selection failed. Check authorization, available systems and pending updates.")
                    : tr("Startup selection saved. Restart when you are ready."));
            });
        };
    }

    dbus::Connection* m_bus = dbus::Connection::system();
    dbus::Proxy m_service{m_bus, "org.tilanux.StartupDisk", "/org/tilanux/StartupDisk", "org.tilanux.StartupDisk"};
    Label* m_status = nullptr;
    bool m_busy = false;
    dbus::PendingCall m_pending;
};

const PageRegistration registration("startupdisk",
    [](SettingsWindow& window) { return std::make_unique<StartupDiskPage>(window); },
    [](SettingsWindow&, AvailabilityCallback callback) -> std::unique_ptr<AvailabilityWatch> {
        std::error_code error;
        callback(std::filesystem::is_regular_file("/run/tilanux/commit", error));
        return {};
    });
} // namespace
} // namespace settings
