// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TITANIUM_CORE_LOGGING_H_
#define TITANIUM_CORE_LOGGING_H_

#include <string_view>

#include "base/logging.h"

namespace titanium::core {

using LogCategory = base::LogCategory;

// Applies `rules` (base::logging::setRules syntax) to every category.
void setLoggingRules(std::string_view rules);

} // namespace titanium::core

extern const titanium::core::LogCategory cfWayland;
extern const titanium::core::LogCategory cfSession;
extern const titanium::core::LogCategory cfDrm;
extern const titanium::core::LogCategory cfRender;
extern const titanium::core::LogCategory cfScene;
extern const titanium::core::LogCategory cfCompositor;
extern const titanium::core::LogCategory cfInput;
extern const titanium::core::LogCategory cfInputTransitions;
extern const titanium::core::LogCategory cfCursorTransitions;

#endif // TITANIUM_CORE_LOGGING_H_
