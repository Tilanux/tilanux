// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Installation/InstallationComposition.h"

#include <string_view>
#include <utility>

#include "base/EventLoop.h"
#include "base/I18n.h"
#include "base/InstallationShell.h"
#include "base/Logging.h"
#include "runtime/MainLoop.h"
#include "scene/WindowAnimation.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Hosting/ShellWindow.h"
#include "Shells/Installation/InstallerConnection.h"
#include "platform/EmbeddedWindow.h"
#include "ui/ColorProvider.h"
#include "ui/DialogWindow.h"
#include "ui/Label.h"
#include "wm/Activation.h"
#include "wm/UtilityStack.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

namespace tilanux::shell {

using i18n::tr;
namespace dbus = base::dbus;
namespace contract = base::installation_shell;

namespace {

const base::LogCategory cfInstallation("tilanux.shell.installation");

constexpr std::string_view kTerminal = contract::kTerminal;
constexpr std::string_view kDiskUtility = contract::kDiskUtility;

} // namespace

InstallationComposition::InstallationComposition(Shell &shell, Services services)
    : m_shell(shell)
    , m_installer(services.installer)
    , m_launchUtility(std::move(services.launchUtility))
{
    m_subscriptions.push_back(m_installer.changed.connect([this] { installerChanged(); }));
    installerChanged();
}

InstallationComposition::~InstallationComposition()
{
    m_weak.invalidateWeakPtrs();
    if (m_service && m_shell.bus())
        m_shell.bus()->releaseName(contract::kService);
    m_service.reset();
    m_subscriptions.clear();
    if (wm::WindowManager *manager = m_shell.windowManager())
        manager->utilityStack()->setAnchor(nullptr);
    m_notice.reset();
}

void InstallationComposition::installerChanged()
{
    wm::WindowManager *manager = m_shell.windowManager();
    wm::Window *window = m_installer.window();
    if (manager && window && manager->utilityStack()->anchor() != window) {
        manager->utilityStack()->setAnchor(window);
        // The utilities stack over the most recent installation window; with
        // none the installer keeps the focus.
        if (!manager->activation()->activeWindow())
            manager->activation()->activate(window);
    }
    checkReadiness();
}

void InstallationComposition::checkReadiness()
{
    if (m_ready)
        return;
    wm::Window *window = m_installer.window();
    if (!window)
        return;
    // The startup cover fades in the whole scene. A second fade would snapshot
    // a transparent window into its incoming frame.
    if (auto *animation = dynamic_cast<scene::WindowAnimation *>(window->node()))
        animation->skip(scene::WindowAnimation::Type::Open);
    m_ready = true;
    readinessChanged();
}

void InstallationComposition::openTerminal()
{
    const bool launched = launchUtility(std::string(kTerminal), [self = m_weak.getWeakPtr()](bool started) {
        if (self && !started)
            self->showNotice(tr("Terminal could not be opened."));
    });
    if (!launched)
        showNotice(tr("Terminal could not be opened."));
}

bool InstallationComposition::launchUtility(const std::string &id, std::function<void(bool started)> done)
{
    if ((id != kTerminal && id != kDiskUtility) || !m_launchUtility)
        return false;
    // Without a token the window would open as an ordinary desktop window.
    std::string token = m_shell.createUtilityStackToken();
    if (token.empty())
        return false;
    m_launchUtility(id, std::move(token), std::move(done));
    return true;
}

bool InstallationComposition::registerService()
{
    if (m_service)
        return true;
    dbus::Connection *bus = m_shell.bus();
    if (!bus)
        return false;
    auto object = std::make_unique<dbus::Object>(bus, contract::kPath, contract::kInterface);
    object->addMethod(contract::kLaunchUtility, "s", "b", [this](dbus::MethodCall &call) { launchUtilityCall(call); });
    if (!object->publish() || !bus->requestName(contract::kService, dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfInstallation) << "Cannot own" << contract::kService;
        return false;
    }
    m_service = std::move(object);
    return true;
}

void InstallationComposition::launchUtilityCall(dbus::MethodCall &call)
{
    // A freshly started installer may ask before its credentials are read;
    // the answer waits for them.
    m_installer.authorize(call, [self = m_weak.getWeakPtr(), call](bool verified) mutable {
        if (!self)
            return;
        if (!verified) {
            CF_WARNING(cfInstallation) << "Refused a utility launch from" << call.message().sender()
                                       << ": not the verified installer";
            call.replyError(contract::kAccessDenied, "Only the installer opens installation utilities.");
            return;
        }
        std::string id;
        if (!call.read(id) || (id != kTerminal && id != kDiskUtility)) {
            call.replyError(contract::kInvalidArgs, "Not an installation utility.");
            return;
        }
        dbus::MethodCall reply = call;
        if (!self->launchUtility(id, [reply](bool started) mutable { reply.reply(started); }))
            call.reply(false);
    });
}

void InstallationComposition::present(ShellWindow &window, std::unique_ptr<ui::AlertView> alert)
{
    const int width = int(alert->preferredWidth());
    const int height = int(alert->heightForWidth(width)) + 1;
    auto *confirm = alert->confirm();
    window.setContentView(std::move(alert));
    if (auto *output = m_shell.output({})) {
        auto center = m_shell.workArea(*output).center();
        window.setGeometry({center.x() - width / 2, center.y() - height / 2, width, height});
    }
    window.show();
    window.activate();
    confirm->setFocus();
}

void InstallationComposition::showNotice(const std::string &title)
{
    if (!m_notice) {
        m_notice = std::make_unique<ShellWindow>(&m_shell, wm::WindowRole::Normal);
        m_notice->setDialog(true);
        m_notice->window()->setBackgroundColor(ui::ColorId::AlertBackground);
    }
    auto alert = std::make_unique<ui::AlertView>();
    alert->title()->setText(title);
    alert->setCancelVisible(false);
    alert->confirm()->setText(tr("OK"));
    alert->confirm()->onClicked = [self = m_weak.getWeakPtr()] {
        // The button's event finishes before the window goes.
        core::mainLoop()->post([self] {
            if (self && self->m_notice)
                self->m_notice->hide();
        });
    };
    present(*m_notice, std::move(alert));
}

} // namespace tilanux::shell
