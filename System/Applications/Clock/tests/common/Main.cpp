// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/Theme.h"
#include "Icons.h"

#include "ui/Application.h"
#include "ui/Icon.h"

#include <gtest/gtest.h>

#include <string>

using namespace tilanux::ui;

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    Application application(argc, argv, Application::Platform::Headless);
    application.setApplicationId("tilanux-clock-tests");
    tilanux::ui::Theme::setApplicationDarkMode(true);
    for (const auto& [name, svg] : embeddedIcons())
        Icon::registerGlyph(std::string(name), std::string(svg));
    return RUN_ALL_TESTS();
}
