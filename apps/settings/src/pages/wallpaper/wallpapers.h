// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <vector>

namespace settings::wallpapers {

// The still images under backgrounds/tilanux in the system's data
// directories; the motion/ collection is the service's to list.
std::vector<std::string> system();
// The still images under `directory`, as system() collects them in each
// data directory: hidden entries and the top-level motion/ collection left out.
std::vector<std::string> stillImagesIn(const std::string& directory);

// Sorted by file name, not by path: a wallpaper library may hold
// subdirectories, and what is read in the grid is the name.
void sortByFileName(std::vector<std::string>& paths);
// The folder's own name, as a section title.
std::string folderTitle(const std::string& folder);

} // namespace settings::wallpapers
