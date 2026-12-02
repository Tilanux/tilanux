// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>

#include "base/event_loop.h"
#include "ui/application.h"
#include "ui/text_configuration.h"

titanium::base::EventLoop* g_hostLoop = nullptr;

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    titanium::ui::setTextConfigurationFile(TITANIUM_TOOLKIT_TEST_FONTS_CONF);
    // As the compositor does: the host's loop exists first and is shared.
    titanium::base::EventLoop hostLoop;
    g_hostLoop = &hostLoop;
    titanium::ui::Application application(argc, argv,
                                          titanium::ui::Application::Platform::Embedded);
    return RUN_ALL_TESTS();
}
