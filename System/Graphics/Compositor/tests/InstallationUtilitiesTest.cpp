// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The Installation role's utility stack, driven by real Wayland and D-Bus
// clients in processes of their own: the installer asks the Installation
// shell for Disk Utility over org.tilanux.InstallationShell, the shell
// launches it with a token the compositor issued for the stack, and the
// window it maps joins the stack over the installer. A window activated with
// an ordinary token stays out, and no one but the verified installer is
// answered (Requirements 5.3, 18.8).

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "base/DBus.h"
#include "base/InstallationShell.h"
#include "base/Process.h"
#include "compositor/Compositor.h"
#include "input/InputManager.h"
#include "input/Seat.h"
#include "LoopTestUtil.h"
#include "runtime/MainLoop.h"
#include "scene/Node.h"
#include "scene/Scene.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Installation/InstallationComposition.h"
#include "Shells/Installation/InstallerConnection.h"
#include "wayland/ProtocolGlobals.h"
#include "wayland/SecurityDelegate.h"
#include "wayland/Server.h"
#include "wayland/protocols/XdgActivation.h"
#include "wm/Activation.h"
#include "wm/Stacking.h"
#include "wm/UtilityStack.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

using namespace tilanux;
namespace contract = base::installation_shell;
using namespace std::chrono_literals;

namespace {

const base::Rect kOutput(0, 0, 1280, 800);

class InstallationUtilitiesTest : public testing::Test
{
protected:
    scene::Scene scene;
    scene::Node *surfaces = scene.root()->addChild(std::make_unique<scene::Node>("surfaces"));
    compositor::Compositor compositor {surfaces};
    input::Seat seat {&compositor};
    input::InputManager inputManager {&seat};
    wm::WindowManager manager {&compositor, &seat};
    wayland::Server server;
    wayland::ExecutableSecurityDelegate security {{}, {}, {}, false};
    wayland::ProtocolGlobals globals {{&server, &compositor, &seat, &inputManager, &manager, nullptr, surfaces,
                                       &security}};
    base::dbus::Connection *bus = nullptr;
    std::unique_ptr<shell::Shell> shell;
    std::unique_ptr<shell::InstallerConnection> installer;
    std::unique_ptr<shell::InstallationComposition> composition;

    struct Launch {
        std::string id;
        std::string token;
        std::unique_ptr<base::Process> process;
    };
    // What the composition launched, in order; the session runtime's part.
    std::vector<Launch> launches;
    std::vector<std::unique_ptr<base::Process>> others;

    void SetUp() override
    {
        scene.setSize(kOutput.size());
        manager.setOutputBounds(kOutput);
        inputManager.setBounds(kOutput.size());
        inputManager.setEventSink(&manager);
        bus = base::dbus::Connection::session(core::mainLoop());
        ASSERT_NE(bus, nullptr);
        ASSERT_TRUE(server.addSocket());
        ASSERT_TRUE(server.start());
        ASSERT_TRUE(globals.initialize());
        ASSERT_EQ(setenv("WAYLAND_DISPLAY", server.socketName().c_str(), 1), 0);

        shell::ShellEnvironment environment {&compositor, &manager, &seat, bus};
        // As the compositor issues them.
        environment.createUtilityStackToken = [this] {
            return globals.xdgActivation()->createShellToken(wayland::ShellTokenUse::JoinUtilityStack);
        };
        shell = std::make_unique<shell::Shell>(environment);
        installer = std::make_unique<shell::InstallerConnection>(*shell, TILANUX_TEST_INSTALLATION_CLIENT_STAND_IN);
        shell::InstallationComposition::Services services {
                *installer, [this](const std::string &id, std::string token, std::function<void(bool)> done) {
                    auto process = start("utility", {}, token);
                    const bool started = process != nullptr;
                    launches.push_back({id, std::move(token), std::move(process)});
                    done(started);
                }};
        composition = std::make_unique<shell::InstallationComposition>(*shell, std::move(services));
        ASSERT_TRUE(composition->registerService());
    }

    void TearDown() override
    {
        for (Launch &launch : launches)
            launch.process.reset();
        others.clear();
        composition.reset();
        installer.reset();
        wl_display_destroy_clients(server.display());
        shell.reset();
        globals.shutdown();
        seat.shutdown();
        unsetenv("WAYLAND_DISPLAY");
        // The service goes with the composition.
        bool owned = true;
        base::dbus::Proxy daemon(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus");
        ASSERT_TRUE(daemon.call("NameHasOwner", std::string(contract::kService)).read(owned));
        EXPECT_FALSE(owned);
    }

    // The stand-in in `mode`; `token`, when set, in its activation environment.
    std::unique_ptr<base::Process> start(const std::string &mode, std::vector<std::string> arguments,
                                         const std::string &token = {})
    {
        std::vector<std::string> environment;
        for (char **entry = environ; *entry; ++entry) {
            if (!std::string_view(*entry).starts_with("XDG_ACTIVATION_TOKEN="))
                environment.emplace_back(*entry);
        }
        if (!token.empty())
            environment.push_back("XDG_ACTIVATION_TOKEN=" + token);
        auto process = std::make_unique<base::Process>(core::mainLoop());
        process->setStandardErrorForwarded(true);
        process->setEnvironment(std::move(environment));
        arguments.insert(arguments.begin(), mode);
        if (!process->start(TILANUX_TEST_INSTALLATION_CLIENT_STAND_IN, arguments))
            return nullptr;
        return process;
    }

    // The process's mapped top-level window.
    wm::Window *windowOf(const base::Process &process) const
    {
        for (wm::Window *window : manager.windows()) {
            if (process.isRunning() && window->processId() == process.pid() && window->role() == wm::WindowRole::Normal
                && !window->isPopup() && !window->transientParent() && window->targetVisibility())
                return window;
        }
        return nullptr;
    }

    bool below(const wm::Window *lower, const wm::Window *upper) const
    {
        // windows() is bottom to top.
        const auto &order = manager.windows();
        const auto lowerAt = std::find(order.begin(), order.end(), lower);
        const auto upperAt = std::find(order.begin(), order.end(), upper);
        return lowerAt != order.end() && upperAt != order.end() && lowerAt < upperAt;
    }

    // The error name of a launchUtility call made from this process on a
    // connection of its own, which owns no installer name.
    std::string callFromAnotherConnection()
    {
        std::unique_ptr<base::dbus::Connection> other =
                base::dbus::Connection::open(base::dbus::Connection::Bus::Session, core::mainLoop());
        EXPECT_TRUE(other);
        if (!other)
            return {};
        base::dbus::Proxy proxy(other.get(), contract::kService, contract::kPath, contract::kInterface);
        std::optional<std::string> error;
        base::dbus::PendingCall call = proxy.callAsync(
                contract::kLaunchUtility, [&](const base::dbus::Reply &reply) { error = reply.error().name; },
                std::string(contract::kDiskUtility));
        EXPECT_TRUE(test::runUntil([&] { return error.has_value(); }, 10s));
        return error.value_or("no reply");
    }
};

TEST_F(InstallationUtilitiesTest, UtilitiesTheShellLaunchesJoinTheStackOverTheInstaller)
{
    // Before any installer runs, nobody is answered.
    EXPECT_EQ(callFromAnotherConnection(), contract::kAccessDenied);

    // The installer maps its window, then asks for Disk Utility and for
    // something that is not an installation utility.
    std::unique_ptr<base::Process> installerProcess = start("installer", {contract::kDiskUtility, "not-a-utility"});
    ASSERT_TRUE(installerProcess);
    ASSERT_TRUE(test::runUntil([&] {
        return installer->isVerified() && installer->window() && composition->isReady();
    }, 20s));
    wm::Window *installerWindow = installer->window();
    EXPECT_EQ(installerWindow, windowOf(*installerProcess));
    EXPECT_EQ(manager.utilityStack()->anchor(), installerWindow);

    const std::string expectedReplies = std::string(contract::kDiskUtility) + " started\nnot-a-utility "
            + contract::kInvalidArgs + "\n";
    ASSERT_TRUE(test::runUntil([&] { return installerProcess->standardOutput() == expectedReplies; }, 20s))
            << installerProcess->standardOutput();
    // Disk Utility alone was launched, with a utility-stack token.
    ASSERT_EQ(launches.size(), 1u);
    EXPECT_EQ(launches[0].id, contract::kDiskUtility);
    EXPECT_FALSE(launches[0].token.empty());
    ASSERT_TRUE(launches[0].process);
    const base::Process &diskUtility = *launches[0].process;
    ASSERT_TRUE(test::runUntil([&] { return diskUtility.standardOutput() == "activated\n"; }, 20s));
    wm::Window *diskUtilityWindow = windowOf(diskUtility);
    ASSERT_TRUE(diskUtilityWindow);
    EXPECT_TRUE(diskUtilityWindow->isInUtilityStack());
    EXPECT_EQ(wm::layerFor(diskUtilityWindow), wm::StackingLayer::UtilityStack);
    EXPECT_FALSE(installerWindow->isInUtilityStack());
    EXPECT_TRUE(below(installerWindow, diskUtilityWindow));
    EXPECT_EQ(manager.activation()->activeWindow(), diskUtilityWindow);

    // The bar's Terminal heading launches into the same stack.
    composition->openTerminal();
    ASSERT_EQ(launches.size(), 2u);
    EXPECT_EQ(launches[1].id, contract::kTerminal);
    ASSERT_TRUE(launches[1].process);
    const base::Process &terminal = *launches[1].process;
    ASSERT_TRUE(test::runUntil([&] { return terminal.standardOutput() == "activated\n"; }, 20s));
    ASSERT_TRUE(windowOf(terminal));
    EXPECT_TRUE(windowOf(terminal)->isInUtilityStack());
    EXPECT_EQ(manager.utilityStack()->members().size(), 2u);
    EXPECT_TRUE(below(installerWindow, windowOf(terminal)));

    // A utility activated with an ordinary token, the way it would start
    // outside the shell, opens as an ordinary window out of the stack.
    others.push_back(start("utility", {}, globals.xdgActivation()->createShellToken()));
    ASSERT_TRUE(others.back());
    const base::Process &stray = *others.back();
    ASSERT_TRUE(test::runUntil([&] { return stray.standardOutput() == "activated\n"; }, 20s));
    ASSERT_TRUE(windowOf(stray));
    EXPECT_FALSE(windowOf(stray)->isInUtilityStack());
    EXPECT_NE(wm::layerFor(windowOf(stray)), wm::StackingLayer::UtilityStack);
    EXPECT_EQ(manager.utilityStack()->members().size(), 2u);

    // Another process, and another connection of the shell's own process,
    // are refused while the installer runs; nothing more is launched.
    others.push_back(start("caller", {}));
    ASSERT_TRUE(others.back());
    base::Process &caller = *others.back();
    ASSERT_TRUE(test::runUntil([&] { return !caller.isRunning(); }, 20s));
    EXPECT_EQ(caller.standardOutput(), std::string(contract::kDiskUtility) + " " + contract::kAccessDenied + "\n");
    EXPECT_EQ(callFromAnotherConnection(), contract::kAccessDenied);
    EXPECT_EQ(launches.size(), 2u);
}

} // namespace
