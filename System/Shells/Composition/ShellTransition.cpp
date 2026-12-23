// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Composition/ShellTransition.h"

#include <chrono>
#include <filesystem>
#include <string>
#include <utility>

#include "base/I18n.h"
#include "runtime/MainLoop.h"
#include "Shells/Composition/InstallationJobWatch.h"
#include "Shells/Desktop/DesktopPresentation.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Installation/InstallationPresentation.h"
#include "Shells/Installation/InstallerConnection.h"
#include "Shells/Menus/AppMenusView.h"
#include "Shells/Menus/MenuBarWindow.h"
#include "Shells/Notifications/Notifications.h"
#include "Shells/Wallpaper/Wallpaper.h"
#include "wm/UtilityStack.h"
#include "wm/WindowManager.h"

namespace tilanux::shell {

using namespace std::chrono_literals;
using Kind = TransitionDecision::Kind;
using i18n::tr;
namespace dbus = base::dbus;

namespace {

constexpr char kLiveShell[] = "org.tilanux.LiveShell";
constexpr char kLiveShellPath[] = "/LiveShell";
constexpr char kLiveMedium[] = "/run/live/medium";
constexpr char kDiskUtility[] = "tilanux-disk-utility";

// The live boot waits longer: the installer cold-starts from the medium.
constexpr auto kStartupDeadline = 15s;
constexpr auto kTransitionDeadline = 10s;

} // namespace

ShellTransition::ShellTransition(Shell &shell, SharedComponents components, bool live, bool publish)
    : m_shell(shell)
    , m_components(components)
    , m_live(live)
    , m_publish(publish)
{
    m_deadline.setSingleShot(true);
    m_deadline.onTimeout = [this] {
        const std::optional<uint32_t> pending = m_model.pending();
        if (!pending)
            return;
        // The live boot has no presentation to fall back to: the installation
        // presentation shows its recovery surface in the installer's place.
        if (!m_model.committed() && m_installation) {
            m_installation->showRecovery(false);
            return;
        }
        abort(*pending);
    };

    if (!m_live) {
        // Files shows its desktop surface unasked on an installed system.
        m_model.startDesktop();
        DesktopPresentation::Services services {m_components.wallpaper, m_components.bar,
                                                m_components.notifications, m_components.clipboard, {},
                                                m_publish};
        m_desktop = std::make_unique<DesktopPresentation>(m_shell, std::move(services));
        applyPolicy(Destination::Desktop);
        return;
    }

    m_installer = std::make_unique<InstallerConnection>(m_shell);
    m_installerOwned = m_installer->hasOwner();
    m_subscriptions.push_back(m_installer->changed.connect([this] { installerChanged(); }));
    if (m_publish && m_shell.bus()) {
        m_job = std::make_unique<InstallationJobWatch>(dbus::Connection::system(core::mainLoop()));
        m_subscriptions.push_back(m_job->changed.connect([this](JobState job) { jobChanged(job); }));
        publishLiveShell();
    }
    // Nothing shows behind the startup cover yet: the live boot opens in the
    // installation scope, so the installer's first frame is already in it.
    applyPolicy(Destination::Installation);
    request(Destination::Installation, std::nullopt);
}

ShellTransition::~ShellTransition()
{
    m_weak.invalidateWeakPtrs();
    m_deadline.stop();
    m_readiness.reset();
    m_wallpaperReadiness.reset();
    finishWaiters(false);
    m_subscriptions.clear();
    if (m_liveShell) {
        m_shell.bus()->releaseName(kLiveShell);
        m_liveShell.reset();
    }
    // The bar keeps no command of a presentation that goes.
    m_components.menus.model().setInstallationCommands(std::nullopt);
    m_desktop.reset();
    m_installation.reset();
    m_job.reset();
    m_installer.reset();
}

void ShellTransition::setSecurePresentation(std::function<bool()> securePresentation)
{
    m_securePresentation = std::move(securePresentation);
}

DesktopPresentation *ShellTransition::desktop() const
{
    return m_model.committed() == Destination::Desktop ? m_desktop.get() : nullptr;
}

InstallationPresentation *ShellTransition::installation() const
{
    return m_model.committed() == Destination::Installation ? m_installation.get() : nullptr;
}

JobState ShellTransition::job() const
{
    return m_job ? m_job->state() : JobState::Idle;
}

void ShellTransition::tryDesktop()
{
    // The installer asks before abandoning the choices made in it, then
    // calls tryDesktop itself.
    if (m_liveShell && m_installer && m_installer->isVerified() && m_installer->window()) {
        m_liveShell->emitSignal("TryRequested");
        return;
    }
    request(Destination::Desktop, std::nullopt);
}

void ShellTransition::request(Destination destination, std::optional<dbus::MethodCall> call)
{
    const TransitionDecision decision = m_model.request(destination, job(), securePresentation());
    switch (decision.kind) {
    case Kind::Begin:
        if (call)
            m_waiters.push_back(*call);
        begin(destination, decision.generation);
        return;
    case Kind::Join:
        if (call)
            m_waiters.push_back(*call);
        return;
    case Kind::Ignore:
        // Already the committed presentation.
        if (call)
            call->reply(true);
        return;
    case Kind::Reject:
    case Kind::Commit:
    case Kind::Abort:
        break;
    }
    if (call)
        call->reply(false);
}

void ShellTransition::begin(Destination destination, uint32_t generation)
{
    const bool startup = !m_model.committed();
    m_deadline.start(startup ? kStartupDeadline : kTransitionDeadline);
    const auto ready = [this, generation] { readinessChanged(generation); };
    if (destination == Destination::Installation) {
        // A composition still waiting for its retirement goes now.
        m_installation.reset();
        InstallationPresentation::Services services {*m_installer, [self = m_weak.getWeakPtr()] {
            if (self)
                self->tryDesktop();
        }};
        m_installation = std::make_unique<InstallationPresentation>(m_shell, std::move(services));
        m_readiness = m_installation->readinessChanged.connect(ready);
        // The softened picture is ready before the switch, so the first
        // installation frame already shows it.
        m_wallpaperReadiness = m_components.wallpaper.staticPresentationPrepared.connect(ready);
        m_components.wallpaper.prepareStaticPresentation();
        m_installation->prepare(generation, !startup);
        // The installer restores its workflow and answers installationPrepared.
        if (!startup && m_liveShell)
            m_liveShell->emitSignal("InstallationRequested", generation);
        return;
    }
    m_desktop.reset();
    std::function<void(bool)> requestSurface;
    if (m_liveShell) {
        requestSurface = [this](bool requested) {
            if (m_liveShell)
                m_liveShell->emitSignal("DesktopRequested", requested);
        };
    }
    DesktopPresentation::Services services {m_components.wallpaper, m_components.bar, m_components.notifications,
                                            m_components.clipboard, std::move(requestSurface), m_publish};
    m_desktop = std::make_unique<DesktopPresentation>(m_shell, std::move(services));
    m_readiness = m_desktop->readinessChanged.connect(ready);
}

void ShellTransition::readinessChanged(uint32_t generation)
{
    const std::optional<Destination> destination = m_model.pendingDestination();
    if (!destination || m_model.pending() != generation)
        return;
    const bool ready = *destination == Destination::Desktop
            ? m_desktop && m_desktop->isReady()
            : m_installation && m_installation->isReady() && m_components.wallpaper.isStaticPresentationPrepared();
    if (!ready)
        return;
    const TransitionDecision decision = m_model.ready(generation);
    if (decision.kind == Kind::Commit)
        commit(*destination, generation);
}

void ShellTransition::applyPolicy(Destination destination)
{
    const bool desktop = destination == Destination::Desktop;
    // 1. What the window manager shows, and in that turn the utilities become
    //    ordinary desktop windows.
    if (wm::WindowManager *manager = m_shell.windowManager()) {
        if (desktop)
            manager->utilityStack()->release();
        manager->setActivePresentationScope(desktop ? wm::PresentationScope::Desktop
                                                    : wm::PresentationScope::Installation);
    }
    // 2. The bar's items and height, which is its work-area reservation, then
    //    the command set built for them.
    m_components.bar.setConfiguration(desktop ? MenuBarWindow::Configuration::Desktop
                                              : MenuBarWindow::Configuration::Installation);
    AppMenusModel &menus = m_components.menus.model();
    if (desktop) {
        menus.setInstallationCommands(std::nullopt);
    } else {
        // Through this, which outlives every installation composition: the
        // live boot sets them before its composition exists.
        AppMenusModel::InstallationCommands commands;
        commands.tryDesktop = [self = m_weak.getWeakPtr()] {
            if (self)
                self->tryDesktop();
        };
        commands.openTerminal = [self = m_weak.getWeakPtr()] {
            if (self && self->m_installation)
                self->m_installation->openTerminal();
        };
        menus.setInstallationCommands(std::move(commands));
    }
    menus.setBusy(job() != JobState::Idle);
    // 3. Wallpaper and banners.
    m_components.wallpaper.setStaticPresentation(!desktop);
    m_components.notifications.banners().setBannersSuppressed(!desktop);
}

void ShellTransition::commit(Destination destination, uint32_t generation)
{
    m_deadline.stop();
    m_readiness.reset();
    m_wallpaperReadiness.reset();
    applyPolicy(destination);
    // 4. Focus: the scope change gave it to the most recent window in scope.
    if (destination == Destination::Installation)
        m_installation->commit();
    if (m_liveShell)
        m_liveShell->emitSignal("PresentationChanged", std::string(toString(m_model.state())), generation);
    finishWaiters(true);
    // The outgoing composition is already out of the scene; it goes after
    // this turn, so nothing it runs now loses its object.
    core::mainLoop()->post([self = m_weak.getWeakPtr()] {
        if (self)
            self->retire();
    });
}

void ShellTransition::retire()
{
    const std::optional<Destination> committed = m_model.committed();
    const std::optional<Destination> pending = m_model.pendingDestination();
    if (committed == Destination::Desktop && pending != Destination::Installation)
        m_installation.reset();
    if (committed == Destination::Installation && pending != Destination::Desktop)
        m_desktop.reset();
    // An open notification centre gives the banners back as it goes.
    if (committed)
        m_components.notifications.banners().setBannersSuppressed(*committed == Destination::Installation);
}

void ShellTransition::abort(uint32_t generation)
{
    const std::optional<Destination> destination = m_model.pendingDestination();
    if (m_model.failed(generation).kind != Kind::Abort || !destination)
        return;
    m_deadline.stop();
    m_readiness.reset();
    m_wallpaperReadiness.reset();
    if (*destination == Destination::Desktop) {
        // Unregisters its services and tells Files to drop its surface.
        m_desktop.reset();
    } else {
        m_installation.reset();
    }
    if (m_liveShell)
        m_liveShell->emitSignal("PresentationChanged", std::string(toString(m_model.state())), generation);
    finishWaiters(false);
    m_model.settle();
    if (*destination == Destination::Desktop && m_installation && !m_installer->window())
        m_installation->showRecovery(true);
    if (*destination == Destination::Installation)
        notifyInstallationUnavailable();
}

void ShellTransition::finishWaiters(bool committed)
{
    for (dbus::MethodCall &call : std::exchange(m_waiters, {}))
        call.reply(committed);
}

void ShellTransition::jobChanged(JobState job)
{
    m_components.menus.model().setBusy(job != JobState::Idle);
    // A job that started meanwhile keeps the installation presentation.
    if (job != JobState::Idle && m_model.pendingDestination() == Destination::Desktop)
        abort(*m_model.pending());
}

void ShellTransition::installerChanged()
{
    const bool lost = m_installerOwned && !m_installer->hasOwner();
    m_installerOwned = m_installer->hasOwner();
    // A pending transition the installer asked for, or is to answer, cannot
    // finish without it. The live boot shows the recovery surface instead.
    if (lost && m_model.pending() && m_model.committed())
        abort(*m_model.pending());
}

void ShellTransition::notifyInstallationUnavailable()
{
    dbus::Proxy notifications(m_shell.bus(), "org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                              "org.freedesktop.Notifications");
    notifications.send("Notify", std::string(tr("Tilanux Installer")), uint32_t(0),
                       std::string("system-software-install"), std::string(tr("Installer could not be shown.")),
                       std::string(tr("Open Installer again to continue.")), std::vector<std::string>(),
                       dbus::VariantMap(), int32_t(-1));
}

void ShellTransition::publishLiveShell()
{
    // The installed system has no live activation path.
    if (!std::filesystem::exists(kLiveMedium))
        return;
    dbus::Connection *bus = m_shell.bus();
    m_liveShell = std::make_unique<dbus::Object>(bus, kLiveShellPath, kLiveShell);
    dbus::Object &live = *m_liveShell;
    live.addMethod("presentation", [this] { return std::string(toString(m_model.state())); });
    // Files asks whether its desktop surface is wanted after a restart.
    live.addMethod("desktopRequested", [this] {
        return m_model.pendingDestination() == Destination::Desktop || m_model.committed() == Destination::Desktop;
    });
    const auto requestFromInstaller = [this](Destination destination) {
        return [this, destination](dbus::MethodCall &call) {
            m_installer->authorize(call, [self = m_weak.getWeakPtr(), destination, call](bool verified) mutable {
                if (!self)
                    return;
                if (verified)
                    self->request(destination, call);
                else
                    call.reply(false);
            });
        };
    };
    live.addMethod("tryDesktop", "", "b", requestFromInstaller(Destination::Desktop));
    live.addMethod("showInstallation", "", "b", requestFromInstaller(Destination::Installation));
    live.addMethod("installationPrepared", "u", "", [this](dbus::MethodCall &call) {
        uint32_t generation = 0;
        const bool valid = m_installer->isCaller(call) && call.read(generation);
        call.reply();
        if (valid && m_installation && m_model.pendingDestination() == Destination::Installation)
            m_installation->installerPrepared(generation);
    });
    live.addMethod("launchUtility", "s", "b", [this](dbus::MethodCall &call) {
        std::string id;
        InstallationPresentation *installation = this->installation();
        // Disk Utility alone comes this way; the bar opens Terminal itself.
        if (!m_installer->isCaller(call) || !call.read(id) || id != kDiskUtility || !installation
            || m_model.pending() || job() != JobState::Idle) {
            call.reply(false);
            return;
        }
        dbus::MethodCall reply = call;
        if (!installation->launchUtility(id, [reply](bool started) mutable { reply.reply(started); }))
            call.reply(false);
    });
    live.addSignal("DesktopRequested", "b");
    live.addSignal("TryRequested", "");
    live.addSignal("PresentationChanged", "su");
    live.addSignal("InstallationRequested", "u");
    if (!live.publish() || !bus->requestName(kLiveShell))
        m_liveShell.reset();
}

} // namespace tilanux::shell
