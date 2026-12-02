// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TITANIUM_CORE_PREFERENCES_H_
#define TITANIUM_CORE_PREFERENCES_H_

#include <string>
#include <string_view>

namespace titanium {

std::string preferencesDirectory();

// Each file has one writer, the process it is named after.
std::string preferencesFile(std::string_view process);

// Empty restores the user's.
void setConfigHomeForTesting(std::string configHome);

} // namespace titanium

#endif // TITANIUM_CORE_PREFERENCES_H_
