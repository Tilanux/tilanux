// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallerResources.h"

#include <utility>

static constexpr char kWordmark[] = "/usr/share/tilanux/wordmark.png";

static std::string& dataDirectory()
{
    static std::string directory = INSTALLER_DATA_DIR;
    return directory;
}

std::string dataPath(const std::string& name)
{
    return dataDirectory() + "/" + name;
}

void setDataDirectory(std::string directory)
{
    dataDirectory() = std::move(directory);
}

std::string wordmarkPath()
{
    return kWordmark;
}
