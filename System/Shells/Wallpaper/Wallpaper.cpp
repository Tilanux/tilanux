// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Wallpaper/Wallpaper.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "base/DBus.h"
#include "base/Settings.h"
#include "base/Strings.h"
#include "base/URL.h"
#include "compositor/CaptureSource.h"
#include "compositor/Compositor.h"
#include "runtime/MainLoop.h"
#include "runtime/Preferences.h"
#include "render/VideoFrame.h"
#include "Shells/Wallpaper/MotionDecoder.h"
#include "tilanux/powerprofiles/PowerProfiles.h"
#include "tilanux/appearance/Appearance.h"
#include "render/Renderer.h"
#include "ui/Theme.h"
#include "scene/Node.h"
#include "scene/WallpaperNode.h"
#include "wm/overview/OverviewController.h"
#include "wm/Window.h"
#include "wm/WindowState.h"
#include "wm/WindowManager.h"

namespace tilanux::shell {

static const char kDefaultWallpaper[] = "/usr/share/backgrounds/tilanux/default.jpg";
static const char kDefaultBackgroundColor[] = "#2B8ADA";
static constexpr render::Color kBlack {0, 0, 0, 1};
static constexpr size_t kMaxSamples = 8;
static constexpr int kDefaultAnimationDelaySeconds = 30;

// Alpha first; invalid otherwise.
static std::optional<ui::Color> parseColor(std::string_view text)
{
    if (text.empty() || text.front() != '#')
        return std::nullopt;
    text.remove_prefix(1);
    const std::optional<uint64_t> value = base::strings::toNumber<uint64_t>(text, 16);
    if (!value || text.find_first_of("+-") != std::string_view::npos)
        return std::nullopt;
    switch (text.size()) {
    case 3:
        return ui::Color {uint8_t(((*value >> 8) & 0xf) * 17), uint8_t(((*value >> 4) & 0xf) * 17),
                          uint8_t((*value & 0xf) * 17), 255};
    case 6:
        return ui::Color::rgb(uint32_t(*value));
    case 8:
        return ui::Color::fromArgb(uint32_t(*value));
    default:
        return std::nullopt;
    }
}

// The desktop is opaque, so a translucent colour goes over its black.
static render::Color opaqueColor(const ui::Color &color)
{
    const float alpha = color.a / 255.0f;
    return {color.r / 255.0f * alpha, color.g / 255.0f * alpha, color.b / 255.0f * alpha, 1};
}

static std::string localFile(const std::string &setting)
{
    return base::url::toLocalFile(setting).value_or(setting);
}

class Wallpaper::CaptureNode final : public scene::Node
{
public:
    CaptureNode(const scene::WallpaperNode *wallpaper, wm::WindowManager *manager)
        : Node("desktop-capture")
        , m_wallpaper(wallpaper)
        , m_manager(manager)
    {
    }

    void setDesktop(uint64_t window) { m_desktop = window; }

    void render(render::Renderer &renderer) const override
    {
        m_wallpaper->render(renderer);
        const wm::Window *desktop = m_manager && m_desktop ? m_manager->windowById(m_desktop) : nullptr;
        if (desktop && desktop->node())
            desktop->node()->render(renderer);
    }

    bool acceptsInput(const base::PointF &) const override { return false; }

private:
    const scene::WallpaperNode *m_wallpaper;
    wm::WindowManager *m_manager;
    uint64_t m_desktop = 0;
};

struct Wallpaper::Screen {
    Shell::Output output;
    base::Size device;
    scene::WallpaperNode *node = nullptr;
    // When there is no scene to put it in.
    std::unique_ptr<scene::WallpaperNode> ownedNode;
    std::unique_ptr<CaptureNode> captureNode;
    std::shared_ptr<compositor::CaptureSource> captureSource;

    std::string pendingPath;
    base::Size pendingSize;
    std::shared_ptr<void> request;
    bool pendingDone = false;
    ui::Bitmap pendingImage;
    base::Job sampling;
    base::Job filtering;
    // The static presentation's softened picture and the sharp one it came
    // from, kept across presentation switches for `path` at `size`. Pending
    // belongs to the picture being decoded, shown to the one on screen.
    struct Softened {
        std::string path;
        base::Size size;
        ui::Bitmap sharp;
        ui::Bitmap soft;
    };
    Softened pendingSoftened;
    Softened softened;
    bool showingSoft = false;
    std::string shownPath;
    base::Size shownSize;
    bool showingImage = false;
    bool showingColor = false;
};

Wallpaper::Wallpaper(Shell *shell, std::string cacheDirectory, std::string servicesSettings)
    : m_shell(shell)
    , m_cache(std::move(cacheDirectory))
    , m_servicesSettings(servicesSettings.empty() ? preferencesFile("services") : std::move(servicesSettings))
{
    // Decoders start only once a motion asset is allowed to play.
    m_motion = std::make_unique<MotionWallpaper>([this](const std::string &path, int64_t start) {
        compositor::Compositor *compositor = m_shell->compositor();
        return std::unique_ptr<MotionStream>(MotionDecoder::start(
                TILANUX_MOTION_DECODER, path, compositor ? compositor->dmaBufDevice() : nullptr, start));
    });
    m_motionFrameChanged = m_motion->frameChanged.connect([this] { showMotionFrame(); });
    m_outputsChanged = m_shell->outputsChanged.connect([this] { updateOutputs(); });
    m_themeChanged = ui::Theme::changed().connect([this] { updateGradient(); });
    if (wm::WindowManager *manager = m_shell->windowManager()) {
        for (wm::Window *window : manager->windows())
            observe(window);
        m_windowSubscriptions.push_back(manager->windowAdded.connect([this](wm::Window *window) {
            observe(window);
            updateVisibility();
        }));
        m_windowSubscriptions.push_back(manager->windowRemoved.connect([this](wm::Window *) { updateVisibility(); }));
    }
    updateOutputs();
    if (m_shell->bus()) {
        m_ownAppearance = std::make_unique<appearance::Appearance>();
        followAppearance(m_ownAppearance.get());
        // The power-saver profile, chosen or set for a low battery, settles it.
        if (base::dbus::Connection *system = base::dbus::Connection::system(core::mainLoop())) {
            m_powerProfiles = std::make_unique<powerprofiles::PowerProfiles>(system);
            const auto follow = [this] {
                m_motion->setPowerSaving(m_powerProfiles->activeProfile() == "power-saver");
            };
            m_powerProfileChanged = m_powerProfiles->activeProfileChanged.connect(follow);
            follow();
        }
    }
}

Wallpaper::~Wallpaper()
{
    m_appearanceChanged.reset();
    m_outputsChanged.reset();
    m_themeChanged.reset();
    m_windowSubscriptions.clear();
    for (wm::Window *window : m_observedWindows)
        window->removeObserver(this);
    m_observedWindows.clear();
    m_powerProfileChanged.reset();
    m_motionFrameChanged.reset();
    if (wm::WindowManager *manager = m_shell->windowManager())
        manager->overview()->setWallpaperNodes({});
    for (const std::unique_ptr<Screen> &screen : m_screens) {
        if (screen->captureSource) {
            screen->captureSource->node = nullptr;
            screen->captureSource->active = false;
        }
        if (!screen->ownedNode && screen->node->parent())
            screen->node->parent()->removeChild(screen->node);
    }
    m_screens.clear();
}

void Wallpaper::followAppearance(appearance::Appearance *appearance)
{
    m_appearanceChanged.reset();
    m_appearance = appearance;
    if (!m_appearance)
        return;
    m_appearanceChanged = m_appearance->changed.connect([this] { reloadAppearance(); });
    reloadAppearance();
}

void Wallpaper::reloadAppearance()
{
    // Until the service answers, its settings file names what it will; one
    // that goes away leaves the desktop as it is.
    if (!m_appearance->isAvailable()) {
        if (!m_hasBackground)
            readServicesSettings();
        return;
    }
    m_settingsJob.cancel();
    Background background;
    background.type = m_appearance->backgroundType();
    background.path = localFile(m_appearance->wallpaper());
    background.motion = localFile(m_appearance->wallpaperMotion());
    background.color = parseColor(m_appearance->backgroundColor()).value_or(ui::Color {0, 0, 0, 255});
    m_motion->setAnimationEnabled(m_appearance->wallpaperAnimation());
    m_motion->setIdleDelay(std::chrono::seconds(m_appearance->wallpaperAnimationDelay()));
    setBackground(background);
}

void Wallpaper::readServicesSettings()
{
    if (m_settingsJob.isPending())
        return;
    struct Stored {
        Background background;
        bool animation = true;
        int delay = kDefaultAnimationDelaySeconds;
    };
    m_settingsJob = base::ThreadPool::global().run(
            [path = m_servicesSettings] {
                const base::Settings settings(path);
                Stored stored;
                Background &background = stored.background;
                background.type = int(settings.intValue("Appearance/BackgroundType", 0));
                background.path = localFile(settings.stringValue("Appearance/Wallpaper", kDefaultWallpaper));
                background.motion = localFile(settings.stringValue("Appearance/WallpaperMotion", std::string()));
                background.color =
                        parseColor(settings.stringValue("Appearance/BackgroundColor", kDefaultBackgroundColor))
                                .value_or(ui::Color {0, 0, 0, 255});
                stored.animation = settings.boolValue("Appearance/WallpaperAnimation", true);
                stored.delay = int(settings.intValue("Appearance/WallpaperAnimationDelay",
                                                     kDefaultAnimationDelaySeconds));
                return stored;
            },
            [this](Stored stored) {
                // A background given meanwhile, by the service or directly, wins.
                if (m_hasBackground)
                    return;
                m_motion->setAnimationEnabled(stored.animation);
                m_motion->setIdleDelay(std::chrono::seconds(stored.delay));
                setBackground(stored.background);
            });
}

void Wallpaper::setStaticPresentation(bool enabled)
{
    if (m_static == enabled)
        return;
    m_static = enabled;
    m_motion->setAsset(!enabled && m_background.type == 0 ? m_background.motion : std::string());
    for (auto &screen : m_screens) {
        reload(*screen);
        // The picture on screen stays decoded: only its softened form swaps.
        if (!screen->showingImage)
            continue;
        if (enabled && hasSoftened(*screen)) {
            screen->node->setPicture(screen->softened.soft);
            screen->showingSoft = true;
        } else if (!enabled && screen->showingSoft) {
            screen->node->setPicture(screen->softened.sharp);
            screen->showingSoft = false;
        }
    }
    // A picture never softened yet softens now and swaps in when done.
    if (enabled)
        prepareStaticPresentation();
}

bool Wallpaper::hasSoftened(const Screen &screen) const
{
    return screen.softened.path == screen.shownPath && screen.softened.size == screen.shownSize
            && !screen.softened.soft.isNull();
}

bool Wallpaper::isStaticPresentationPrepared() const
{
    if (!isReady())
        return false;
    return std::all_of(m_screens.begin(), m_screens.end(), [this](const std::unique_ptr<Screen> &screen) {
        return !screen->showingImage || screen->showingColor || hasSoftened(*screen);
    });
}

void Wallpaper::prepareStaticPresentation()
{
    for (const std::unique_ptr<Screen> &pointer : m_screens) {
        Screen &screen = *pointer;
        // A picture still decoding softens on arrival while static.
        const bool decoding = screen.pendingPath != screen.shownPath || screen.pendingSize != screen.shownSize;
        if (!screen.showingImage || screen.showingColor || decoding || hasSoftened(screen)
            || screen.filtering.isPending())
            continue;
        const ui::Bitmap sharp = screen.showingSoft ? screen.softened.sharp : screen.node->picture();
        if (sharp.isNull())
            continue;
        const base::Rect bounds = screen.output.bounds;
        screen.filtering = base::ThreadPool::global().run([sharp, bounds] { return soften(sharp, bounds); },
                [this, &screen, sharp, path = screen.shownPath, size = screen.shownSize](const ui::Bitmap &soft) {
                    if (path != screen.shownPath || size != screen.shownSize)
                        return;
                    // A softening that fails leaves the sharp picture in its place.
                    screen.softened = {path, size, sharp, soft.isNull() ? sharp : soft};
                    if (m_static && screen.showingImage) {
                        screen.node->setPicture(screen.softened.soft);
                        screen.showingSoft = true;
                    }
                    staticPresentationPrepared();
                });
    }
    if (isStaticPresentationPrepared())
        staticPresentationPrepared();
}

void Wallpaper::setBackground(const Background &background)
{
    if (m_hasBackground && background == m_background)
        return;
    m_background = background;
    m_hasBackground = true;
    for (const std::unique_ptr<Screen> &screen : m_screens)
        reload(*screen);
    // The poster shows at once, as any picture; the video waits for its turn.
    m_motion->setAsset(!m_static && background.type == 0 ? background.motion : std::string());
    backgroundChanged();
}

void Wallpaper::updateOutputs()
{
    const std::vector<Shell::Output> &outputs = m_shell->outputs();
    std::erase_if(m_screens, [&](const std::unique_ptr<Screen> &screen) {
        const bool gone = std::none_of(outputs.begin(), outputs.end(), [&](const Shell::Output &output) {
            return output.name == screen->output.name;
        });
        if (!gone)
            return false;
        if (screen->captureSource) {
            screen->captureSource->node = nullptr;
            screen->captureSource->active = false;
            screen->captureSource->changed();
        }
        if (!screen->ownedNode && screen->node->parent())
            screen->node->parent()->removeChild(screen->node);
        return true;
    });

    scene::Node *container = m_shell->compositor() ? m_shell->compositor()->surfaceContainer() : nullptr;
    std::vector<Screen *> changed;
    for (const Shell::Output &output : outputs) {
        auto it = std::find_if(m_screens.begin(), m_screens.end(), [&](const std::unique_ptr<Screen> &screen) {
            return screen->output.name == output.name;
        });
        Screen *screen = it != m_screens.end() ? it->get() : nullptr;
        const bool fresh = !screen;
        if (fresh) {
            screen = m_screens.emplace_back(std::make_unique<Screen>()).get();
            auto node = std::make_unique<scene::WallpaperNode>();
            if (container) {
                screen->node = static_cast<scene::WallpaperNode *>(container->addChild(std::move(node)));
                // Under everything the window manager stacks: the desktop
                // layer's own bottom.
                container->lower(screen->node);
            } else {
                screen->ownedNode = std::move(node);
                screen->node = screen->ownedNode.get();
            }
            screen->node->setColor(kBlack);
            screen->node->setMotionFrame(m_motion->frame());
            screen->captureNode = std::make_unique<CaptureNode>(screen->node, m_shell->windowManager());
        }
        const base::Size device(int(std::lround(output.bounds.width() * output.scale)),
                                int(std::lround(output.bounds.height() * output.scale)));
        const bool reloads = fresh || device != screen->device || output.primary != screen->output.primary;
        screen->output = output;
        screen->device = device;
        screen->node->setGeometry(output.bounds);
        screen->captureNode->setGeometry(output.bounds);
        if (reloads)
            changed.push_back(screen);
    }
    for (Screen *screen : changed)
        reload(*screen);
    updateGradient();

    if (wm::WindowManager *manager = m_shell->windowManager())
        manager->overview()->setWallpaperNodes(nodes());
    updateShownPictures();
    updateVisibility();
}

void Wallpaper::observe(wm::Window *window)
{
    if (!window || std::find(m_observedWindows.begin(), m_observedWindows.end(), window) != m_observedWindows.end())
        return;
    window->addObserver(this);
    m_observedWindows.push_back(window);
}

// Inside the window's destructor: nothing of it is read; windowRemoved, or
// the manager's next change, recomputes the visibility.
void Wallpaper::onWindowDestroying(wm::Window *window)
{
    std::erase(m_observedWindows, window);
}

void Wallpaper::showMotionFrame()
{
    const std::shared_ptr<const render::VideoFrame> frame = m_motion->frame();
    for (const std::unique_ptr<Screen> &screen : m_screens)
        screen->node->setMotionFrame(frame);
}

// The wallpaper is out of sight on an output a fullscreen or maximized window
// covers; it is in view while any output shows it.
void Wallpaper::updateVisibility()
{
    const wm::WindowManager *manager = m_shell->windowManager();
    if (!manager) {
        m_motion->setWallpaperVisible(true);
        return;
    }
    bool visible = m_shell->outputs().empty();
    for (const Shell::Output &output : m_shell->outputs()) {
        const base::Rect area = m_shell->workArea(output);
        const bool covered = std::any_of(manager->windows().begin(), manager->windows().end(),
                                         [&](const wm::Window *window) {
            if (!window->isVisible() || window->isShellWindow() || window->isPopup())
                return false;
            const wm::WindowState *state = window->state();
            if (!state || !(state->isFullscreen() || state->isMaximized()))
                return false;
            return window->bounds().contains(state->isFullscreen() ? output.bounds : area);
        });
        visible = visible || !covered;
    }
    m_motion->setWallpaperVisible(visible);
}

void Wallpaper::reload(Screen &screen)
{
    screen.request.reset();
    screen.sampling.cancel();
    screen.filtering.cancel();
    screen.pendingDone = false;
    screen.pendingImage = {};
    screen.pendingSoftened = {};
    if (!m_hasBackground)
        return;

    const Background &background = m_background;
    if (background.type != 0) {
        screen.pendingPath.clear();
        screen.pendingSize = {};
        screen.shownPath.clear();
        screen.shownSize = {};
        screen.showingImage = false;
        screen.showingColor = true;
        screen.softened = {};
        screen.pendingSoftened = {};
        screen.showingSoft = false;
        screen.node->setPicture({});
        screen.node->setColor(opaqueColor(background.color));
        if (screen.output.primary)
            publish(true, BarBackdrop::styleForSample(BarBackdrop::sampleColor(background.color)));
        updateGradient();
        updateShownPictures();
        return;
    }
    if (screen.device.isEmpty())
        return;

    screen.pendingPath = background.path;
    screen.pendingSize = screen.device;
    if (screen.pendingPath != screen.shownPath || screen.pendingSize != screen.shownSize) {
        updateShownPictures();
        screen.request = m_cache.load(screen.pendingPath, screen.pendingSize,
                                      [this, &screen](const ui::Bitmap &image) { decoded(screen, image); });
        return;
    }
    tryCommit(screen);
}

std::string Wallpaper::sampleKey(const std::string &path, const base::Size &size)
{
    return path + '\n' + std::to_string(size.width()) + 'x' + std::to_string(size.height());
}

// A separable binomial blur on a quarter-size cover crop. The compositor
// can keep the original poster for handoff without another full-size copy.
ui::Bitmap Wallpaper::soften(const ui::Bitmap &image, const base::Rect &bounds)
{
    const auto small = image.scaled(std::max(1, bounds.width() / 4), std::max(1, bounds.height() / 4));
    if (small.isNull())
        return {};
    const auto pass = [](const ui::Bitmap &source, bool vertical) {
        constexpr unsigned weights[] = {1, 8, 28, 56, 70, 56, 28, 8, 1};
        ui::Bitmap result(source.size(), ui::Bitmap::Format::Argb32Premultiplied);
        if (result.isNull())
            return result;
        for (int y = 0; y < result.height(); ++y) {
            for (int x = 0; x < result.width(); ++x) {
                unsigned red = 0, green = 0, blue = 0;
                for (int offset = -4; offset <= 4; ++offset) {
                    const int sx = vertical ? x : std::clamp(x + offset, 0, source.width() - 1);
                    const int sy = vertical ? std::clamp(y + offset, 0, source.height() - 1) : y;
                    const auto pixel = source.pixel(sx, sy);
                    const auto weight = weights[offset + 4];
                    red += weight * ((pixel >> 16) & 255);
                    green += weight * ((pixel >> 8) & 255);
                    blue += weight * (pixel & 255);
                }
                const auto channel = [vertical](unsigned value) {
                    return vertical ? value * 7 / 2048 : value / 256;
                };
                result.setPixel(x, y, 0xff000000u | (channel(red) << 16) | (channel(green) << 8) | channel(blue));
            }
        }
        return result;
    };
    return pass(pass(small, false), true);
}

void Wallpaper::decoded(Screen &screen, const ui::Bitmap &image)
{
    if (m_static && !image.isNull()) {
        const auto bounds = screen.output.bounds;
        screen.filtering = base::ThreadPool::global().run([image, bounds] {
            return soften(image, bounds);
        }, [this, &screen, image](const ui::Bitmap &soft) {
            screen.pendingSoftened = {screen.pendingPath, screen.pendingSize, image, soft.isNull() ? image : soft};
            screen.pendingImage = screen.pendingSoftened.soft;
            screen.pendingDone = true;
            tryCommit(screen);
        });
        return;
    }
    screen.pendingDone = true;
    screen.pendingImage = image;
    tryCommit(screen);
}

void Wallpaper::tryCommit(Screen &screen)
{
    const Background &background = m_background;
    if (!m_hasBackground || background.type != 0)
        return;

    const bool swap = screen.pendingPath != screen.shownPath || screen.pendingSize != screen.shownSize;
    if (swap && !screen.pendingDone)
        return;

    // A picture that cannot be read replaces nothing: what is up stays up,
    // and a screen with nothing up yet shows the colour instead.
    if (swap && screen.pendingImage.isNull()) {
        if (!screen.showingImage) {
            screen.showingColor = true;
            screen.node->setColor(opaqueColor(background.color));
            updateGradient();
        }
        return;
    }

    // On the primary output the bar must know how to read against it first.
    if (screen.output.primary) {
        const std::string key = sampleKey(screen.pendingPath, screen.pendingSize);
        if (!m_samples.count(key)) {
            if (screen.sampling.isPending())
                return;
            const ui::Bitmap image = swap ? screen.pendingImage : screen.node->picture();
            const int barHeight = int(std::lround(double(BarBackdrop::kBarHeight) * screen.device.height()
                                                  / std::max(1, screen.output.bounds.height())));
            screen.sampling = base::ThreadPool::global().run(
                    [image, barHeight] { return BarBackdrop::sampleImage(image, barHeight); },
                    [this, &screen, key](BarBackdrop::Sample sample) {
                        if (m_samples.size() >= kMaxSamples)
                            m_samples.clear();
                        m_samples[key] = sample;
                        tryCommit(screen);
                    });
            return;
        }
    }

    if (swap) {
        screen.node->setPicture(screen.pendingImage);
        screen.shownPath = screen.pendingPath;
        screen.shownSize = screen.pendingSize;
        screen.pendingImage = {};
        const bool softened = screen.pendingSoftened.path == screen.shownPath
                && screen.pendingSoftened.size == screen.shownSize;
        screen.softened = softened ? std::move(screen.pendingSoftened) : Screen::Softened {};
        screen.pendingSoftened = {};
        screen.showingSoft = softened;
    }
    screen.showingImage = true;
    screen.showingColor = false;
    if (screen.output.primary)
        present(screen);
    updateGradient();
    updateShownPictures();
}

void Wallpaper::updateShownPictures()
{
    std::vector<std::pair<std::string, base::Size>> pictures;
    for (const std::unique_ptr<Screen> &screen : m_screens) {
        if (screen->showingImage)
            pictures.emplace_back(screen->shownPath, screen->shownSize);
        if (!screen->pendingPath.empty())
            pictures.emplace_back(screen->pendingPath, screen->pendingSize);
    }
    m_cache.setShown(pictures);
}

void Wallpaper::present(const Screen &screen)
{
    const auto it = m_samples.find(sampleKey(screen.shownPath, screen.shownSize));
    if (it == m_samples.end())
        return;
    publish(it->second.valid, BarBackdrop::styleForSample(it->second));
}

void Wallpaper::publish(bool judged, const BarBackdrop::Style &style)
{
    if (judged == m_judged && style == m_style)
        return;
    m_judged = judged;
    m_style = style;
    updateGradient();
    judgementChanged();
}

void Wallpaper::updateGradient()
{
    for (const std::unique_ptr<Screen> &screen : m_screens) {
        const bool shows = screen->output.primary && m_judged && m_style.gradientVisible
                && !render::opaqueBackdrop()
                && (screen->showingImage || screen->showingColor);
        screen->node->setGradient(shows ? std::optional<scene::WallpaperNode::Gradient>(
                                                  {m_style.gradientColor, BarBackdrop::kGradientHeight})
                                        : std::nullopt);
    }
}

ui::Bitmap Wallpaper::primaryPicture() const
{
    for (const std::unique_ptr<Screen> &screen : m_screens) {
        if (screen->output.primary)
            return screen->showingImage ? screen->node->picture() : ui::Bitmap();
    }
    return {};
}

bool Wallpaper::isReady() const
{
    if (!m_hasBackground || m_screens.empty())
        return false;
    if (m_background.type != 0)
        return true;
    return std::all_of(m_screens.begin(), m_screens.end(), [](const std::unique_ptr<Screen> &screen) {
        const bool committed = screen->pendingPath == screen->shownPath && screen->pendingSize == screen->shownSize
                && screen->showingImage;
        const bool failed = screen->pendingDone && screen->pendingImage.isNull();
        return committed || failed || screen->showingColor;
    });
}

scene::WallpaperNode *Wallpaper::node(const std::string &output) const
{
    for (const std::unique_ptr<Screen> &screen : m_screens) {
        if (screen->output.name == output)
            return screen->node;
    }
    return nullptr;
}

std::vector<const scene::Node *> Wallpaper::nodes() const
{
    std::vector<const scene::Node *> result;
    for (const std::unique_ptr<Screen> &screen : m_screens)
        result.push_back(screen->node);
    return result;
}

std::shared_ptr<compositor::CaptureSource> Wallpaper::desktopCaptureSource(wm::Window *desktop,
                                                                           const std::string &output)
{
    const auto it = std::find_if(m_screens.begin(), m_screens.end(), [&](const std::unique_ptr<Screen> &screen) {
        return screen->output.name == output;
    });
    if (it == m_screens.end())
        return nullptr;
    Screen &screen = **it;
    screen.captureNode->setDesktop(desktop ? desktop->id() : 0);
    if (!screen.captureSource) {
        screen.captureSource = std::make_shared<compositor::CaptureSource>();
        screen.captureSource->kind = compositor::CaptureSource::Kind::Window;
        screen.captureSource->node = screen.captureNode.get();
    }
    screen.captureSource->bounds = screen.output.bounds;
    screen.captureSource->scale = screen.output.scale;
    screen.captureSource->outputName = screen.output.name;
    if (const compositor::Compositor *compositor = m_shell->compositor()) {
        // A render context names the wl_output whose composition carries it.
        for (const compositor::Compositor::OutputView &view : compositor->outputViews()) {
            if (view.waylandName == screen.output.name || view.id == screen.output.name
                || (screen.output.name.empty() && view.bounds == screen.output.bounds)) {
                screen.captureSource->outputName = view.waylandName.empty() ? view.id : view.waylandName;
                break;
            }
        }
    }
    return screen.captureSource;
}

} // namespace tilanux::shell
