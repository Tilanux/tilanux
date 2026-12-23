// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <algorithm>
#include <functional>
#include <filesystem>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <linux/input-event-codes.h>
#include <sys/socket.h>
#include <unistd.h>

#include "base/Process.h"
#include "backend/headless/HeadlessBackend.h"
#include "input/InputManager.h"
#include "input/KeyboardSettings.h"
#include "compositor/Output.h"
#include "display/DisplayManager.h"
#include "Shells/ApplicationTracking/TaskWindows.h"
#include "wayland/PrivilegedClient.h"
#include "wayland/ProtocolGlobals.h"
#include "wayland/Server.h"
#include "wayland/SecurityDelegate.h"
#include "wayland/protocols/WlOutput.h"
#include "wayland/protocols/XdgActivation.h"

#include <gtest/gtest.h>

#include "compositor/Compositor.h"
#include "compositor/OutputScale.h"
#include "compositor/Surface.h"
#include "EGLTestUtil.h"
#include "input/Seat.h"
#include "render/GLTexture.h"
#include "scene/Node.h"
#include "scene/Scene.h"
#include "scene/SurfaceNode.h"
#include "base/DBus.h"
#include "LoopTestUtil.h"
#include "ui/Theme.h"
#include "Shells/Desktop/DesktopPresentation.h"
#include "Shells/Composition/ShellComposition.h"
#include "Shells/Composition/ShellTransition.h"
#include "Shells/Menus/MenuBarWindow.h"
#include "Shells/Menus/AppMenusView.h"
#include "Shells/Menus/BarItem.h"
#include "ui/Menu.h"
#include "Shells/ScreenCapture/ScreenGrabber.h"
#include "Shells/Hosting/ShellData.h"
#include "Shells/Wallpaper/Wallpaper.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Hosting/ShellHost.h"
#include "Shells/Hosting/ShellWindow.h"
#include "Shells/Hosting/WindowRenderer.h"
#include "toolkit_host/SurfaceHost.h"
#include "ui/Bitmap.h"
#include "platform/EmbeddedWindow.h"
#include "ui/FrameClient.h"
#include "ui/Painter.h"
#include "ui/View.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

using namespace tilanux;
using namespace tilanux::render;

namespace {

const base::Rect kOutput(0, 0, 400, 200);

class Fill : public ui::View
{
public:
    explicit Fill(ui::Color color)
        : m_color(color)
    {
    }

    void setColor(ui::Color color)
    {
        m_color = color;
        requestPaint();
    }

    void paint(ui::Painter &painter) override { painter.fillRect(localRect(), m_color); }

private:
    ui::Color m_color;
};

class ShellGpuPixels : public testing::TestWithParam<double>
{
protected:
    void SetUp() override { start(kOutput); }

    void start(const base::Rect &bounds, base::dbus::Connection *bus = nullptr)
    {
        renderer = EglRendererTestAccess::create();
        ASSERT_TRUE(renderer);
        native = base::Size(base::roundToInt(bounds.width() * scale()),
                            base::roundToInt(bounds.height() * scale()));
        const EGLint attributes[] = {EGL_WIDTH, native.width(), EGL_HEIGHT, native.height(),
                                     EGL_NONE};
        const auto surface =
                eglCreatePbufferSurface(renderer->eglDisplay(), renderer->eglConfig(), attributes);
        ASSERT_NE(surface, EGL_NO_SURFACE);
        target = std::make_unique<EglRenderTarget>(renderer->eglDisplay(), surface, nullptr, native);

        compositor.setOutputScale(
                *compositor::OutputScale::fromNumerator(uint32_t(scale() * 120)));
        manager.setOutputBounds(bounds);
        shell::ShellEnvironment environment {&compositor, &manager, &seat, bus};
        environment.createUtilityStackToken = utilityStackTokens;
        shell = std::make_unique<shell::Shell>(environment);
    }

    void TearDown() override
    {
        if (renderer && target) {
            ASSERT_TRUE(renderer->beginFrame(target.get()));
            shell.reset();
            // Skia's objects go with the context current.
            embedded::PanelTexture(nullptr).releaseRenderResources();
            renderer->endFrame();
        }
        shell.reset();
        seat.shutdown();
        if (renderer && target)
            renderer->releaseTarget(target.get());
        target.reset();
        renderer.reset();
    }

    double scale() const { return GetParam(); }

    ui::Bitmap frame()
    {
        renderer->setOutputContext({"out", kOutput, native, scale(), 0, ++frameCount});
        renderer->frameTime = 1000.0 * double(frameCount);
        EXPECT_TRUE(renderer->beginFrame(target.get()));
        const ui::Bitmap image = renderer->captureFrame([&] {
            renderer->clear({0, 0, 0, 0});
            compositor.updateTextures(*renderer);
            for (shell::ShellWindow *window : shell->windows()) {
                scene::SurfaceNode *node = window->surface()->node();
                if (node->texture())
                    renderer->drawTextureMapped(node->texture(), window->drawnBounds(), 1.0f,
                                                base::AffineTransform());
            }
        });
        renderer->cancelFrame();
        return image.converted(ui::Bitmap::Format::Rgba8888Premultiplied);
    }

    uint32_t pixelAt(const ui::Bitmap &image, const base::Point &logical) const
    {
        const uint8_t *pixel = image.constScanLine(base::roundToInt(logical.y() * scale()))
                + size_t(base::roundToInt(logical.x() * scale())) * 4;
        return uint32_t(pixel[3]) << 24 | uint32_t(pixel[0]) << 16 | uint32_t(pixel[1]) << 8
                | pixel[2];
    }

    std::unique_ptr<EglRenderer> renderer;
    std::unique_ptr<EglRenderTarget> target;
    base::Size native;
    uint64_t frameCount = 0;
    scene::Scene scene;
    scene::Node *surfaces = scene.root()->addChild(std::make_unique<scene::Node>("surfaces"));
    compositor::Compositor compositor {surfaces};
    input::Seat seat {&compositor};
    wm::WindowManager manager {&compositor, &seat};
    // Set before start() by fixtures with an xdg-activation global.
    std::function<std::string()> utilityStackTokens;
    std::unique_ptr<shell::Shell> shell;
};

} // namespace

TEST_P(ShellGpuPixels, WindowsRenderOnTheGpuInOnePassAndOnlyWhatChanged)
{
    shell::ShellWindow panel(shell.get(), wm::WindowRole::Panel);
    auto red = std::make_unique<Fill>(ui::Color::rgb(0xff0000));
    panel.setContentView(std::move(red));
    panel.setGeometry(base::Rect(0, 0, 200, 40));
    panel.show();
    shell::ShellWindow osd(shell.get(), wm::WindowRole::Osd);
    auto blue = std::make_unique<Fill>(ui::Color::rgb(0x0000ff));
    Fill *osdFill = blue.get();
    osd.setContentView(std::move(blue));
    osd.setGeometry(base::Rect(300, 100, 100, 50));
    osd.show();
    EXPECT_EQ(scale(), panel.scale());

    const uint64_t passes = shell->renderer()->passCount();
    ui::Bitmap image = frame();
    EXPECT_EQ(passes + 1, shell->renderer()->passCount());
    EXPECT_EQ(2u, shell->renderer()->lastPass().size());
    EXPECT_TRUE(panel.lastFrameOnGpu());
    EXPECT_TRUE(osd.lastFrameOnGpu());
    auto *texture = dynamic_cast<GlTexture *>(osd.surface()->node()->texture());
    ASSERT_NE(nullptr, texture);
    EXPECT_EQ(base::Size(base::roundToInt(100 * scale()), base::roundToInt(50 * scale())),
              texture->size());
    EXPECT_EQ(0xffff0000u, pixelAt(image, {100, 20}));
    EXPECT_EQ(0xff0000ffu, pixelAt(image, {350, 125}));
    EXPECT_EQ(0u, pixelAt(image, {250, 20}));

    osdFill->setColor(ui::Color::rgb(0x00ff00));
    image = frame();
    ASSERT_EQ(1u, shell->renderer()->lastPass().size());
    EXPECT_EQ(&osd, shell->renderer()->lastPass().front());
    EXPECT_EQ(texture, osd.surface()->node()->texture());
    EXPECT_EQ(0xff00ff00u, pixelAt(image, {350, 125}));
    EXPECT_EQ(0xffff0000u, pixelAt(image, {100, 20}));

    osd.setSize(base::Size(120, 60));
    osdFill->setColor(ui::Color::rgb(0xffffff));
    panel.window()->contentView()->requestPaint();
    image = frame();
    EXPECT_EQ(2u, shell->renderer()->lastPass().size());
    EXPECT_EQ(0xffffffffu, pixelAt(image, {390, 150}));
    EXPECT_EQ(0xffff0000u, pixelAt(image, {100, 20}));
}

TEST_P(ShellGpuPixels, APopupGrowingInItsOwnFrameShowsItsNewSizeInThatFrame)
{
    class Step : public ui::FrameClient
    {
    public:
        using ui::FrameClient::FrameClient;

        void start() { startTicking(); }

        std::function<void()> onTick;

    protected:
        void tick(uint64_t) override
        {
            stopTicking();
            onTick();
        }
    };

    shell::ShellWindow panel(shell.get(), wm::WindowRole::Panel);
    panel.setContentView(std::make_unique<Fill>(ui::Color::rgb(0xff0000)));
    panel.setGeometry(base::Rect(0, 0, 400, 20));
    panel.show();
    ui::PopupPlacement placement;
    placement.anchorRect = {100, 20, 1, 1};
    placement.anchor = ui::PopupAnchor::TopLeft;
    placement.gravity = ui::PopupAnchor::BottomRight;
    placement.flipX = placement.flipY = placement.slide = false;
    std::unique_ptr<ui::Window> popup = ui::Window::createPopup(panel.window(), placement, false);
    auto content = std::make_unique<Fill>(ui::Color::rgb(0x0000ff));
    Fill *fill = content.get();
    popup->setContentView(std::move(content));
    popup->resize({100, 40});
    popup->show();
    shell::ShellWindow *window = shell->host()->windowFor(static_cast<ui::EmbeddedWindow *>(popup.get()));
    ASSERT_NE(nullptr, window);
    window->setBackgroundBlur(base::Rect(0, 0, 100, 40), 8);
    ui::Bitmap image = frame();
    EXPECT_TRUE(window->lastFrameOnGpu());
    EXPECT_EQ(0xff0000ffu, pixelAt(image, {150, 50}));
    EXPECT_EQ(0u, pixelAt(image, {150, 90}));

    Step step(popup.get());
    step.onTick = [&] {
        popup->resize({100, 80});
        fill->setColor(ui::Color::rgb(0x00ff00));
        window->setBackgroundBlur(base::Rect(0, 0, 100, 80), 8);
    };
    step.start();
    image = frame();
    EXPECT_TRUE(window->lastFrameOnGpu());
    EXPECT_EQ(base::Rect(100, 20, 100, 80), window->geometry());
    EXPECT_EQ(base::Size(base::roundToInt(100 * scale()), base::roundToInt(80 * scale())),
              window->surface()->node()->texture()->size());
    EXPECT_EQ(base::Rect(0, 0, 100, 80), window->surface()->backgroundBlurRect());
    EXPECT_EQ(0xff00ff00u, pixelAt(image, {150, 30}));
    EXPECT_EQ(0xff00ff00u, pixelAt(image, {150, 90}));
    popup.reset();
}

INSTANTIATE_TEST_SUITE_P(Scales, ShellGpuPixels, testing::Values(1.0, 1.5));

namespace {

class CompositionPixels : public ShellGpuPixels
{
protected:
    base::Rect bounds {0, 0, scale() == 1 ? 1024 : 1366, 768};
    base::dbus::Connection *bus = nullptr;

    void SetUp() override
    {
        shell::setShellDataDirectoryForTesting(TILANUX_SOURCE_DIR "/data/shell");
        scene.setSize(bounds.size());
        bus = base::dbus::Connection::session(core::mainLoop());
        ASSERT_NE(bus, nullptr);
        start(bounds, bus);
    }

    void checkNames(bool shared, bool desktop)
    {
        base::dbus::Proxy daemon(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus");
        const auto check = [&](const std::string &name, bool expected) {
            SCOPED_TRACE(name);
            bool owned = false;
            ASSERT_TRUE(daemon.call("NameHasOwner", name).read(owned));
            EXPECT_EQ(owned, expected);
            if (expected) {
                std::string owner;
                ASSERT_TRUE(daemon.call("GetNameOwner", name).read(owner));
                EXPECT_EQ(owner, bus->uniqueName());
            }
        };
        // Clipboard history is the session's, kept across presentations.
        for (const char *name : {"org.tilanux.MenuBar", "com.canonical.AppMenu.Registrar",
                                 "org.freedesktop.Notifications", "org.tilanux.Notification",
                                 "org.tilanux.Screenshot", "org.tilanux.Osd", "org.tilanux.ClipboardHistory"})
            check(name, shared);
        for (const char *name : {"org.tilanux.Dock", "org.tilanux.Launchpad"})
            check(name, desktop);
    }

    void TearDown() override
    {
        ShellGpuPixels::TearDown();
        if (bus)
            checkNames(false, false);
        ui::Theme::setCurrent(ui::Theme::light());
    }

    // `live` starts in the installation presentation, as on the live medium.
    shell::ShellComposition *compose(bool live)
    {
        shell::ScreenCaptureServices services;
        services.selection = seat.selection();
        auto *composition = shell->addComponent(std::make_unique<shell::ShellComposition>(
                *shell, std::move(services), live, true));
        if (live)
            composition->bar().setInputSource(input::KeyboardSettings().layout());
        shell::Wallpaper::Background background;
        background.path = TILANUX_SOURCE_DIR "/../../Resources/Wallpapers/sources/default.jpg";
        composition->wallpaper().setBackground(background);
        return composition;
    }

    int count(wm::WindowRole role) const
    {
        const auto &windows = shell->windows();
        return int(std::count_if(windows.begin(), windows.end(), [role](const auto *window) {
            return window->role() == role;
        }));
    }

    void capture(const std::string &name)
    {
        // Exercise the true first frame. For later snapshots, advance the
        // compositor clock through the open and close animation first.
        if (name != "first-frame") {
            for (int pass = 0; pass < 2; ++pass) {
                test::processPendingEvents();
                renderer->setOutputContext({"out", bounds, native, scale(), 0, ++frameCount});
                renderer->frameTime = 1000.0 * double(frameCount);
                compositor.frameStarted(renderer->frameTime);
                ASSERT_TRUE(renderer->beginFrame(target.get()));
                compositor.updateTextures(*renderer);
                scene.render(*renderer);
                renderer->cancelFrame();
            }
        }
        test::processPendingEvents();
        renderer->setOutputContext({"out", bounds, native, scale(), 0, ++frameCount});
        renderer->frameTime = 1000.0 * double(frameCount);
        compositor.frameStarted(renderer->frameTime);
        ASSERT_TRUE(renderer->beginFrame(target.get()));
        const ui::Bitmap image = renderer->captureFrame([&] {
            compositor.updateTextures(*renderer);
            scene.render(*renderer);
        });
        renderer->cancelFrame();
        ASSERT_FALSE(image.isNull());
        EXPECT_EQ(image.size(), native);
        EXPECT_TRUE(image.savePng("composition-" + name + "-" + std::to_string(int(scale() * 100)) + ".png"));
    }
};

TEST_P(CompositionPixels, DesktopViewsAreOptionalAndAddedOnlyOnce)
{
    auto *composition = compose(true);
    checkNames(true, false);
    auto *bar = &composition->bar();
    ASSERT_TRUE(test::runUntil([&] { return composition->wallpaper().isJudged(); }, std::chrono::seconds(15)));
    EXPECT_EQ(composition->desktop(), nullptr);
    EXPECT_EQ(bar->tray(), nullptr);
    EXPECT_EQ(bar->statusItems(), nullptr);
    EXPECT_EQ(bar->volumeIcon(), nullptr);
    EXPECT_EQ(bar->bluetoothIcon(), nullptr);
    EXPECT_EQ(count(wm::WindowRole::Panel), 1);
    EXPECT_EQ(count(wm::WindowRole::Dock), 0);
    EXPECT_EQ(count(wm::WindowRole::Launchpad), 0);
    EXPECT_EQ(count(wm::WindowRole::Picker), 0);
    const int height = shell::MenuBarWindow::kInstallationHeight;
    ASSERT_NE(shell->output({}), nullptr);
    EXPECT_EQ(shell->workArea(*shell->output({})), base::Rect(0, height, bounds.width(), bounds.height() - height));
    capture("installation");
    auto &menus = composition->menus();
    // No Utilities dropdown: a Terminal heading of its own, then Window.
    ASSERT_EQ(menus.model().rows().size(), 3u);
    EXPECT_EQ(menus.model().rows()[1].kind, shell::AppMenusModel::Kind::Command);
    EXPECT_EQ(menus.model().rows()[1].title, "Terminal");
    EXPECT_EQ(menus.model().rows()[2].kind, shell::AppMenusModel::Kind::Windows);
    menus.open(2, true);
    ASSERT_EQ(menus.currentIndex(), 2);
    capture("windows");
    menus.step(1);
    EXPECT_EQ(menus.currentIndex(), 0);
    menus.close();
    menus.open(0);
    capture("power");
    menus.close();
    menus.model().setBusy(true);
    menus.open(0, true);
    capture("power-busy");
    menus.close();
    menus.model().setBusy(false);
    EXPECT_TRUE(manager.popupGrabs().empty());
    ui::Theme::setCurrent(ui::Theme::dark());
    menus.open(2, true);
    capture("windows-dark");
    menus.close();
    ui::Theme::setCurrent(ui::Theme::light());

    // With no installer the live boot commits the recovery surface in its place.
    ASSERT_TRUE(test::runUntil([&] { return composition->readyForStartup(); }, std::chrono::seconds(20)));
    EXPECT_EQ(composition->transition().state(), shell::PresentationState::InstallationActive);
    composition->transition().tryDesktop();
    ASSERT_TRUE(test::runUntil([&] { return composition->desktop() != nullptr; }, std::chrono::seconds(15)));
    auto &desktop = *composition->desktop();
    composition->transition().tryDesktop();
    EXPECT_EQ(&desktop, composition->desktop());
    EXPECT_EQ(composition->transition().state(), shell::PresentationState::DesktopActive);
    checkNames(true, true);
    EXPECT_EQ(bar, &composition->bar());
    EXPECT_EQ(count(wm::WindowRole::Panel), 1);
    EXPECT_EQ(count(wm::WindowRole::Dock), 1);
    EXPECT_EQ(count(wm::WindowRole::Launchpad), 1);
    EXPECT_EQ(count(wm::WindowRole::Picker), 1);
    ASSERT_TRUE(test::runUntil([&] {
        auto dock = desktop.captureDock();
        return dock && !dock->geometry.isEmpty() && shell->workArea(*shell->output({})).bottom() < bounds.bottom();
    }));
    EXPECT_FALSE(bar->installation());
    EXPECT_NE(bar->tray(), nullptr);
    EXPECT_NE(bar->statusItems(), nullptr);
    EXPECT_EQ(shell->workArea(*shell->output({})).y(), shell::MenuBarWindow::kHeight);
    capture("desktop");
}

class DisplayChanges : public CompositionPixels
{
protected:
    display::DisplayManager displays;

    void SetUp() override
    {
        bounds = {0, 0, 1920, 1080};
        CompositionPixels::SetUp();
        manager.setDisplayManager(&displays);
    }

    void TearDown() override
    {
        CompositionPixels::TearDown();
        manager.setDisplayManager(nullptr);
    }
};

TEST_P(DisplayChanges, RemovingPrimaryDismissesMenusAndTransfersReservation)
{
    const auto screen = [](const char *name) {
        display::DisplaySnapshot result;
        result.sessionId = display::DisplayId(name);
        result.persistentKey = "edid-" + std::string(name);
        result.portKey = "port-" + std::string(name);
        result.connectorName = name;
        result.devicePath = "/dev/dri/card0";
        result.physicalSizeMm = {300, 340};
        result.modes = {{{960, 1080}, 60000, 148500, 1060, 1130, 0, "mode", true}};
        result.currentMode = result.modes.front();
        return result;
    };
    auto a = screen("a");
    auto b = screen("b");
    b.modes.push_back({bounds.size(), 60000, 148500, 2020, 1130, 0, "wide", false});
    const base::Rect left(0, 0, 960, 1080), right(960, 0, 960, 1080);
    const auto logical = [](const display::DisplaySnapshot &screen, base::Rect rect, bool primary) {
        return display::LogicalDisplay {screen.sessionId, {screen.sessionId}, screen.connectorName,
                                        rect, rect, {}, display::DisplayRotation::Normal, primary};
    };
    ASSERT_TRUE(displays.installHardware({"instance", "seat0", 1, {a, b}}));
    ASSERT_TRUE(displays.installApplied({"instance", 1, 1, {}, {logical(a, left, true), logical(b, right, false)},
                                        {{b.sessionId, a.sessionId, display::LayoutEdge::Right, 0}}}));
    auto *composition = compose(true);
    ASSERT_TRUE(test::runUntil([&] { return composition->wallpaper().isJudged(); }, std::chrono::seconds(15)));
    ASSERT_EQ(shell->outputs().size(), 2u);
    const int height = shell::MenuBarWindow::kInstallationHeight;
    EXPECT_EQ(shell->workArea(*shell->output("a")), left.adjusted(0, height, 0, 0));
    EXPECT_EQ(shell->workArea(*shell->output("b")), right);
    auto &menus = composition->menus();
    menus.open(2, true);
    capture("dual-output");
    ASSERT_TRUE(menus.openMenu() && menus.openMenu()->window());
    auto *popup = shell->host()->windowFor(static_cast<ui::EmbeddedWindow *>(menus.openMenu()->window()));
    ASSERT_TRUE(popup && popup->wmWindow());
    const auto *heading = menus.entry(2);
    ASSERT_TRUE(heading);
    const auto anchor = heading->mapToWindow({heading->leftInset(), heading->geometry().height});
    EXPECT_EQ(popup->wmWindow()->bounds().x(), base::roundToInt(anchor.x));
    EXPECT_EQ(popup->wmWindow()->bounds().y(), height);
    ASSERT_FALSE(manager.popupGrabs().empty());
    b.currentMode = b.modes.back();
    ASSERT_TRUE(displays.installHardware({"instance", "seat0", 2, {b}}));
    ASSERT_TRUE(displays.installApplied({"instance", 2, 2, {}, {logical(b, bounds, true)}, {}}));
    capture("after-unplug");
    EXPECT_TRUE(manager.popupGrabs().empty());
    EXPECT_EQ(menus.currentIndex(), -1);
    ASSERT_EQ(shell->outputs().size(), 1u);
    EXPECT_EQ(shell->outputs().front().name, "b");
    EXPECT_EQ(shell->workArea(shell->outputs().front()), bounds.adjusted(0, height, 0, 0));
    EXPECT_EQ(count(wm::WindowRole::Panel), 1);
    EXPECT_EQ(count(wm::WindowRole::Dock), 0);
    menus.open(2, true);
    capture("after-unplug-windows");
    EXPECT_EQ(menus.currentIndex(), 2);
    menus.close();
    EXPECT_TRUE(manager.popupGrabs().empty());
}

INSTANTIATE_TEST_SUITE_P(Standard, DisplayChanges, testing::Values(1.0));

// Run in the disposable component container with the native clients installed.
class LiveClients : public CompositionPixels
{
protected:
    backend::HeadlessBackend clock {&compositor, 1};
    input::InputManager inputManager {&seat};
    wayland::Server server;
    // The stand-in authorization prompt is trusted as the session's polkit
    // agent is, so it maps in the System scope over either presentation.
    static std::vector<std::string> systemDialogClients()
    {
        const char *prompt = std::getenv("TILANUX_TEST_AUTH_DIALOG");
        return prompt ? std::vector<std::string> {prompt} : std::vector<std::string> {};
    }
    wayland::ExecutableSecurityDelegate security {{}, {}, systemDialogClients(), false};
    wayland::ProtocolGlobals globals {{&server, &compositor, &seat, &inputManager, &manager,
                                       nullptr, surfaces, &security}};
    display::DisplayManager displays;
    compositor::Output output;
    wl_global *global = nullptr;

    void SetUp() override
    {
        if (!std::getenv("TILANUX_TEST_LIVE_CLIENTS"))
            GTEST_SKIP() << "Requires the isolated live component test container";
        ASSERT_TRUE(std::filesystem::exists("/run/live/medium"));
        display::DisplaySnapshot physical;
        physical.sessionId = display::DisplayId("a");
        physical.persistentKey = "edid-a";
        physical.portKey = "port-a";
        physical.connectorName = "a";
        physical.devicePath = "/dev/dri/card0";
        physical.physicalSizeMm = {600, 340};
        physical.modes = {{bounds.size(), 60000, 148500, bounds.width() + 100, bounds.height() + 50, 0, "mode", true}};
        physical.currentMode = physical.modes.front();
        ASSERT_TRUE(displays.installHardware({"instance", "seat0", 1, {physical}}));
        output.name = "out";
        const display::LogicalDisplay logical {physical.sessionId, {physical.sessionId}, output.name,
                                               bounds, bounds, output.scale, display::DisplayRotation::Normal, true};
        ASSERT_TRUE(displays.installApplied({"instance", 1, 1, {}, {logical}, {}}));
        manager.setDisplayManager(&displays);
        // As the compositor issues them: windows activated with one join the
        // utility stack over the installer.
        utilityStackTokens = [this] {
            wayland::WaylandXdgActivation *activation = globals.xdgActivation();
            return activation ? activation->createShellToken(wayland::ShellTokenUse::JoinUtilityStack)
                              : std::string();
        };
        CompositionPixels::SetUp();
        inputManager.setBounds(bounds.size());
        ASSERT_TRUE(server.addSocket());
        ASSERT_TRUE(server.start());
        ASSERT_TRUE(globals.initialize());
        output.pixelSize = native;
        output.refreshMilliHz = 60000;
        global = wayland::createOutputGlobal(server.display(), &output);
        ASSERT_TRUE(global);
        clock.startClock();
        ASSERT_EQ(setenv("EGL_PLATFORM", "wayland", 1), 0);
        ASSERT_EQ(setenv("WAYLAND_DISPLAY", server.socketName().c_str(), 1), 0);
    }

    void TearDown() override
    {
        if (global) {
            wl_display_destroy_clients(server.display());
            wayland::removeOutputGlobal(global);
            globals.shutdown();
            setenv("EGL_PLATFORM", "surfaceless", 1);
            unsetenv("WAYLAND_DISPLAY");
        }
        if (shell)
            CompositionPixels::TearDown();
        manager.setDisplayManager(nullptr);
    }

    bool recovered()
    {
        const auto ids = shell->taskWindows().windows();
        return ids.size() == 1 && shell->taskWindows().window(ids.front())->skipTaskbar;
    }

    size_t desktopCount() const
    {
        const auto &windows = manager.windows();
        return size_t(std::count_if(windows.begin(), windows.end(), [](const wm::Window *window) {
            return window->role() == wm::WindowRole::Desktop;
        }));
    }

    // The process's top-level window, mapped or not.
    wm::Window *mainWindowOf(const base::Process &process) const
    {
        for (wm::Window *window : manager.windows()) {
            if (process.isRunning() && window->processId() == process.pid() && window->role() == wm::WindowRole::Normal
                && !window->isPopup() && !window->transientParent())
                return window;
        }
        return nullptr;
    }

    size_t mainWindowCount(const base::Process &process) const
    {
        const auto &windows = manager.windows();
        return size_t(std::count_if(windows.begin(), windows.end(), [&](const wm::Window *window) {
            return window->processId() == process.pid() && window->role() == wm::WindowRole::Normal
                    && !window->isPopup() && !window->transientParent();
        }));
    }

    bool desktopHidden() const
    {
        const auto &windows = manager.windows();
        return std::none_of(windows.begin(), windows.end(), [](const wm::Window *window) {
            return window->role() == wm::WindowRole::Desktop && window->isInActivePresentation();
        });
    }

    bool active(const base::Process &process)
    {
        auto &windows = shell->taskWindows();
        auto *window = windows.window(windows.activeWindow());
        return window && window->pid == process.pid() && window->mainMenu;
    }

    void startFiles(base::Process &files)
    {
        int pair[2];
        ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, pair), 0);
        auto *client = globals.privileged()->adoptShellConnection(pair[0]);
        files.setInheritedFd(pair[1]);
        const bool started = client && files.start("tilanux-filemanager", {"--daemon", "--desktop-socket",
                                                         std::to_string(base::Process::kInheritedFd)});
        close(pair[1]);
        ASSERT_TRUE(started);
    }
};

TEST_P(LiveClients, InstallerUtilitiesAndHandoff)
{
    using namespace std::chrono_literals;
    auto *composition = compose(true);
    base::Process installer, utility, files;
    for (auto *process : {&installer, &utility, &files})
        process->setOutputForwarded(true);
    std::vector<std::string> exits;
    const std::pair<base::Process *, const char *> named[] {{&installer, "installer"}, {&utility, "utility"},
                                                            {&files, "files"}};
    for (const auto &entry : named) {
        const char *label = entry.second;
        entry.first->onFinished = [&exits, label](int code, bool crashed) {
            exits.push_back(std::string(label) + (crashed ? " crashed " : " exited ") + std::to_string(code));
        };
    }
    // What the window manager and the shell hold, for a failed expectation.
    const auto describe = [&] {
        std::ostringstream out;
        out << "presentation " << shell::toString(composition->transition().state()) << ", wallpaper ready "
            << composition->wallpaper().isReady() << ", installer pid "
            << (installer.isRunning() ? installer.pid() : 0);
        for (const auto &exit : exits)
            out << "\n  " << exit;
        for (const wm::Window *window : manager.windows())
            out << "\n  window pid " << window->processId() << " app " << window->applicationId() << " role "
                << int(window->role()) << " scope " << int(window->presentationScope()) << " mapped "
                << window->targetVisibility() << " shown " << window->isInActivePresentation() << " stack "
                << window->isInUtilityStack();
        auto &tasks = shell->taskWindows();
        const auto *current = tasks.window(tasks.activeWindow());
        out << "\n  tasks " << tasks.windows().size() << ", active " << (current ? current->appId : "none")
            << " pid " << (current ? current->pid : 0) << " menu " << bool(current && current->mainMenu);
        return out.str();
    };
    // The component container has no session runtime. This one starts what
    // the shell launches as the supervised runtime would, with the activation
    // token the shell gave: the installer for Retry, and the utilities the
    // installation presentation opens over it.
    using Connection = base::dbus::Connection;
    auto session = Connection::open(Connection::Bus::Session, core::mainLoop());
    ASSERT_TRUE(session);
    base::dbus::Object runtime(session.get(), "/AppRuntime", "org.tilanux.AppRuntime");
    runtime.addMethod("launchCommand", [&](const std::string &id, const std::vector<std::string> &command,
                                           const std::string &, const std::string &token) -> uint32_t {
        EXPECT_TRUE(id == "tilanux-installer" || id == "tilanux-terminal" || id == "tilanux-disk-utility") << id;
        EXPECT_EQ(command, std::vector<std::string> {"/usr/bin/" + id});
        base::Process &process = id == "tilanux-installer" ? installer : utility;
        if (command != std::vector<std::string> {"/usr/bin/" + id} || process.isRunning())
            return 0;
        std::vector<std::string> environment;
        for (char **entry = environ; *entry; ++entry) {
            if (!std::string_view(*entry).starts_with("XDG_ACTIVATION_TOKEN="))
                environment.emplace_back(*entry);
        }
        if (!token.empty())
            environment.push_back("XDG_ACTIVATION_TOKEN=" + token);
        process.setEnvironment(std::move(environment));
        const bool started = process.start(command.front());
        process.setEnvironment({});
        return started ? uint32_t(process.pid()) : 0;
    });
    ASSERT_TRUE(runtime.publish());
    ASSERT_TRUE(session->requestName("org.tilanux.AppRuntime"));
    ASSERT_TRUE(installer.start("tilanux-installer", {"--autostart"}));
    ASSERT_TRUE(test::runUntil([&] { return active(installer) && composition->readyForStartup(); }, 20s)) << describe();
    ASSERT_EQ(count(wm::WindowRole::Dock), 0);
    capture("first-frame");
    auto &menus = composition->menus();
    ASSERT_TRUE(test::runUntil([&] { return menus.model().count() >= 5; }));
    EXPECT_EQ(menus.model().rows()[1].title, "Tilanux Installer");
    menus.open(1, true);
    capture("installer-menu");
    menus.open(2, true);
    capture("edit");
    menus.close();
    if (const auto *prompt = std::getenv("TILANUX_TEST_AUTH_DIALOG")) {
        ASSERT_TRUE(utility.start(prompt));
        auto &tasks = shell->taskWindows();
        // A skip-taskbar prompt takes keyboard focus but leaves the active task unchanged.
        const auto keyboardWindow = [&] { return manager.windowForSurface(seat.focusedSurface()); };
        ASSERT_TRUE(test::runUntil([&] {
            const auto *focused = keyboardWindow();
            return focused && focused->processId() == utility.pid() && focused->skipTaskbar();
        }, 15s));
        EXPECT_TRUE(active(installer));
        capture("authorization");
        inputManager.onKey(std::chrono::steady_clock::now(), KEY_ESC, true);
        inputManager.onKey(std::chrono::steady_clock::now(), KEY_ESC, false);
        ASSERT_TRUE(test::runUntil([&] {
            const auto *focused = keyboardWindow();
            return !utility.isRunning() && active(installer) && focused && focused->processId() == installer.pid();
        }));
        EXPECT_EQ(tasks.windows().size(), 1u);
    }
    // Terminal through the bar's own Terminal heading, over the installer.
    const auto &headings = menus.model().rows();
    const auto heading = std::find_if(headings.begin(), headings.end(), [](const auto &row) {
        return row.kind == shell::AppMenusModel::Kind::Command;
    });
    ASSERT_NE(heading, headings.end());
    menus.model().trigger(size_t(heading - headings.begin()));
    ASSERT_TRUE(test::runUntil([&] { return active(utility); }, 15s)) << describe();
    ASSERT_TRUE(mainWindowOf(utility));
    EXPECT_TRUE(mainWindowOf(utility)->isInUtilityStack());
    ASSERT_TRUE(test::runUntil([&] {
        const auto &rows = menus.model().rows();
        return rows.size() > 1 && rows[1].title == "Terminal";
    }));
    capture("terminal");
    const auto &rows = menus.model().rows();
    const auto window = std::find_if(rows.begin(), rows.end(), [](const auto &row) {
        return row.kind == shell::AppMenusModel::Kind::Windows;
    });
    ASSERT_NE(window, rows.end());
    menus.open(int(window - rows.begin()), true);
    capture("terminal-windows");
    menus.close();
    utility.terminate();
    ASSERT_TRUE(test::runUntil([&] { return active(installer) && !utility.isRunning(); }));
    if (std::filesystem::exists("/usr/bin/tilanux-disk-utility")) {
        // Started without the shell's token it is a desktop application:
        // out of view, below nothing, never above the installer.
        ASSERT_TRUE(utility.start("tilanux-disk-utility"));
        ASSERT_TRUE(test::runUntil([&] {
            const wm::Window *started = mainWindowOf(utility);
            return started && started->targetVisibility();
        }, 15s));
        EXPECT_FALSE(mainWindowOf(utility)->isInActivePresentation());
        EXPECT_FALSE(mainWindowOf(utility)->isInUtilityStack());
        EXPECT_TRUE(active(installer));
        capture("disk-utility-untrusted");
        utility.terminate();
        ASSERT_TRUE(test::runUntil([&] { return active(installer) && !utility.isRunning(); }));
    }
    if (std::filesystem::exists("/usr/bin/tilanux-disk-utility")) {
        // Exercise the chooser itself and verify the previous keyboard target
        // by opening the quit sheet after the utility releases focus.
        const auto key = [&](uint32_t code) {
            inputManager.onKey(std::chrono::steady_clock::now(), code, true);
            inputManager.onKey(std::chrono::steady_clock::now(), code, false);
        };
        key(KEY_ENTER);
        key(KEY_DOWN);
        key(KEY_DOWN);
        key(KEY_ENTER);
        auto &tasks = shell->taskWindows();
        ASSERT_TRUE(test::runUntil([&] {
            const auto *current = tasks.window(tasks.activeWindow());
            return current && current->appId == "tilanux-disk-utility";
        }, 15s)) << describe();
        ASSERT_TRUE(mainWindowOf(utility));
        EXPECT_TRUE(mainWindowOf(utility)->isInUtilityStack());
        capture("chooser-disk-utility");
        tasks.close(tasks.activeWindow());
        ASSERT_TRUE(test::runUntil([&] { return active(installer) && tasks.windows().size() == 1; }, 15s));
        capture("chooser-restored");
        tasks.close(tasks.activeWindow());
        ASSERT_TRUE(test::runUntil([&] { return tasks.windows().size() == 2; }));
        capture("chooser-quit");
        key(KEY_ESC);
        ASSERT_TRUE(test::runUntil([&] { return active(installer) && tasks.windows().size() == 1; }));
    }
    installer.terminate();
    ASSERT_TRUE(test::runUntil([&] { return !installer.isRunning() && composition->readyForStartup()
                                         && recovered(); }));
    capture("recovery");
    ui::Theme::setCurrent(ui::Theme::dark());
    capture("recovery-dark");
    ui::Theme::setCurrent(ui::Theme::light());
    // The real Retry command starts the installer through the runtime.
    inputManager.onKey(std::chrono::steady_clock::now(), KEY_SPACE, true);
    inputManager.onKey(std::chrono::steady_clock::now(), KEY_SPACE, false);
    ASSERT_TRUE(test::runUntil([&] { return active(installer) && composition->readyForStartup(); }, 15s)) << describe();
    capture("reopened");
    const auto attempt = [&] {
        return bus->emitSignal("/LiveShell", "org.tilanux.LiveShell", "TryRequested");
    };
    ASSERT_TRUE(attempt());
    ASSERT_TRUE(test::runUntil([&] { return shell->taskWindows().windows().size() > 1; }, 15s)) << describe();
    ASSERT_FALSE(composition->desktop());
    capture("handoff-failed");
    installer.terminate();
    ASSERT_TRUE(test::runUntil([&] { return !installer.isRunning() && recovered(); }));
    startFiles(files);
    ASSERT_TRUE(installer.start("tilanux-installer"));
    ASSERT_TRUE(test::runUntil([&] { return active(installer) && composition->readyForStartup(); }, 15s)) << describe();
    ASSERT_TRUE(attempt());
    ASSERT_TRUE(test::runUntil([&] { return composition->desktop() != nullptr; }, 15s)) << describe();
    ASSERT_EQ(count(wm::WindowRole::Panel), 1);
    ASSERT_EQ(count(wm::WindowRole::Dock), 1);
    EXPECT_EQ(desktopCount(), 1u);
    // The installer outlives Try Tilanux: one process, its window suspended
    // out of the desktop and out of its task tracking.
    const pid_t installerPid = installer.pid();
    test::runFor(2s);
    ASSERT_TRUE(installer.isRunning());
    EXPECT_EQ(installer.pid(), installerPid);
    ASSERT_TRUE(mainWindowOf(installer));
    EXPECT_FALSE(mainWindowOf(installer)->isInActivePresentation());
    EXPECT_FALSE(active(installer));
    for (const auto id : shell->taskWindows().windows())
        EXPECT_NE(shell->taskWindows().window(id)->pid, installerPid);
    capture("handoff");
    files.terminate();
    ASSERT_TRUE(test::runUntil([&] { return !files.isRunning() && desktopCount() == 0; }));
    startFiles(files);
    ASSERT_TRUE(test::runUntil([&] { return desktopCount() == 1; }, 15s));
    // Launched again from the desktop, the running installer restores the
    // installation presentation: the same process and window, no second
    // installer, the desktop out of view.
    base::Process duplicate;
    duplicate.setOutputForwarded(true);
    ASSERT_TRUE(duplicate.start("tilanux-installer"));
    ASSERT_TRUE(test::runUntil([&] {
        return !duplicate.isRunning() && active(installer)
                && composition->transition().state() == shell::PresentationState::InstallationActive
                && count(wm::WindowRole::Dock) == 0 && desktopHidden();
    }, 15s)) << describe();
    EXPECT_EQ(installer.pid(), installerPid);
    EXPECT_EQ(composition->desktop(), nullptr);
    ASSERT_TRUE(mainWindowOf(installer));
    EXPECT_TRUE(mainWindowOf(installer)->isInActivePresentation());
    EXPECT_EQ(mainWindowCount(installer), 1u);
    capture("desktop-relaunch");
    // Started again while it is shown, it is only brought forward.
    ASSERT_TRUE(duplicate.start("tilanux-installer"));
    ASSERT_TRUE(test::runUntil([&] { return !duplicate.isRunning() && active(installer); }));
    EXPECT_EQ(installer.pid(), installerPid);
    EXPECT_EQ(composition->transition().state(), shell::PresentationState::InstallationActive);
    EXPECT_EQ(count(wm::WindowRole::Dock), 0);
    session->releaseName("org.tilanux.AppRuntime");
}

INSTANTIATE_TEST_SUITE_P(Integration, LiveClients, testing::Values(1.0));

class DesktopStartup : public CompositionPixels
{
protected:
    void SetUp() override
    {
        bounds = {0, 0, 1920, 1080};
        CompositionPixels::SetUp();
        ui::Theme::setCurrent(ui::Theme::dark());
    }
};

TEST_P(DesktopStartup, DirectDesktopLaunch)
{
    auto *composition = compose(false);
    auto *desktop = composition->desktop();
    ASSERT_NE(desktop, nullptr);
    checkNames(true, true);
    ASSERT_TRUE(test::runUntil([&] {
        return composition->wallpaper().isJudged() && desktop->captureDock().has_value();
    }, std::chrono::seconds(15)));
    EXPECT_EQ(count(wm::WindowRole::Panel), 1);
    EXPECT_EQ(count(wm::WindowRole::Dock), 1);
    capture("desktop-dark");
    auto launcher = std::find_if(shell->windows().begin(), shell->windows().end(), [](const auto *window) {
        return window->role() == wm::WindowRole::Launchpad;
    });
    ASSERT_NE(launcher, shell->windows().end());
    auto *window = *launcher;
    desktop->toggleLaunchpad();
    EXPECT_TRUE(window->isShown());
    desktop->toggleLaunchpad();
    EXPECT_FALSE(window->isShown());
}

INSTANTIATE_TEST_SUITE_P(Standard, DesktopStartup, testing::Values(1.0));
INSTANTIATE_TEST_SUITE_P(Scales, CompositionPixels, testing::Values(1.0, 1.5, 2.0));

} // namespace
