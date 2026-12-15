// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Summary.h"

#include "platform/TestDriver.h"
#include "tilanux/system/SystemInfo.h"
#include "ui/Application.h"
#include "ui/Label.h"
#include "ui/Window.h"

#include <gtest/gtest.h>

TEST(SummaryTest, WrapsLongHardwareStringsAndOmitsUnknownMeasurements)
{
    tilanux::system::SystemInfo info;
    info.model = std::string(120, 'M');
    info.cpu.model = std::string(180, 'P');
    info.release = "Tilanux";
    tilanux::ui::Window window;
    showSummary(window, &info);
    tilanux::ui::TestDriver driver(window, [](const std::string& reason) { ADD_FAILURE() << reason; });
    driver.layout();
    ASSERT_FALSE(window.grab().isNull());
    EXPECT_EQ(driver.text("model"), info.model);
    auto values = driver.findAll<tilanux::ui::Label>("value");
    ASSERT_EQ(values.size(), 2u);
    EXPECT_EQ(values.front()->text(), info.cpu.model);
    EXPECT_GT(values.front()->geometry().height, 23);
    EXPECT_GE(values.front()->geometry().y, driver.frame("model").bottom());
    EXPECT_GE(driver.frame("more").y, values.back()->geometry().bottom());
    EXPECT_LE(driver.frame("more").bottom(), window.size().height);
}

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    tilanux::ui::Application application(argc, argv, tilanux::ui::Application::Platform::Headless);
    return RUN_ALL_TESTS();
}
