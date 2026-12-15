// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: MIT
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ProcessHelper.h"

#include <filesystem>
#include <unistd.h>

#include "base/DBus.h"
#include "base/Paths.h"
#include "base/AppLauncher.h"
#include "ui/Application.h"
#include "base/Strings.h"
#include "base/URL.h"

namespace strings = tilanux::base::strings;

namespace ProcessHelper
{

// An absolute or home-relative path becomes a file URL, anything else stays a link.
static std::string fromUserInput(const std::string& text)
{
    const std::string trimmed(strings::trimmed(text));
    if (trimmed.starts_with('/'))
        return tilanux::base::url::fromLocalFile(trimmed);
    if (trimmed.starts_with("~/"))
        return tilanux::base::url::fromLocalFile(tilanux::base::paths::home() + trimmed.substr(1));
    return trimmed;
}

void openUrl(const std::string& url)
{
    const auto uri = fromUserInput(url);
    if (uri.empty() || uri.front() == '-' || uri.find('\0') != std::string::npos)
        return;
    if (auto* app = tilanux::ui::Application::instance())
        app->launcher().launchCommand({"/usr/bin/xdg-open", uri}, {}, {});
}

bool openFileManager(const std::string& path)
{
    using namespace tilanux::base;
    return presentFiles(dbus::Connection::session(), FilePresentation::OpenFolders,
                        {url::fromLocalFile(path)}, std::to_string(getpid()));
}

bool showInFileManager(const std::string& path)
{
    using namespace tilanux::base;
    return presentFiles(dbus::Connection::session(), FilePresentation::SelectItems,
                        {url::fromLocalFile(path)}, std::to_string(getpid()));
}

std::string existingPath(const std::string& text, const std::string& baseDir)
{
    std::string path(strings::trimmed(text));

    if (path.empty() || path.find('\n') != std::string::npos || strings::utf16Length(path) > 4096)
        return std::string();

    // Shells print quoted names for paths with spaces.
    if (path.size() > 1 && (path.front() == '\'' || path.front() == '"') && path.back() == path.front())
        path = path.substr(1, path.size() - 2);

    if (path == "~" || path.starts_with("~/"))
        path.replace(0, 1, tilanux::base::paths::home());

    // Relative to baseDir, cleaned lexically; symbolic links are not resolved.
    std::error_code error;
    const std::filesystem::path base = baseDir.empty() ? std::filesystem::current_path(error) : std::filesystem::path(baseDir);
    std::filesystem::path full = std::filesystem::path(path).is_absolute() ? std::filesystem::path(path) : base / path;
    full = full.lexically_normal();
    std::string result = full.string();
    while (result.size() > 1 && result.back() == '/')
        result.pop_back();

    return std::filesystem::exists(full, error) ? result : std::string();
}

}
