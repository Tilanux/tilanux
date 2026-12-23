// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_WALLPAPER_WALLPAPER_H_
#define TILANUX_SHELL_WALLPAPER_WALLPAPER_H_

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/Geometry.h"
#include "base/Signal.h"
#include "base/ThreadPool.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Wallpaper/BarBackdrop.h"
#include "Shells/Wallpaper/MotionWallpaper.h"
#include "Shells/Wallpaper/WallpaperCache.h"
#include "ui/Bitmap.h"
#include "wm/WindowObserver.h"
#include "ui/Geometry.h"

namespace tilanux::appearance {
class Appearance;
}

namespace tilanux::powerprofiles {
class PowerProfiles;
}

namespace tilanux::compositor {
class CaptureSource;
}

namespace tilanux::scene {
class Node;
class WallpaperNode;
}

namespace tilanux::wm {
class Window;
}

namespace tilanux::shell {

// A new picture replaces the old one only once it is decoded and, on the primary
// output, judged for the bar, so the picture, the gradient and the bar's contents
// change in the same frame.
//
// A motion wallpaper is its poster, shown and judged as any picture, and a
// video the one MotionWallpaper plays over it; the outputs and the lock screen
// all draw that playback's frame, so they share one timeline and one decode.
class Wallpaper final : public Component, private wm::WindowObserver
{
public:
    struct Background {
        // BackgroundType: 0 a picture, otherwise the colour.
        int type = 0;
        std::string path;
        // The video a motion wallpaper plays over its poster `path`; empty for
        // a still picture.
        std::string motion;
        ui::Color color {0x2b, 0x8a, 0xda, 255};

        bool operator==(const Background &) const = default;
    };

    // Empty `cacheDirectory` is the user's; empty `servicesSettings` reads the user's
    // services.conf.
    explicit Wallpaper(Shell *shell, std::string cacheDirectory = {}, std::string servicesSettings = {});
    ~Wallpaper() override;

    // Until the service answers, services.conf names the background.
    void followAppearance(appearance::Appearance *appearance);
    void setBackground(const Background &background);
    const Background &background() const { return m_background; }
    base::Signal<> backgroundChanged;

    WallpaperCache &cache() { return m_cache; }
    // The installation presentation shows a softened, still picture. Its
    // softened form is computed once per picture and output size and kept
    // across presentation switches, so returning never decodes again.
    void setStaticPresentation(bool enabled);
    // Softens what is on screen ahead of a switch to the static presentation.
    void prepareStaticPresentation();
    // Every shown picture has its softened form, so the switch swaps at once.
    bool isStaticPresentationPrepared() const;
    base::Signal<> staticPresentationPrepared;
    MotionWallpaper &motion() { return *m_motion; }

    // Invalid while nothing is judged.
    bool isJudged() const { return m_judged; }
    const BarBackdrop::Style &style() const { return m_style; }
    // The judgement changed, in the same loop turn as the picture it is for.
    base::Signal<> judgementChanged;

    // Null for a colour or nothing.
    ui::Bitmap primaryPicture() const;

    bool isReady() const;

    scene::WallpaperNode *node(const std::string &output) const;
    std::vector<const scene::Node *> nodes() const;

    std::shared_ptr<compositor::CaptureSource> desktopCaptureSource(wm::Window *desktop, const std::string &output);

private:
    struct Screen;
    class CaptureNode;

    void updateOutputs();
    void reload(Screen &screen);
    bool hasSoftened(const Screen &screen) const;
    static ui::Bitmap soften(const ui::Bitmap &image, const base::Rect &bounds);
    void tryCommit(Screen &screen);
    void decoded(Screen &screen, const ui::Bitmap &image);
    void updateShownPictures();
    void present(const Screen &screen);
    void publish(bool judged, const BarBackdrop::Style &style);
    void updateGradient();
    void readServicesSettings();
    void reloadAppearance();
    void showMotionFrame();
    void updateVisibility();
    void observe(wm::Window *window);

    // A window's state, visibility or bounds decide whether it covers the
    // wallpaper.
    void onWindowBoundsChanged(wm::Window *, const base::Rect &) override { updateVisibility(); }
    void onWindowStateTypeChanged(wm::Window *, wm::WindowStateType) override { updateVisibility(); }
    void onWindowVisibilityChanged(wm::Window *, bool) override { updateVisibility(); }
    void onWindowDeskHiddenChanged(wm::Window *) override { updateVisibility(); }
    void onWindowDestroying(wm::Window *window) override;
    static std::string sampleKey(const std::string &path, const base::Size &size);

    Shell *m_shell;
    WallpaperCache m_cache;
    std::string m_servicesSettings;
    bool m_static = false;
    Background m_background;
    bool m_hasBackground = false;
    appearance::Appearance *m_appearance = nullptr;
    std::unique_ptr<appearance::Appearance> m_ownAppearance;
    base::Subscription m_appearanceChanged;
    base::Job m_settingsJob;
    std::unique_ptr<MotionWallpaper> m_motion;
    base::Subscription m_motionFrameChanged;
    std::vector<base::Subscription> m_windowSubscriptions;
    std::vector<wm::Window *> m_observedWindows;
    std::unique_ptr<powerprofiles::PowerProfiles> m_powerProfiles;
    base::Subscription m_powerProfileChanged;
    std::vector<std::unique_ptr<Screen>> m_screens;
    std::map<std::string, BarBackdrop::Sample> m_samples;
    bool m_judged = false;
    BarBackdrop::Style m_style;
    base::Subscription m_outputsChanged;
    base::Subscription m_themeChanged;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_WALLPAPER_WALLPAPER_H_
