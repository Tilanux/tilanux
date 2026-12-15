// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "views/Context.h"

#include "Application.h"

namespace views {

Context::Context(Application& application, tilanux::ui::Window& window, ActionDispatcher& actions)
    : application(application)
    , model(application.model())
    , operations(application.operations())
    , actions(actions)
    , window(window)
{
}

} // namespace views
