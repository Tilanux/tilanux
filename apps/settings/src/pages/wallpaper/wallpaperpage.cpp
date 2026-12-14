// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <cstdlib>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "base/i18n.h"
#include "base/paths.h"
#include "tilanux/appearance/appearance.h"
#include "pages/wallpaper/wallpapergrid.h"
#include "pages/wallpaper/wallpapers.h"
#include "ui/file_chooser.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/menu.h"
#include "ui/cell_layout.h"
#include "ui/dialog_window.h"
#include "widgets/listrow.h"
#include "widgets/rowcombobox.h"
#include "widgets/card.h"
#include "widgets/metrics.h"
#include "window/page.h"
#include "window/pagelist.h"
#include "window/settingswindow.h"

using namespace tilanux;
using namespace tilanux::ui;
using tilanux::i18n::format;
using tilanux::i18n::tr;
using tilanux::i18n::trc;

namespace settings {

namespace {

// The idle delays a motion wallpaper can wait, in seconds.
constexpr int kAnimationDelays[] = {15, 30, 60, 120, 300};
class WallpaperPage : public Page
{
public:
    explicit WallpaperPage(SettingsWindow& window)
        : Page(window, tr("Wallpaper"))
    {
        Card* card = content()->addChild<Card>();
        card->setSpacing(metrics::sectionSpacing);

        m_user = card->addChild<WallpaperGrid>(tr("Your wallpapers"));
        m_user->setName("wallpaper:user");
        m_user->setLayoutHints({.fillWidth = true});
        m_user->setShowAddWallpaper(true);
        m_user->setRemovable(true);
        // The user's own include imported motion wallpapers, shown by poster.
        m_user->onSelected = [this](const std::string& path) {
            const std::string video = videoFor(path);
            select(video.empty() ? path : video);
        };
        m_user->onAddRequested = [this](PointF position) { m_addMenu.popup(&settingsWindow().window(), position); };
        m_user->onRemoveRequested = [this](const std::string& path) {
            const std::string video = videoFor(path);
            m_appearance.removeUserWallpaper(video.empty() ? path : video);
        };

        // Motion wallpapers show their posters here; nothing animates in Settings.
        m_motion = card->addChild<WallpaperGrid>(trc("wallpaper section", "Motion"));
        m_motion->setName("wallpaper:motion");
        m_motion->setLayoutHints({.fillWidth = true});
        m_motion->onSelected = [this](const std::string& poster) { selectMotion(poster); };
        m_system = card->addChild<WallpaperGrid>(trc("wallpaper section", "System"));
        m_system->setName("wallpaper:system");
        m_system->setLayoutHints({.fillWidth = true});
        m_system->setWallpapers(wallpapers::system());
        m_system->onSelected = [this](const std::string& path) { select(path); };

        m_folderColumn = card->addChild<ColumnLayout>();
        m_folderColumn->setSpacing(metrics::sectionSpacing);
        m_folderColumn->setLayoutHints({.fillWidth = true});

        ColumnLayout* colors = card->addChild<ColumnLayout>();
        colors->setSpacing(metrics::cardSpacing);
        colors->setLayoutHints({.fillWidth = true});
        colors->addChild<Label>(tr("Colors"));
        m_swatches = colors->addChild<ColorSwatches>();
        m_swatches->setName("wallpaper:colors");
        m_swatches->setLayoutHints({.fillWidth = true});
        m_swatches->onSelected = [this](const std::string& color) {
            m_appearance.setBackgroundType(1);
            m_appearance.setBackgroundColor(color);
        };

        Card* animation = content()->addChild<Card>(Card::Style::List);
        m_animate = animation->addChild<SwitchRow>(tr("Animate motion wallpaper when idle"));
        m_animate->setName("wallpaper:animate");
        m_animate->onToggled = [this](bool checked) { m_appearance.setWallpaperAnimation(checked); };
        m_delayRow = animation->addChild<ListRow>(tr("Start after"));
        m_delayRow->setInteractive(false);
        m_delay = m_delayRow->addContent<RowComboBox>(std::vector<std::string>{
                tr("15 seconds"), tr("30 seconds"), tr("1 minute"), tr("2 minutes"), tr("5 minutes")});
        m_delay->setName("wallpaper:delay");
        m_delay->onActivated = [this](int index) {
            if (index >= 0 && index < int(std::size(kAnimationDelays)))
                m_appearance.setWallpaperAnimationDelay(kAnimationDelays[index]);
        };

        m_addMenu.addItem(tr("Choose file…"), [this] { chooseFile(); });
        m_addMenu.addItem(tr("Choose folder…"), [this] { chooseFolder(); });

        m_changed = m_appearance.changed.connect([this] { update(); });
        // An import that fails leaves the wallpaper as it was and says why.
        m_rejected = m_appearance.wallpaperRejected.connect([this](const std::string&, const std::string& reason) {
            m_rejection = std::make_unique<ConfirmDialog>(&settingsWindow().window(),
                                                          tr("The video can't be used as a wallpaper"), reason);
            m_rejection->setCancelVisible(false);
            m_rejection->setConfirmText(tr("OK"));
            m_rejection->setIconName("dialog-warning");
            m_rejection->show();
        });
        m_folderImagesChanged = m_appearance.wallpaperFolderImagesChanged.connect([this](const std::string& folder) {
            for (size_t i = 0; i < m_folders.size(); ++i) {
                if (m_folders[i] == folder)
                    m_folderGrids[i]->setWallpapers(folderWallpapers(folder));
            }
        });
        update();
    }

private:
    std::vector<std::string> folderWallpapers(const std::string& folder) const
    {
        std::vector<std::string> images = m_appearance.wallpaperFolderImages(folder);
        wallpapers::sortByFileName(images);
        return images;
    }

    void chooseFile()
    {
        m_chooser = std::make_unique<FileChooser>(&settingsWindow().window());
        m_chooser->setTitle(tr("Add wallpaper"));
        m_chooser->setFilters({FileChooser::Filter::fromNameFilter(
                // TRANSLATORS: keep the ASCII parentheses and the pattern in them unchanged.
                format(tr("Image files ({patterns})"),
                       {{"patterns", "*.jpg *.jpeg *.png *.webp *.bmp *.tif *.tiff *.avif"}})),
                // TRANSLATORS: keep the ASCII parentheses and the pattern in them unchanged.
                FileChooser::Filter::fromNameFilter(
                        format(tr("Motion wallpapers, AV1 MP4 ({patterns})"), {{"patterns", "*.mp4"}}))});
        m_chooser->onAccepted = [this](const std::vector<std::string>& paths, const std::string&) {
            if (!paths.empty())
                select(paths.front());
        };
        m_chooser->open();
    }

    void chooseFolder()
    {
        m_chooser = std::make_unique<FileChooser>(&settingsWindow().window());
        m_chooser->setMode(FileChooser::Mode::OpenFolder);
        m_chooser->setTitle(tr("Add Wallpaper Folder"));
        m_chooser->onAccepted = [this](const std::vector<std::string>& paths, const std::string&) {
            if (!paths.empty())
                m_appearance.addWallpaperFolder(paths.front());
        };
        m_chooser->open();
    }

    void select(const std::string& path)
    {
        m_appearance.setBackgroundType(0);
        m_appearance.setWallpaper(path);
    }

    // The grid shows posters; the service takes the video.
    std::string videoFor(const std::string& poster) const
    {
        for (size_t i = 0; i < m_motionPosters.size() && i < m_motionVideos.size(); ++i) {
            if (m_motionPosters[i] == poster)
                return m_motionVideos[i];
        }
        return {};
    }

    void selectMotion(const std::string& poster)
    {
        if (const std::string video = videoFor(poster); !video.empty())
            select(video);
    }

    void update()
    {
        m_motionVideos = m_appearance.motionWallpapers();
        m_motionPosters = m_appearance.motionWallpaperPosters();
        // The system's motion collection has a section of its own; imports
        // are the user's.
        const std::string userData = base::paths::dataHome() + '/';
        std::vector<std::string> userWallpapers;
        std::vector<std::string> systemMotion;
        for (size_t i = 0; i < m_motionPosters.size(); ++i)
            (m_motionPosters[i].starts_with(userData) ? userWallpapers : systemMotion).push_back(m_motionPosters[i]);
        for (const std::string& path : m_appearance.userWallpapers())
            userWallpapers.push_back(path);
        m_user->setWallpapers(userWallpapers);

        const std::vector<std::string> folders = m_appearance.wallpaperFolders();
        if (folders != m_folders) {
            while (!m_folderColumn->children().empty())
                m_folderColumn->takeChild(m_folderColumn->children().back().get());
            m_folderGrids.clear();
            for (const std::string& folder : folders) {
                WallpaperGrid* grid = m_folderColumn->addChild<WallpaperGrid>(wallpapers::folderTitle(folder), "folder");
                grid->setLayoutHints({.fillWidth = true});
                grid->setClosable(true);
                grid->setWallpapers(folderWallpapers(folder));
                grid->onSelected = [this](const std::string& path) { select(path); };
                grid->onCloseRequested = [this, folder] { m_appearance.removeWallpaperFolder(folder); };
                m_folderGrids.push_back(grid);
            }
            m_folders = folders;
            m_folderColumn->setVisible(!folders.empty());
        }

        m_motion->setWallpapers(systemMotion);
        m_motion->setVisible(!systemMotion.empty());
        const bool imageSelected = m_appearance.backgroundType() == 0;
        const bool motionSelected = imageSelected && !m_appearance.wallpaperMotion().empty();
        const std::string current = m_appearance.wallpaper();
        m_motion->setCurrent(current, motionSelected);
        m_user->setCurrent(current, imageSelected);
        m_system->setCurrent(current, imageSelected && !motionSelected);
        m_animate->setChecked(m_appearance.wallpaperAnimation());
        const int delay = m_appearance.wallpaperAnimationDelay();
        int index = 0;
        for (int i = 0; i < int(std::size(kAnimationDelays)); ++i) {
            if (std::abs(kAnimationDelays[i] - delay) < std::abs(kAnimationDelays[index] - delay))
                index = i;
        }
        m_delay->setCurrentIndex(index);
        m_delayRow->setEnabled(m_appearance.wallpaperAnimation());
        for (WallpaperGrid* grid : m_folderGrids)
            grid->setCurrent(current, imageSelected);
        m_swatches->setCurrent(m_appearance.backgroundColor(), m_appearance.backgroundType() == 1);
    }

    appearance::Appearance m_appearance;
    base::Subscription m_changed;
    base::Subscription m_folderImagesChanged;
    base::Subscription m_rejected;
    WallpaperGrid* m_user;
    WallpaperGrid* m_motion;
    std::vector<std::string> m_motionVideos;
    std::vector<std::string> m_motionPosters;
    SwitchRow* m_animate;
    ListRow* m_delayRow;
    RowComboBox* m_delay;
    std::unique_ptr<ConfirmDialog> m_rejection;
    WallpaperGrid* m_system;
    ColumnLayout* m_folderColumn;
    std::vector<std::string> m_folders;
    std::vector<WallpaperGrid*> m_folderGrids;
    ColorSwatches* m_swatches;
    Menu m_addMenu;
    std::unique_ptr<FileChooser> m_chooser;
};

} // namespace

static const PageRegistration registration("background", [](SettingsWindow& window) -> std::unique_ptr<Page> {
    return std::make_unique<WallpaperPage>(window);
});

} // namespace settings
