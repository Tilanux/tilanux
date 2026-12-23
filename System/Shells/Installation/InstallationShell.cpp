// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Composition/ShellComposition.h"

#include <filesystem>

#include "base/I18n.h"
#include "runtime/MainLoop.h"
#include "scene/WindowAnimation.h"
#include "Shells/Hosting/ShellWindow.h"
#include "Shells/Menus/AppMenusView.h"
#include "Shells/ApplicationTracking/TaskWindows.h"
#include "Shells/Wallpaper/Wallpaper.h"
#include "platform/EmbeddedWindow.h"
#include "ui/ColorProvider.h"
#include "ui/DialogWindow.h"
#include "ui/Keys.h"
#include "ui/Label.h"
#include "wm/Window.h"

namespace tilanux::shell {

using namespace std::chrono_literals;
using i18n::tr;
namespace dbus = base::dbus;

static constexpr char kLive[] = "org.tilanux.LiveShell";
static constexpr char kInstaller[] = "org.tilanux.InstallerWindow";

bool ShellComposition::readyForStartup() const
{
    if (!m_wallpaper->isReady())
        return false;
    if (m_desktop || (m_recovery && m_recovery->wmWindow()))
        return true;
    return installerWindow() != nullptr;
}

wm::Window *ShellComposition::installerWindow() const
{
    auto &windows = m_shell.taskWindows();
    for (auto id : windows.windows()) {
        const auto *window = windows.window(id);
        if (window && m_installerPid && window->pid == m_installerPid && !window->minimized && !window->hidden)
            return m_shell.windowManager()->windowById(id);
    }
    return nullptr;
}

void ShellComposition::checkInstaller()
{
    if (m_desktop || m_preparing || (!m_starting && (!m_recovery || !m_recovery->isShown())))
        return;
    auto *window = installerWindow();
    if (!window)
        return;
    // The startup cover already fades in the whole scene. A second fade
    // would snapshot a transparent window into its incoming frame.
    if (std::exchange(m_starting, false)) {
        if (auto *animation = dynamic_cast<scene::WindowAnimation *>(window->node()))
            animation->skip(scene::WindowAnimation::Type::Open);
    }
    m_deadline.stop();
    if (m_recovery)
        m_recovery->hide();
}

void ShellComposition::startInstallation()
{
    auto *bus = m_shell.bus();
    if (auto *system = dbus::Connection::system(core::mainLoop())) {
        const auto busy = [this](bool active) {
            m_busy = active;
            m_menus->model().setBusy(active);
            if (active && m_preparing)
                finishRequest(false);
        };
        dbus::Proxy job(system, "org.tilanux.Installer", "/org/tilanux/Installer", "org.tilanux.Installer");
        m_jobChanged = job.onPropertiesChanged([busy](const dbus::VariantMap &changed, const auto &) {
            if (auto state = changed.find("Running"); state != changed.end())
                busy(state->second.get<bool>().value_or(true));
        });
        m_serviceWatch = system->watchName("org.tilanux.Installer", [this, job, busy](const std::string &owner) {
            m_jobQuery.reset();
            if (owner.empty() && !m_busy)
                return;
            m_jobQuery = job.getPropertyAsync("Running", [busy](const dbus::Reply &reply) {
                auto value = reply.value<dbus::Variant>();
                busy(!value || value->get<bool>().value_or(true));
            });
        });
    }
    m_deadline.setSingleShot(true);
    m_deadline.onTimeout = [this] {
        if (m_preparing)
            finishRequest(false);
        else if (!m_desktop && !installerWindow())
            showRecovery(false);
    };
    m_deadline.start(15s);
    m_installerWatch = bus->watchName(kInstaller, [this, bus](const std::string &owner) {
        const bool lost = !m_installer.empty() && owner.empty();
        m_installer = owner;
        m_installerPid = 0;
        m_credentials.reset();
        if (lost && !m_desktop && !m_preparing)
            showRecovery(false);
        if (owner.empty())
            return;
        dbus::Proxy broker(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus");
        m_credentials = broker.callAsync("GetConnectionUnixProcessID", [this](const dbus::Reply &reply) {
            const auto pid = reply.value<uint32_t>();
            std::error_code error;
            if (pid && std::filesystem::equivalent("/proc/" + std::to_string(*pid) + "/exe",
                                                    "/usr/bin/tilanux-installer", error)) {
                m_installerPid = *pid;
                checkInstaller();
            }
        }, owner);
    });
    auto &windows = m_shell.taskWindows();
    m_subscriptions.push_back(windows.windowAdded.connect([this](uint64_t) { checkInstaller(); }));
    m_subscriptions.push_back(windows.windowChanged.connect([this](uint64_t, uint32_t) { checkInstaller(); }));
    if (auto *manager = m_shell.windowManager()) {
        // Only the trusted Files connection can map a Desktop. Finish after
        // windowAdded unwinds, before the next output frame.
        m_subscriptions.push_back(manager->windowAdded.connect([this](wm::Window *window) {
            if (!m_preparing || window->role() != wm::WindowRole::Desktop)
                return;
            core::mainLoop()->post([self = m_weak.getWeakPtr()] {
                if (!self || !self->m_preparing)
                    return;
                for (auto *mapped : self->m_shell.windowManager()->windows()) {
                    if (mapped->role() == wm::WindowRole::Desktop && mapped->isVisible()) {
                        self->finishRequest(true);
                        return;
                    }
                }
            });
        }));
    }

    m_live = std::make_unique<dbus::Object>(bus, "/LiveShell", kLive);
    m_live->addMethod("desktopRequested", [this] { return m_preparing || bool(m_desktop); });
    m_live->addMethod("desktopActive", [this] { return bool(m_desktop); });
    m_live->addSignal("DesktopRequested", "b");
    m_live->addSignal("TryRequested", "");
    m_live->addMethod("tryDesktop", "", "b", [this](dbus::MethodCall &call) {
        if (!m_installerPid || call.message().sender() != m_installer || m_preparing || m_busy
            || !std::filesystem::exists("/run/live/medium")) {
            call.reply(false);
            return;
        }
        if (m_desktop) {
            call.reply(true);
            return;
        }
        m_request = call;
        requestDesktop();
    });
    if (!m_live->publish() || !bus->requestName(kLive)) {
        m_live.reset();
        showRecovery(false);
    }
}

void ShellComposition::requestDesktop()
{
    if (m_preparing || m_desktop || m_busy)
        return;
    m_preparing = true;
    m_deadline.start(10s);
    if (!m_live || !m_shell.bus()->emitSignal("/LiveShell", kLive, "DesktopRequested", true))
        finishRequest(false);
}

void ShellComposition::finishRequest(bool success)
{
    m_preparing = false;
    m_deadline.stop();
    if (success) {
        if (m_recovery)
            m_recovery->hide();
        activateDesktop();
    } else if (m_live) {
        m_shell.bus()->emitSignal("/LiveShell", kLive, "DesktopRequested", false);
    }
    if (m_request) {
        m_request->reply(success);
        m_request.reset();
    }
    if (!success && !installerWindow()) {
        showRecovery(true);
    }
}

void ShellComposition::retryInstaller()
{
    // Unmapping the focused dialog can synchronously deliver focus and
    // pointer events. Finish dispatching the button event first.
    core::mainLoop()->post([self = m_weak.getWeakPtr()] {
        if (!self || self->m_desktop || self->m_preparing || !self->m_recovery->isShown())
            return;
        self->m_recovery->hide();
        self->m_deadline.start(10s);
        self->m_shell.launcher().launchSystem("tilanux-installer", {}, [self](bool started) {
            if (self && !started && !self->desktop() && !self->installerWindow())
                self->showRecovery(false);
        });
    });
}

void ShellComposition::showRecovery(bool handoff)
{
    if (!m_recovery) {
        m_recovery = std::make_unique<ShellWindow>(&m_shell, wm::WindowRole::Normal);
        m_recovery->setDialog(true);
        for (const auto key : {ui::key::Return, ui::key::KeypadEnter})
            m_recovery->window()->addShortcut(ui::NoModifier, key, [this] { retryInstaller(); });
        m_recovery->window()->setBackgroundColor(ui::ColorId::AlertBackground);
    }
    auto alert = std::make_unique<ui::AlertView>();
    alert->title()->setText(handoff ? tr("The desktop could not start.") : tr("Installer is unavailable."));
    alert->setText(tr("Try opening Installer again or start the live desktop."));
    alert->confirm()->setText(tr("Retry"));
    alert->cancel()->setText(tr("Try Tilanux"));
    alert->confirm()->onClicked = [this] { retryInstaller(); };
    alert->cancel()->onClicked = [this] { requestDesktop(); };
    const int width = int(alert->preferredWidth());
    const int height = int(alert->heightForWidth(width)) + 1;
    auto *retry = alert->confirm();
    m_recovery->setContentView(std::move(alert));
    if (auto *output = m_shell.output({})) {
        auto center = m_shell.workArea(*output).center();
        m_recovery->setGeometry({center.x() - width / 2, center.y() - height / 2, width, height});
    }
    m_recovery->show();
    m_recovery->activate();
    retry->setFocus();
}

} // namespace tilanux::shell
