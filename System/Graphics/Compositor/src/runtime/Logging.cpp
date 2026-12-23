// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "runtime/Logging.h"

namespace tilanux::core {

void setLoggingRules(std::string_view rules)
{
    base::logging::setRules(rules);
}

} // namespace tilanux::core

const tilanux::core::LogCategory cfWayland("tilanux.wayland");
const tilanux::core::LogCategory cfSession("tilanux.session");
const tilanux::core::LogCategory cfDrm("tilanux.drm");
const tilanux::core::LogCategory cfRender("tilanux.render");
const tilanux::core::LogCategory cfScene("tilanux.scene");
const tilanux::core::LogCategory cfCompositor("tilanux.compositor");
const tilanux::core::LogCategory cfInput("tilanux.input");
const tilanux::core::LogCategory cfInputTransitions("tilanux.input.transitions");
const tilanux::core::LogCategory cfCursorTransitions("tilanux.cursor.transitions");
