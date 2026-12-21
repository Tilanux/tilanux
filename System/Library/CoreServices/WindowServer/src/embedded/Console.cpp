// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "embedded/Console.h"

#include <csignal>
#include <linux/input-event-codes.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <unistd.h>
#include <wayland-server-core.h>

#include "backend/DisplaySeat.h"
#include "backend/drm/DRMBackend.h"
#include "backend/session/LibseatSession.h"
#include "base/EventLoop.h"
#include "base/I18n.h"
#include "base/Locale.h"
#include "base/ThreadPool.h"
#include "base/Timer.h"
#include "base/UUID.h"
#include "compositor/Compositor.h"
#include "compositor/Output.h"
#include "core/MainLoop.h"
#include "core/ScopedFd.h"
#include "cursor/Cursor.h"
#include "cursor/OutputCursorRouter.h"
#include "display/DisplayManager.h"
#include "display/DisplayRuntime.h"
#include "display/DisplayTopologyCoordinator.h"
#include "embedded/Keyboard.h"
#include "embedded/SurfaceHost.h"
#include "input/EventSink.h"
#include "input/InputManager.h"
#include "input/Seat.h"
#include "platform/EmbeddedWindow.h"
#include "scene/Scene.h"
#include "scene/WallpaperNode.h"
#include "wm/WindowManager.h"

namespace tilanux::embedded {
namespace {
using namespace std::chrono_literals;

class Backdrop final : public scene::Node
{
public:
    Backdrop() : Node("console-backdrop") {}
    Content content() const override { return Content::Translucent; }
    void paint(render::Renderer &renderer, const base::Rect &bounds) const override
    {
        render::GlassParams glass;
        glass.ignoresOpaqueBackdrop = true;
        glass.plainSigma = 16;
        renderer.drawBackgroundBlur(bounds, 0, bounds, glass);
        renderer.fillRect(bounds, {0.01f, 0.02f, 0.04f, 0.33f});
    }
};

class Panel final : public scene::Node, public input::EventSink
{
public:
    Panel(input::Seat &seat, ContentFactory content)
        : Node("console-content"), m_seat(seat), m_window(std::make_unique<ui::EmbeddedWindow>()),
          m_texture(m_window.get())
    {
        m_window->setContentView(content(seat));
        m_window->setActive(true);
        m_window->setKeyboardFocus(true);
        m_window->onRenderRequested = [this] {
            m_dirty = true;
            notifyChanged();
        };
        m_repeat.onTimeout = [this] {
            if (m_focus != m_window->focusView()) {
                m_repeat.stop();
                return;
            }
            m_window->key(embedded::keyEvent(m_seat.xkbTracker(), m_key, true), true);
            m_repeat.start(40ms);
        };
    }

    ~Panel() override
    {
        m_window->onRenderRequested = {};
        m_texture.releaseRenderResources();
        embedded::destroyWindow(m_window);
    }

    void place(const display::LogicalDisplay &display)
    {
        setGeometry(display.bounds);
        m_window->setScale(display.scale.value());
        m_window->setSize({double(display.bounds.width()), double(display.bounds.height())});
        m_dirty = true;
        notifyChanged();
    }

    Content content() const override { return Content::Translucent; }
    void releaseRenderResources() override { m_texture.releaseRenderResources(); }
    void paint(render::Renderer &renderer, const base::Rect &bounds) const override
    {
        if (auto *texture = m_texture.texture(renderer, std::exchange(m_dirty, false)))
            renderer.drawTextureMapped(texture, bounds, 1, base::AffineTransform());
    }

    bool onKey(input::Timestamp, uint32_t code, bool pressed) override
    {
        const auto *xkb = m_seat.xkbTracker();
        if (pressed || m_key == code)
            m_repeat.stop();
        m_window->key(embedded::keyEvent(xkb, code, false), pressed);
        if (pressed && xkb->keyRepeats(code) && code != KEY_ENTER && code != KEY_SPACE) {
            m_focus = m_window->focusView();
            m_key = code;
            m_repeat.start(450ms);
        }
        return true;
    }

    ui::PointF local(const base::PointF &p) const
    {
        return {p.x() - geometry().x(), p.y() - geometry().y()};
    }

    bool onPointerMotion(input::Timestamp, const base::PointF &position) override
    {
        m_window->pointerMove(local(position));
        return true;
    }

    bool onPointerButton(input::Timestamp, const base::PointF &position, uint32_t button, bool pressed) override
    {
        m_window->pointerMove(local(position));
        if (button == BTN_LEFT || button == BTN_RIGHT)
            m_window->pointerButton(button == BTN_LEFT ? ui::MouseButton::Left : ui::MouseButton::Right,
                                    pressed, embedded::toolkitModifiers(m_seat.xkbTracker()));
        return true;
    }

    bool onPointerAxis(input::Timestamp, const base::PointF &, const base::PointF &offset, bool discrete) override
    {
        m_window->scroll({.deltaX = offset.x(), .deltaY = offset.y(), .precise = !discrete});
        return true;
    }
    bool onPointerAxisStop(input::Timestamp, const base::PointF &) override
    {
        m_window->scroll({.precise = true, .stop = true});
        return true;
    }
    bool onTouchDown(input::Timestamp, int32_t id, const base::PointF &p) override
    {
        m_window->touchDown(id, local(p));
        return true;
    }
    bool onTouchMotion(input::Timestamp, int32_t id, const base::PointF &p) override
    {
        m_window->touchMotion(id, local(p));
        return true;
    }
    bool onTouchUp(input::Timestamp, int32_t id) override
    {
        m_window->touchUp(id);
        return true;
    }
    void onTouchCancel(input::Timestamp) override { m_window->touchCancel(); }

private:
    input::Seat &m_seat;
    std::unique_ptr<ui::EmbeddedWindow> m_window;
    mutable embedded::PanelTexture m_texture;
    mutable bool m_dirty = true;
    base::Timer m_repeat{core::mainLoop()};
    ui::View *m_focus = nullptr;
    uint32_t m_key = 0;
};

class Composition
{
public:
    Composition(input::Seat &seat, scene::Node &root, const char *wallpaper, ContentFactory content, void (*presented)())
        : m_wallpapers(root.addChild(std::make_unique<scene::Node>("backgrounds"))),
          m_panel(static_cast<Panel *>(root.addChild(std::make_unique<Panel>(seat, content)))),
          m_wallpaper(wallpaper) {}

    ~Composition()
    {
        m_jobs.clear();
        auto *parent = m_panel->parent();
        parent->removeChild(m_panel);
        parent->removeChild(m_wallpapers);
    }

    void arrange(const display::DisplayManager &manager)
    {
        m_jobs.clear();
        while (!m_wallpapers->children().empty())
            m_wallpapers->removeChild(m_wallpapers->children().back());
        const auto *primary = manager.primaryDisplay();
        m_panel->setVisible(primary != nullptr);
        if (!primary)
            return;
        m_panel->place(*primary);
        for (const auto &display : manager.applied()->logicalDisplays) {
            auto wallpaper = std::make_unique<scene::WallpaperNode>();
            auto *node = wallpaper.get();
            node->setColor({0.09f, 0.18f, 0.27f, 1});
            node->setGeometry(display.bounds);
            m_wallpapers->addChild(std::move(wallpaper));
            m_wallpapers->addChild(std::make_unique<Backdrop>())->setGeometry(display.bounds);
            const double scale = display.scale.value();
            const base::Size size(base::roundToInt(display.bounds.width() * scale),
                                  base::roundToInt(display.bounds.height() * scale));
            m_jobs.push_back(base::ThreadPool::global().run([size, wallpaper = m_wallpaper] {
                const auto image = ui::Bitmap::decodeFile(wallpaper,
                                                          size, ui::Bitmap::Scaling::Cover);
                if (image.isNull())
                    return image;
                return image.copy({(image.width() - size.width()) / 2, (image.height() - size.height()) / 2,
                                   size.width(), size.height()});
            }, [node](const ui::Bitmap &image) { node->setPicture(image); }));
        }
    }
    Panel *panel() const { return m_panel; }

private:
    scene::Node *m_wallpapers;
    Panel *m_panel;
    const char *m_wallpaper;
    std::vector<base::Job> m_jobs;
};

int run(const char *name, const char *wallpaper, ContentFactory content, void (*presented)())
{
    backend::DisplaySeat devices;
    if (!devices.open({}))
        return 1;
    auto *drm = devices.drm();
    std::unique_ptr<wl_display, decltype(&wl_display_destroy)> server(wl_display_create(), wl_display_destroy);
    if (!server)
        return 1;
    scene::Scene scene;
    compositor::Compositor compositor(scene.root());
    input::Seat seat(&compositor);
    input::InputManager input(&seat);
    display::DisplayManager manager;
    wm::WindowManager wm(&compositor, &seat);
    wm.setDisplayManager(&manager);
    embedded::application();
    auto *surface = scene.root()->addChild(std::make_unique<scene::Node>(name));
    Composition shell(seat, *surface, wallpaper, content);
    input.setEventSink(shell.panel());
    cursor::OutputCursorRouter router;
    cursor::Cursor cursor(seat, *scene.root()->addChild(std::make_unique<scene::Node>("cursor")));
    std::vector<compositor::Output> storage(drm->allOutputs().size());
    std::vector<compositor::Output *> models;
    int left = 0;
    for (auto *output : drm->allOutputs()) {
        auto &model = storage.at(models.size());
        model.pixelSize = output->size();
        model.physicalSizeMm = output->physicalSizeMm();
        model.name = output->publicName();
        model.model = output->name();
        model.refreshMilliHz = base::roundToInt(output->refreshRate() * 1000);
        model.nativeContentRect = base::Rect(model.pixelSize);
        model.position = {left, 0};
        left += model.logicalSize().width();
        models.push_back(&model);
    }
    if (models.empty())
        return 1;
    display::DisplayRuntime::initialize(manager, drm, models, base::Uuid::generate().toString(), compositor, input);
    if (!manager.hardware() || !manager.applied())
        return 1;
    std::vector<wl_global *> globals(models.size());
    wl_global *primary = nullptr;
    bool updating = false;
    display::DisplayRuntime runtime(manager, drm, models, globals, primary, server.get(), compositor, input,
                                    wm, scene, cursor, &router, updating);
    runtime.firstPresented = presented;
    display::CallbackNativeDisplayDelegate delegate(*manager.hardware(),
        [&runtime](const auto &config, auto mode) { return runtime.configure(config, mode); },
        [&runtime](const auto &ids, auto state) { return runtime.setPower(ids, state); });
    display::DisplayConfigurationController controller(&manager, &delegate);
    display::DisplayTopologyCoordinator topology(&manager, &delegate, &controller, [&] { return runtime.reprobe(); });
    const auto changed = manager.displaysChanged.connect([&](uint64_t, uint64_t) { shell.arrange(manager); });
    const auto hotplug = drm->outputsInvalidated.connect([&] { topology.invalidate(); });
    const auto active = devices.session()->activeChanged.connect([&](bool enabled) { devices.setInputActive(enabled); });
    scene.root()->setChangeCallback([drm] {
        for (auto *output : drm->allOutputs()) {
            output->noteCompositorChange();
            output->scheduleFrame(backend::DrmOutput::Reason::Scene);
        }
    });
    shell.arrange(manager);
    topology.start();
    int result = 1;
    if (devices.startInput(input)) {
        std::fprintf(stderr, "%s acquired seat and %zu output(s)\n", name, models.size());
        result = core::mainLoop()->run();
    }
    devices.stopInput();
    input.setEventSink(nullptr);
    scene.root()->setChangeCallback({});
    return result;
}
} // namespace

int console(const char *domain, const char *name, const char *wallpaper, ContentFactory content, void (*presented)())
{
    if (geteuid() == 0)
        return 1;
    signal(SIGPIPE, SIG_IGN);
    sigset_t signals;
    sigemptyset(&signals);
    for (int number : {SIGTERM, SIGINT, SIGHUP})
        sigaddset(&signals, number);
    if (sigprocmask(SIG_BLOCK, &signals, nullptr) < 0)
        return 1;
    ScopedFd fd(signalfd(-1, &signals, SFD_NONBLOCK | SFD_CLOEXEC));
    if (!fd.isValid())
        return 1;
    base::Locale::setProcessLocale();
    i18n::setDomain(domain);
    core::MainLoop loop;
    const auto watch = loop.loop().watch(fd.get(), EPOLLIN, [&](uint32_t) { loop.loop().quit(); });
    const int result = run(name, wallpaper, content, presented);
    loop.loop().unwatch(watch);
    return result;
}
} // namespace tilanux::embedded
