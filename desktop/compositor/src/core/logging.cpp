// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "core/logging.h"

namespace titanium::core {

void setLoggingRules(std::string_view rules)
{
    base::logging::setRules(rules);
}

} // namespace titanium::core

const titanium::core::LogCategory cfWayland("titanium.wayland");
const titanium::core::LogCategory cfSession("titanium.session");
const titanium::core::LogCategory cfDrm("titanium.drm");
const titanium::core::LogCategory cfRender("titanium.render");
const titanium::core::LogCategory cfScene("titanium.scene");
const titanium::core::LogCategory cfCompositor("titanium.compositor");
const titanium::core::LogCategory cfInput("titanium.input");
const titanium::core::LogCategory cfInputTransitions("titanium.input.transitions");
const titanium::core::LogCategory cfCursorTransitions("titanium.cursor.transitions");
