// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include <gtest/gtest.h>

#include "ui/application.h"

using namespace tilanux::ui;

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    // The headless session: no display, the real loop the catalog's
    // sources and the workers' answers arrive through.
    Application application(argc, argv, Application::Platform::Headless);
    return RUN_ALL_TESTS();
}
