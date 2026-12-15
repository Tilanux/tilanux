// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include <string>
#include <vector>

#include "pages/wallpaper/Wallpapers.h"

using namespace settings;

TEST(Wallpapers, SortByFileNameWithNumbersByValue)
{
    std::vector<std::string> paths{"/a/b/img10.jpg", "/a/img2.jpg", "/c/Img1.png", "/b/img2.jpg"};
    wallpapers::sortByFileName(paths);
    EXPECT_EQ(paths, (std::vector<std::string>{"/c/Img1.png", "/a/img2.jpg", "/b/img2.jpg", "/a/b/img10.jpg"}));
    EXPECT_EQ(wallpapers::folderTitle("/home/user/Pictures/"), "Pictures");
    EXPECT_EQ(wallpapers::folderTitle("/srv/walls"), "walls");
}

// The motion collection's posters are motion wallpapers, not stills: before
// the service listed them, they turned up a second time among the stills.
TEST(Wallpapers, StillsLeaveOutTheMotionCollection)
{
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "tilanux-wallpapers-test";
    fs::remove_all(root);
    fs::create_directories(root / "motion");
    fs::create_directories(root / "nature");
    for (const fs::path& file : {root / "default.jpg", root / "nature" / "lake.png", root / "motion" / "clouds.jpg",
                                 root / "motion" / "clouds.mp4", root / ".hidden.jpg"})
        std::ofstream(file) << "x";
    std::vector<std::string> stills = wallpapers::stillImagesIn(root.string());
    std::sort(stills.begin(), stills.end());
    EXPECT_EQ(stills, (std::vector<std::string>{(root / "default.jpg").string(), (root / "nature" / "lake.png").string()}));
    fs::remove_all(root);
}
