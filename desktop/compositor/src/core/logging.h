// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TILANUX_CORE_LOGGING_H_
#define TILANUX_CORE_LOGGING_H_

#include <string_view>

#include "base/logging.h"

namespace tilanux::core {

using LogCategory = base::LogCategory;

// Applies `rules` (base::logging::setRules syntax) to every category.
void setLoggingRules(std::string_view rules);

} // namespace tilanux::core

extern const tilanux::core::LogCategory cfWayland;
extern const tilanux::core::LogCategory cfSession;
extern const tilanux::core::LogCategory cfDrm;
extern const tilanux::core::LogCategory cfRender;
extern const tilanux::core::LogCategory cfScene;
extern const tilanux::core::LogCategory cfCompositor;
extern const tilanux::core::LogCategory cfInput;
extern const tilanux::core::LogCategory cfInputTransitions;
extern const tilanux::core::LogCategory cfCursorTransitions;

#endif // TILANUX_CORE_LOGGING_H_
