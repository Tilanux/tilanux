// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>

// The path of one of the installer's own files, such as
// "tilanux-installer-autostart.desktop".
std::string dataPath(const std::string& name);
void setDataDirectory(std::string directory);

// The Tilanux wordmark, the OS identity every program shares; packaged by
// tilanux-release at /usr/share/tilanux/wordmark.png.
std::string wordmarkPath();
