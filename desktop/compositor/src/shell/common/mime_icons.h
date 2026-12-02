// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TITANIUM_SHELL_COMMON_MIME_ICONS_H_
#define TITANIUM_SHELL_COMMON_MIME_ICONS_H_

#include <string>

namespace titanium::shell {

// Touches the disk: call it on the file thread or a worker.
std::string mimeIconNameForFile(const std::string &path);

} // namespace titanium::shell

#endif // TITANIUM_SHELL_COMMON_MIME_ICONS_H_
