// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "base/DBus.h"
#include "base/I18n.h"
#include "ui/Button.h"
#include "ui/CellLayout.h"
#include "ui/DialogWindow.h"
#include "ui/Label.h"
#include "window/Page.h"
#include "window/PageList.h"
#include "window/SettingsWindow.h"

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
        content()->addChild<Label>(tr("Start Recovery once to reinstall Tilanux or use disk and network utilities. "
                                      "Your usual startup choice will remain unchanged."))->setWrap(true);
        auto* restart = content()->addChild<Button>(tr("Restart into Recovery"));
        restart->onClicked = [this] {
            m_confirm = std::make_unique<AlertDialog>(&settingsWindow().window(), tr("Restart into Recovery?"),
                tr("Save your work first. Applications will close before you authorize the next startup."));
            m_confirm->setCancelText(tr("Cancel"));
            m_confirm->setConfirmText(tr("Restart"));
            m_confirm->onAccepted = [this] {
                m_pending = m_session.callAsync("rebootRecovery", [this](const dbus::Reply& reply) {
                    if (reply.isError())
                        m_status->setText(tr("The session could not request a restart."));
                });
            };
            m_confirm->show();
        };
        m_status = content()->addChild<Label>("");
        m_status->setWrap(true);
    }

private:
    dbus::Proxy m_session{dbus::Connection::session(), "org.tilanux.Session", "/Session", "org.tilanux.Session"};
    Label* m_status = nullptr;
    dbus::PendingCall m_pending;
    std::unique_ptr<AlertDialog> m_confirm;
};

const PageRegistration registration("startupdisk",
    [](SettingsWindow& window) { return std::make_unique<StartupDiskPage>(window); },
    [](SettingsWindow&, AvailabilityCallback callback) -> std::unique_ptr<AvailabilityWatch> {
        std::error_code error;
        callback(std::filesystem::is_regular_file("/usr/libexec/tilanux-boot", error));
        return {};
    });
} // namespace
} // namespace settings
