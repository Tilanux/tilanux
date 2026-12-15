// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Application.h"

#include "base/I18n.h"
#include "ui/Application.h"

int main(int argc, char *argv[])
{
    using NativeApplication = tilanux::ui::Application;
    NativeApplication app(argc, argv, NativeApplication::Platform::Wayland,
                          NativeApplication::AppearanceSource::Local);
    app.setApplicationId("tilanux-services");
    tilanux::i18n::setDomain("tilanux-core");
    Application services;
    return app.run();
}
