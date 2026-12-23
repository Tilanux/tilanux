// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/Application.h"

#include <algorithm>
#include <chrono>
#include <clocale>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <utility>

#include "base/DBus.h"
#include "base/AppLauncher.h"
#include "base/I18n.h"
#include "base/Paths.h"
#include "base/EventLoop.h"
#include "base/Locale.h"
#include "base/SessionLanguage.h"
#include "base/ThreadPool.h"
#include "gpu/EGLContext.h"
#include "ui/Appearance.h"
#include "ui/IconLoader.h"
#include "ui/PlatformWindow.h"
#include "ui/TextContext.h"
#include "ui/TextLines.h"
#include "ui/Translation.h"
#include "ui/Window.h"
#include "wayland/Connection.h"

namespace tilanux::ui {

static constexpr auto kInstancePath = "/org/tilanux/Application";
static constexpr auto kInstanceInterface = "org.tilanux.Application";
static Application* s_instance = nullptr;
static bool s_wholeScaleRendering = false;
static bool s_outputScaleComposition = false;
static bool s_headlessSessionBus = false;

Application::Application(int argc, char** argv, std::string desktopId, std::string translationDomain)
    : Application(argc, argv)
{
    i18n::setDomain((translationDomain.empty() ? desktopId : translationDomain).c_str());
    setApplicationId(std::move(desktopId));
}

Application::Application(int argc, char** argv, Platform platform, AppearanceSource appearance)
    : m_arguments(argv, argv + argc)
    , m_platform(platform)
{
    s_instance = this;
    base::Locale::setProcessLocale();
    i18n::bindDomain(kTranslationDomain);
    std::error_code error;
    m_applicationId = std::filesystem::read_symlink("/proc/self/exe", error).filename();
    // The xdg-activation contract: the token is this process's alone, not
    // its children's. Taken before the font thread starts, as unsetenv() is
    // not thread-safe.
    const char* token = platform == Platform::Wayland ? std::getenv("XDG_ACTIVATION_TOKEN") : nullptr;
    if (token) {
        m_activationToken = token;
        unsetenv("XDG_ACTIVATION_TOKEN");
    }

    const char* ctype = std::setlocale(LC_CTYPE, nullptr);
    const std::string ctypeLocale = ctype ? ctype : "";
    // Fontconfig reads its configuration and caches while the compositor
    // connection, the appearance settings and the application's views are
    // set up.
    if (platform == Platform::Wayland)
        m_textLoader = std::thread([this, ctypeLocale] { m_text = std::make_unique<TextContext>(ctypeLocale); });
    else
        m_text = std::make_unique<TextContext>(ctypeLocale);

    m_loop = platform == Platform::Embedded ? base::EventLoop::current() : nullptr;
    if (!m_loop) {
        m_ownedLoop = std::make_unique<base::EventLoop>();
        m_loop = m_ownedLoop.get();
    }
    // The appearance settings are on their way and the driver loads while
    // the fonts are read.
    if (platform == Platform::Wayland) {
        m_sessionBus = base::dbus::Connection::session(m_loop);

        m_connection = wayland::Connection::open(*m_loop);
        if (!m_connection)
            std::exit(1);
        m_gpu = gpu::EglContext::createInBackground(m_connection->display());
        m_connection->onOutputsChanged = [this] {
            screensChanged();
        };
        if (appearance == AppearanceSource::Session)
            m_appearance = std::make_unique<AppearanceSubscription>(m_sessionBus,
                                                                   base::paths::tilanuxConfig("services"));
    } else if (platform == Platform::Headless && s_headlessSessionBus) {
        m_sessionBus = base::dbus::Connection::session(m_loop);
    }

    if (m_sessionBus && platform == Platform::Wayland)
        followSessionLanguage(m_sessionBus);
}

base::ThreadPool& Application::imageDecoders()
{
    if (!m_imageDecoders)
        m_imageDecoders = std::make_unique<base::ThreadPool>(2);
    return *m_imageDecoders;
}

Application::~Application()
{
    if (m_textLoader.joinable())
        m_textLoader.join();
    // Work on the shared pool uses static tables that exit() destroys before
    // the pool, which would otherwise wait for that work only then.
    m_imageDecoders.reset();
    base::ThreadPool::global().shutdown();
    // Posted tasks may own windows, whose views still need the loop, the
    // connection and the GPU context while they are destroyed. A host's loop
    // keeps its tasks.
    if (m_ownedLoop)
        m_loop->dropPosted();
    if (m_instance)
        m_sessionBus->releaseName(m_instanceName);
    m_instance.reset();
    m_launcher.reset();
    m_appearance.reset();
    m_languageWatch.reset();
    m_sessionBus = nullptr;
    clearSubpixelCoverage();
    m_text.reset();
    m_gpu.reset();
    m_connection.reset();
    m_ownedLoop.reset();
    m_loop = nullptr;
    s_instance = nullptr;
}

base::ApplicationLauncher& Application::launcher()
{
    if (!m_launcher)
        m_launcher = std::make_unique<base::ApplicationLauncher>(m_sessionBus);
    return *m_launcher;
}

bool Application::publishInstance(bool showsInDock)
{
    if (!m_sessionBus || m_instance || m_applicationId.empty())
        return false;
    std::string suffix = m_applicationId;
    std::replace(suffix.begin(), suffix.end(), '-', '_');
    const auto name = "org.tilanux.Application." + suffix;
    auto object = std::make_unique<base::dbus::Object>(m_sessionBus, kInstancePath, kInstanceInterface);
    object->addProperty("AppId", [this] { return m_applicationId; });
    object->addProperty("ShowsInDock", [showsInDock] { return showsInDock; });
    object->addMethod("Launch", [this](const std::vector<std::string>& paths, const std::string& token) {
        launchRequested.emit(paths, token);
    }, base::dbus::ArgumentNames{{"paths", "activationToken"}, {}});
    object->addMethod("Quit", [this] { quitRequested.emit(); });
    if (!object->publish() || !m_sessionBus->requestName(name))
        return false;
    m_instanceName = name;
    m_instance = std::move(object);
    return true;
}

bool Application::forwardOpen(const std::string& service, const std::string& path,
                              const std::vector<std::string>& documents, const std::string& method)
{
    if (!m_sessionBus)
        return false;
    base::dbus::Proxy instance(m_sessionBus, service, kInstancePath, kInstanceInterface);
    instance.setTimeout(std::chrono::seconds(3));
    const auto reply = instance.call("Launch", documents, m_activationToken);
    if (reply.isError()) {
        // Older running versions expose only the application-specific endpoint.
        // A timeout can follow a successful open and must never replay it.
        const auto& error = reply.error().name;
        if (error != "org.freedesktop.DBus.Error.UnknownObject"
            && error != "org.freedesktop.DBus.Error.UnknownInterface"
            && error != "org.freedesktop.DBus.Error.UnknownMethod")
            return false;
        base::dbus::Proxy running(m_sessionBus, service, path, service);
        running.setTimeout(std::chrono::seconds(3));
        if (running.call(method, documents, m_activationToken).isError())
            return false;
    }
    m_activationToken.clear();
    return true;
}

Application* Application::instance()
{
    return s_instance;
}

void Application::setWholeScaleRendering(bool enabled)
{
    s_wholeScaleRendering = enabled;
}

bool Application::wholeScaleRendering()
{
    return s_wholeScaleRendering;
}

void Application::setHeadlessSessionBus(bool enabled)
{
    s_headlessSessionBus = enabled;
}

void Application::setOutputScaleComposition(bool enabled)
{
    s_outputScaleComposition = enabled;
}

bool Application::outputScaleComposition()
{
    return s_outputScaleComposition;
}

TextContext& Application::text() const
{
    if (m_textLoader.joinable()) {
        m_textLoader.join();
        if (m_fontsChangedWhileLoading)
            m_text->clearFontCaches();
    }
    return *m_text;
}

void Application::fontsChanged()
{
    if (m_textLoader.joinable())
        m_fontsChangedWhileLoading = true;
    else
        m_text->clearFontCaches();
}

int Application::runSingleWindow(Window& window)
{
    auto launch = launchRequested.connect([&window](const auto&, const std::string& token) {
        window.show();
        window.activate(token);
    });
    auto close = quitRequested.connect([this] { quit(); });
    publishInstance();
    return run();
}

int Application::run()
{
    return m_loop->run();
}

void Application::setMainMenu(Menu* menu)
{
    m_mainMenu = menu;
    for (Window* window : m_windows) {
        if (!window->m_mainMenu && !window->m_transientParent)
            window->updateMainMenu();
    }
}

// Kept outside the class, which keeps its layout.
static Menu* s_dockMenu = nullptr;

void Application::setDockMenu(Menu* menu)
{
    s_dockMenu = menu;
    for (Window* window : m_windows) {
        if (!window->m_parent)
            window->updateDockMenu();
    }
}

Menu* Application::dockMenu() const
{
    return s_dockMenu;
}

bool Application::canSendKeys() const
{
    return m_connection && m_connection->canSendKeys();
}

bool Application::sendKey(uint32_t evdevCode, bool pressed)
{
    return m_connection && m_connection->sendKey(evdevCode, pressed);
}

void Application::setApplicationId(std::string applicationId)
{
    if (m_instance && applicationId != m_applicationId) {
        m_sessionBus->releaseName(m_instanceName);
        m_instance.reset();
        m_instanceName.clear();
    }
    m_applicationId = std::move(applicationId);
    for (Window* window : m_windows) {
        if (!window->m_parent)
            window->m_platform->setAppId(m_applicationId);
    }
}

void Application::followSessionLanguage(base::dbus::Connection* bus)
{
    m_languageWatch = std::make_unique<base::SessionLanguage>(bus);
    m_languageChanged = m_languageWatch->changed.connect([this] { languageEnvironmentChanged(); });
}

void Application::setLanguageEnvironment(const std::map<std::string, std::string>& variables)
{
    if (base::SessionLanguage::apply(variables))
        languageEnvironmentChanged();
}

void Application::languageEnvironmentChanged()
{
    const char* ctype = std::setlocale(LC_CTYPE, nullptr);
    text().setLocale(ctype ? ctype : "");
    languageChanged.emit();
    themeChanged();
}

void Application::themeChanged()
{
    clearSubpixelCoverage();
    IconLoader::instance().forgetDated();
    for (Window* window : m_windows)
        window->handleThemeChanged();
}

void Application::scheduleActiveUpdate()
{
    if (m_activeUpdatePending)
        return;
    m_activeUpdatePending = true;
    const auto update = [this] {
        m_activeUpdatePending = false;
        // A window's handler may close others, as a menu closes when its
        // window goes inactive.
        for (Window* window : std::vector<Window*>(m_windows)) {
            if (std::find(m_windows.begin(), m_windows.end(), window) != m_windows.end())
                window->updateActive();
        }
    };
    // Headless windows have no compositor to wait for.
    if (m_connection)
        m_connection->sync(update);
    else
        update();
}

std::vector<Application::Screen> Application::screens() const
{
    std::vector<Screen> screens;
    if (!m_connection)
        return screens;
    for (const wayland::Connection::OutputInfo& output : m_connection->outputs()) {
        screens.push_back({output.name,
                           {output.position.x, output.position.y, output.logicalSize.width,
                            output.logicalSize.height},
                           output.workArea, output.scale, output.primary});
    }
    return screens;
}

bool Application::isConnectionLost() const
{
    return m_connection && m_connection->isLost();
}

void Application::quit(int exitCode)
{
    m_loop->quit(exitCode);
}

} // namespace tilanux::ui
