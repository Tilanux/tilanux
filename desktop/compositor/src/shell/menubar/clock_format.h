// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TITANIUM_SHELL_MENUBAR_CLOCK_FORMAT_H_
#define TITANIUM_SHELL_MENUBAR_CLOCK_FORMAT_H_

#include <string>

namespace titanium::shell::clock_format {

std::string pattern(const std::string &localeName, bool twentyFourHour);

// Empty when the pattern has a field that format cannot show.
std::string toLocaleFormat(const std::string &icuPattern);

bool showsSeconds(const std::string &format);

} // namespace titanium::shell::clock_format

#endif // TITANIUM_SHELL_MENUBAR_CLOCK_FORMAT_H_
