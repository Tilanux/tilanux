// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef WALLPAPERMANAGER_H
#define WALLPAPERMANAGER_H

#include <map>
#include <string>
#include <vector>

#include "base/Settings.h"
#include "base/Signal.h"
#include "base/ThreadPool.h"

/**
 * The desktop background: the wallpaper in use, the wallpapers the user
 * brought in, and the folders they added as libraries. ThemeManager owns the
 * D-Bus interface and hands this part of it over here.
 *
 * Every wallpaper the user picks is copied into the session's own data
 * directory, so moving or deleting the original leaves the desktop alone.
 *
 * A motion wallpaper is a video and its poster, a still of its first frame:
 * the poster is the wallpaper (Appearance/Wallpaper), which every reader of a
 * still picture keeps showing as before, and the video is named beside it
 * (Appearance/WallpaperMotion). The system's motion wallpapers ship their
 * posters; one the user brings in is checked against the motion profile and
 * its poster made by the compositor's decoding helper.
 */
class WallpaperManager
{
public:
    explicit WallpaperManager(tilanux::base::Settings &settings);
    ~WallpaperManager();

    WallpaperManager(const WallpaperManager &) = delete;
    WallpaperManager &operator=(const WallpaperManager &) = delete;

    std::string wallpaper() const;
    // A still picture, or a motion wallpaper's video.
    void setWallpaper(const std::string &path);
    // The video of the wallpaper in use; empty for a still one.
    std::string wallpaperMotion() const;
    // The system's and the user's motion wallpapers, and their posters in
    // the same order.
    std::vector<std::string> motionWallpapers() const;
    std::vector<std::string> motionWallpaperPosters() const;

    // Whether the motion wallpaper animates, and after how many seconds
    // without input on the desktop.
    bool wallpaperAnimation() const;
    void setWallpaperAnimation(bool enabled);
    int wallpaperAnimationDelay() const;
    void setWallpaperAnimationDelay(int seconds);
    static constexpr int kDefaultAnimationDelay = 30;
    static constexpr int kMinimumAnimationDelay = 5;
    static constexpr int kMaximumAnimationDelay = 3600;

    std::vector<std::string> userWallpapers() const;
    void removeUserWallpaper(const std::string &path);

    std::vector<std::string> wallpaperFolders() const;
    void addWallpaperFolder(const std::string &path);
    void removeWallpaperFolder(const std::string &path);
    std::vector<std::string> wallpaperFolderImages(const std::string &path);

    int backgroundType() const;
    void setBackgroundType(int type);

    std::string backgroundColor() const;
    void setBackgroundColor(const std::string &color);

    tilanux::base::Signal<std::string> wallpaperChanged;
    tilanux::base::Signal<> wallpaperMotionChanged;
    tilanux::base::Signal<> motionWallpapersChanged;
    tilanux::base::Signal<> wallpaperAnimationChanged;
    // A video that could not become the wallpaper, and why; the wallpaper in
    // use stays.
    tilanux::base::Signal<std::string, std::string> wallpaperRejected;
    tilanux::base::Signal<> userWallpapersChanged;
    tilanux::base::Signal<> wallpaperFoldersChanged;
    tilanux::base::Signal<std::string> wallpaperFolderImagesChanged;
    tilanux::base::Signal<> backgroundTypeChanged;
    tilanux::base::Signal<> backgroundColorChanged;

private:
    template<typename T>
    void write(const std::string &key, const T &value);
    void syncWallpaperFolder(const std::string &folder);
    void setStillWallpaper(const std::string &path);
    void setMotionWallpaper(const std::string &video);
    void applyMotion(const std::string &video, const std::string &poster);
    void clearMotion();
    void onWallpaperFolderSynced(const std::string &folder, bool copied);

    tilanux::base::Settings &m_settings;

    std::string m_wallpaperPath;
    std::vector<std::string> m_userWallpapers;
    std::string m_wallpaperMotion;
    // Imported videos; each poster lies beside its video.
    std::vector<std::string> m_userMotionWallpapers;
    bool m_animation = true;
    int m_animationDelay = kDefaultAnimationDelay;
    // The import under way, by source; a second request for it waits.
    std::map<std::string, tilanux::base::Job> m_importingMotion;
    std::vector<std::string> m_wallpaperFolders;
    // The copies being made, by folder.
    std::map<std::string, tilanux::base::Job> m_syncingFolders;

    int m_backgroundType = 0;
    std::string m_backgroundColor;
};

#endif // WALLPAPERMANAGER_H
