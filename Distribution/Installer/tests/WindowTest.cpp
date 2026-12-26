// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationClient.h"
#include "InstallerWindow.h"
#include "pages/Pages.h"

#include "ui/Application.h"
#include "base/EventLoop.h"
#include "platform/TestInput.h"
#include "ui/Keys.h"
#include "pages/PartitionPage.h"
#include "ui/AssistantFrame.h"

#include <gtest/gtest.h>

#include <ctime>

using namespace tilanux;
using namespace tilanux::ui::assistant;
using tilanux::ui::AssistantFrame;
using tilanux::ui::SummaryItem;

TEST(InstallerWindow, languages)
{
    int argc = 1;
    char name[] = "installer-tests";
    char* argv[] = {name, nullptr};
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    InstallationClient backend(nullptr);
    InstallerWindow window(backend);
    auto* frame = dynamic_cast<AssistantFrame*>(window.window().contentView());
    ASSERT_NE(frame, nullptr);
    EXPECT_EQ(window.window().size().width, kWindowWidth);
    EXPECT_EQ(window.window().size().height, kWindowHeight);
    EXPECT_FALSE(window.window().states().fullScreen);
    // The window has no header: its empty parts move it, its rows do not.
    window.window().show();
    window.window().grab();
    ui::TestInput::press(window.window(), {20, 20});
    ui::TestInput::release(window.window(), {20, 20});
    EXPECT_EQ(ui::TestInput::moveRequests(window.window()), 1);
    const auto origin = window.languagePage()->content()->mapToWindow({});
    ui::TestInput::click(window.window(), {origin.x + 24, origin.y + 20});
    EXPECT_EQ(ui::TestInput::moveRequests(window.window()), 1);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Language);
    ASSERT_TRUE(window.languagePage());
    EXPECT_EQ(window.languagePage()->selectedLanguage().code,
              installerLanguages()[installerLanguageFor(sessionLanguage())].code);

    auto& surface = window.window();
    ui::TestInput::setKeyboardFocus(surface, true);
    ui::TestInput::typeKey(surface, ui::key::End);
    EXPECT_EQ(window.languagePage()->selectedLanguage().code, installerLanguages().back().code);
    ui::TestInput::typeKey(surface, ui::key::Home);
    EXPECT_EQ(window.languagePage()->selectedLanguage().code, installerLanguages().front().code);
    ui::TestInput::typeKey(surface, ui::key::Return);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Utilities);
    ui::TestInput::typeKey(surface, ui::key::Return);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Utilities);
    ui::TestInput::typeKey(surface, ui::key::Down);
    EXPECT_EQ(window.utilitiesPage()->selection(), UtilitiesPage::Action::DiskUtility);
    app.setLanguageEnvironment({{"LANGUAGE", "ja"}});
    EXPECT_EQ(window.utilitiesPage()->selection(), UtilitiesPage::Action::DiskUtility);
    EXPECT_EQ(surface.focusView(), window.utilitiesPage());
    ui::TestInput::typeKey(surface, ui::key::Up);
    ui::KeyEvent repeat;
    repeat.key = ui::key::Return;
    repeat.repeat = true;
    ui::TestInput::pressKey(surface, repeat);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Utilities);
    ui::TestInput::typeKey(surface, ui::key::Return);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Disk);
    EXPECT_FALSE(window.utilitiesPage()->isEnabled());
    ui::TestInput::configureBounds(surface, 600, 480);
    surface.grab();
    EXPECT_LE(surface.size().width, 600);
    EXPECT_LE(surface.size().height, 480);
    EXPECT_LE(frame->other->geometry().x + frame->other->geometry().width, frame->back->geometry().x);
    ui::TestInput::configureBounds(surface, 1024, 742);
    surface.resize({kWindowWidth, kWindowHeight});

    // What was chosen stays when the pages are made again in another language.
    window.showStep(InstallerWindow::Step::Disk);
    window.diskPage()->setDisks({{"/dev/sda", "Disk A", 64'000'000'000, false, "snapshot"},
                                 {"/dev/sdb", "Disk B", 128'000'000'000, false, "snapshot"}},
                                DiskInfo{"/dev/sdb", "Disk B", 128'000'000'000, false, "snapshot"});

    installer::DiskLayout layout;
    layout.snapshot = "snapshot";
    layout.disk = "/dev/sdb";
    layout.table = "gpt";
    layout.size = 128'000'000'000;
    installer::PartitionPlan draft(layout);
    ASSERT_FALSE(draft.freeRegions().empty());
    const auto region = draft.freeRegions().front();
    ASSERT_TRUE(draft.add(region.start, region.size, "/", "ext4"));
    window.showStep(InstallerWindow::Step::Partition);
    window.partitionPage()->setPlanForCapture(draft);
    window.partitionPage()->select(0);

    const LanguagePage* language = window.languagePage();
    const DiskPage* disk = window.diskPage();
    app.setLanguageEnvironment({{"LANGUAGE", "de"}});

    EXPECT_EQ(window.step(), InstallerWindow::Step::Partition);
    EXPECT_EQ(window.languagePage(), language);
    EXPECT_NE(window.diskPage(), disk);
    ASSERT_TRUE(window.diskPage()->selectedDisk());
    EXPECT_EQ(window.diskPage()->selectedDisk()->path, "/dev/sdb");
    ASSERT_EQ(window.partitionPage()->plan().partitions().size(), 1u);
    EXPECT_EQ(window.partitionPage()->plan().partitions().front().mountPoint, "/");
    EXPECT_EQ(window.partitionPage()->selected(), 0);
    app.setLanguageEnvironment({{"LANGUAGE", ""}});

    // Summary text too long for its line wraps instead of being cut.
    SummaryItem item;
    item.setText("Ada", "ada · ada-pc");
    EXPECT_EQ(item.heightForWidth(kContentWidth), SummaryItem::kHeight);
    item.setText("Ada", "ada · " + std::string(60, 'm') + "-pc");
    EXPECT_GT(item.heightForWidth(kContentWidth), SummaryItem::kHeight);

    // Manual partitioning is reached from the disk page and the review goes
    // back to it; the automatic review goes straight from and back to the
    // destination.
    const auto click = [&surface](ui::View* button) {
        ASSERT_TRUE(button->isVisible());
        ASSERT_TRUE(button->isEnabled());
        ui::TestInput::click(surface, button->mapToWindow({button->geometry().width / 2, button->geometry().height / 2}));
    };
    // Navigation is ignored while a page transition runs; two frames, the
    // second after its 210 ms, finish one as on screen.
    const auto finishTransition = [&surface] {
        timespec clock {};
        clock_gettime(CLOCK_MONOTONIC, &clock);
        const uint64_t now = uint64_t(clock.tv_sec) * 1'000'000'000 + uint64_t(clock.tv_nsec);
        surface.grab(now);
        surface.grab(now + 240'000'000);
    };
    window.diskPage()->setDisks({{"/dev/sdb", "Disk B", 128'000'000'000, false, "snapshot"}},
                                DiskInfo{"/dev/sdb", "Disk B", 128'000'000'000, false, "snapshot"});
    window.showStep(InstallerWindow::Step::Disk);
    window.window().grab();
    click(frame->other);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Partition);
    window.showStep(InstallerWindow::Step::Summary);
    window.window().grab();
    click(frame->back);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Partition);
    window.showStep(InstallerWindow::Step::Disk);
    window.window().grab();
    click(frame->primary);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Summary);
    finishTransition();
    click(frame->back);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Disk);

    window.showStep(InstallerWindow::Step::Utilities);
    surface.grab();
    const auto& rows = window.utilitiesPage()->content()->children();
    ASSERT_EQ(rows.size(), 2u);
    const auto point = rows.front()->mapToWindow({32, 32});
    ui::TestInput::click(surface, point);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Utilities);
    ui::TestInput::click(surface, point);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Disk);
    window.showStep(InstallerWindow::Step::Disk);
    surface.onCloseRequested();
    ASSERT_NE(app.windows().back(), &surface);
    ui::TestInput::typeKey(*app.windows().back(), ui::key::Escape);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Disk);
    surface.onCloseRequested();
    ASSERT_NE(app.windows().back(), &surface);
    ui::TestInput::typeKey(*app.windows().back(), ui::key::Return);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Utilities);
    // The answered alerts' windows go on the next loop turn, as on Wayland
    // before the next key arrives.
    app.loop().dispatch();
    EXPECT_EQ(app.windows().back(), &surface);
    window.showStep(InstallerWindow::Step::Utilities);
    // At the chooser there is nowhere to hand off to: closing does nothing and
    // raises no dialog, since the installer is the whole installation session.
    ui::TestInput::typeKey(surface, 'w', ui::ControlModifier);
    EXPECT_EQ(app.windows().back(), &surface);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Utilities);

    // During a job the installer refuses to close and keeps its progress.
    window.showStep(InstallerWindow::Step::Progress);
    ui::TestInput::typeKey(surface, 'w', ui::ControlModifier);
    window.requestQuit();
    EXPECT_EQ(window.step(), InstallerWindow::Step::Progress);
    EXPECT_FALSE(frame->primary->isVisible());
    EXPECT_FALSE(frame->back->isVisible());
    EXPECT_FALSE(frame->other->isVisible());
}

TEST(InstallerWindow, workAreaChangesKeepNavigationReachable)
{
    int argc = 1;
    char name[] = "installer-tests";
    char* argv[] = {name, nullptr};
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    InstallationClient backend(nullptr);
    InstallerWindow window(backend);
    auto& surface = window.window();
    surface.show();
    auto& frame = dynamic_cast<AssistantFrame&>(*surface.contentView());
    using Step = InstallerWindow::Step;
    for (auto step : {Step::Language, Step::Utilities, Step::Disk, Step::Partition,
                      Step::Summary, Step::Progress, Step::Result}) {
        window.showStep(step);
        for (const auto area : {ui::SizeF{1024, 742}, ui::SizeF{600, 480}, ui::SizeF{1366, 742},
                                ui::SizeF{1920, 1054}}) {
            ui::TestInput::configureBounds(surface, int(area.width), int(area.height));
            surface.grab();
            EXPECT_EQ(window.step(), step);
            EXPECT_LE(surface.size().width, area.width);
            EXPECT_LE(surface.size().height, area.height);
            std::vector<ui::RectF> occupied;
            for (auto* button : {frame.primary, frame.back, frame.other}) {
                if (!button->isVisible())
                    continue;
                const auto box = button->geometry();
                EXPECT_GE(box.x, 0);
                EXPECT_GE(box.y, 0);
                EXPECT_GE(box.width, button->sizeHint().width);
                EXPECT_GT(box.height, 0);
                EXPECT_LE(box.x + box.width, surface.size().width);
                EXPECT_LE(box.y + box.height, surface.size().height);
                for (const auto& other : occupied)
                    EXPECT_TRUE(box.x + box.width <= other.x || other.x + other.width <= box.x
                                || box.y + box.height <= other.y || other.y + other.height <= box.y);
                occupied.push_back(box);
            }
            EXPECT_EQ(occupied.empty(), step == Step::Progress);
        }
    }
}

TEST(InstallerWindow, releasingWindowDisconnectsClientAndClosesModal)
{
    int argc = 1;
    char name[] = "installer-tests";
    char* argv[] = {name, nullptr};
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    InstallationClient backend(nullptr);
    const auto initial = app.windows().size();
    for (int cycle = 0; cycle < 3; ++cycle) {
        {
            InstallerWindow window(backend);
            window.window().show();
            // Closing raises a modal only from a configured step, where it
            // asks to return to Utilities.
            window.showStep(InstallerWindow::Step::Disk);
            window.requestQuit();
            auto* alert = app.windows().back();
            ASSERT_EQ(alert->transientParent(), &window.window());
            const auto count = app.windows().size();
            window.requestQuit();
            EXPECT_EQ(app.windows().size(), count);
            EXPECT_EQ(app.windows().back(), alert);
        }
        EXPECT_EQ(app.windows().size(), initial);
        EXPECT_FALSE(backend.onProgress);
        EXPECT_FALSE(backend.onFinished);
        EXPECT_FALSE(backend.onStorageChanged);
        app.setLanguageEnvironment({{"LANGUAGE", cycle % 2 ? "ja" : "de"}});
    }
}

TEST(InstallerWindow, storageSelectionAndDraft)
{
    int argc = 1;
    char name[] = "installer-tests";
    char* argv[] = {name, nullptr};
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    InstallationClient backend(nullptr);
    InstallerWindow window(backend);
    window.showStep(InstallerWindow::Step::Disk);
    auto& frame = dynamic_cast<AssistantFrame&>(*window.window().contentView());
    auto* page = window.diskPage();
    DiskInfo disk {"/dev/sda", "Same", installer::kMinimumDiskSize, false, "original"};
    DiskInfo other {"/dev/sdb", "Same", installer::kMinimumDiskSize, false, "other"};
    page->setDisks({});
    EXPECT_FALSE(frame.primary->isEnabled());
    page->setDisks({disk, other});
    EXPECT_FALSE(page->selectedDisk());
    page->setDisks({disk});
    EXPECT_TRUE(frame.primary->isEnabled());
    page->setLoading();
    page->setLoading();
    page->setDisks({other});
    EXPECT_FALSE(page->selectedDisk());
    page->setDisks({other}, other);
    page->setLoading();
    other.snapshot = "replacement";
    page->setDisks({other});
    EXPECT_FALSE(page->selectedDisk());
    disk.removable = true;
    page->setDisks({disk});
    EXPECT_FALSE(page->selectedDisk());
    disk.size = installer::kMinimumRootSize;
    page->setDisks({disk}, disk);
    EXPECT_TRUE(frame.other->isEnabled());
    EXPECT_FALSE(frame.primary->isEnabled());
    --disk.size;
    page->setDisks({disk}, disk);
    EXPECT_FALSE(frame.other->isEnabled());

    auto* pagePlan = window.partitionPage();
    installer::DiskLayout layout;
    layout.disk = other.path;
    layout.size = other.size;
    layout.snapshot = other.snapshot;
    auto plan = installer::PartitionPlan::eraseDisk(layout, true);
    pagePlan->setPlanForCapture(plan);
    pagePlan->select(1);
    pagePlan->setLoading(other.model);
    EXPECT_FALSE(pagePlan->isComplete());
    pagePlan->setLayout(layout, {"ext4", "vfat"});
    EXPECT_TRUE(pagePlan->plan().hasNewTable());
    EXPECT_EQ(pagePlan->selected(), 1);
    ASSERT_EQ(pagePlan->plan().partitions().size(), 2u);
    EXPECT_EQ(pagePlan->plan().partitions().back().mountPoint, "/");
    layout.snapshot = "external edit";
    pagePlan->setLoading(other.model);
    pagePlan->setLayout(layout, {"ext4", "vfat"});
    EXPECT_FALSE(pagePlan->plan().hasNewTable());
    EXPECT_FALSE(pagePlan->isComplete());
}

TEST(InstallerWindow, keyboardToReview)
{
    int argc = 1;
    char name[] = "installer-tests";
    char* argv[] = {name, nullptr};
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    InstallationClient backend(nullptr);
    InstallerWindow window(backend);
    auto& surface = window.window();
    surface.show();
    ui::TestInput::setKeyboardFocus(surface, true);
    uint64_t now = 1'000'000'000;
    const auto advance = [&] {
        surface.grab(now);
        now += 240'000'000;
        surface.grab(now);
    };
    const auto enter = [&] {
        ui::TestInput::typeKey(surface, ui::key::Return);
        advance();
    };
    advance();
    enter();
    ASSERT_EQ(window.step(), InstallerWindow::Step::Utilities);
    enter();
    ASSERT_EQ(window.step(), InstallerWindow::Step::Disk);
    window.diskPage()->setDisks({{"/dev/sda", "Disk A", 64'000'000'000, false, "snapshot"},
                                 {"/dev/sdb", "Disk B", 128'000'000'000, false, "snapshot"}});
    ui::TestInput::typeKey(surface, ui::key::Right);
    ui::TestInput::typeKey(surface, ui::key::Right);
    ASSERT_TRUE(window.diskPage()->selectedDisk());
    EXPECT_EQ(window.diskPage()->selectedDisk()->path, "/dev/sdb");
    // Automatic installation reviews straight from the destination.
    enter();
    ASSERT_EQ(window.step(), InstallerWindow::Step::Summary);
    // A held Return does not begin the installation.
    ui::KeyEvent repeated;
    repeated.key = ui::key::Return;
    repeated.repeat = true;
    ui::TestInput::pressKey(surface, repeated);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Summary);
    EXPECT_FALSE(backend.isRunning());
    // Return on the focused Back button steps back to the destination.
    enter();
    EXPECT_EQ(window.step(), InstallerWindow::Step::Disk);
}

TEST(InstallerWindow, rebootRefusal)
{
    namespace dbus = base::dbus;
    int argc = 1;
    char name[] = "installer-tests";
    char* argv[] = {name, nullptr};
    ui::Application::setHeadlessSessionBus(true);
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    ui::Application::setHeadlessSessionBus(false);
    auto service = dbus::Connection::open(dbus::Connection::Bus::Session, &app.loop());
    ASSERT_TRUE(service && app.sessionBus());
    int restarts = 0;
    dbus::Object session(service.get(), "/Session", "org.tilanux.Session");
    session.addMethod("reboot", "", "", [&](dbus::MethodCall& call) {
        ++restarts;
        call.replyError("org.tilanux.Session.Error.RestartFailed", "Refused");
    });
    ASSERT_TRUE(session.publish());
    ASSERT_TRUE(service->requestName("org.tilanux.Session"));
    InstallationClient backend(nullptr);
    InstallerWindow window(backend);
    auto& surface = window.window();
    surface.show();
    auto& frame = dynamic_cast<AssistantFrame&>(*surface.contentView());
    backend.onFinished(true, {});
    surface.grab();
    frame.primary->onClicked();
    frame.primary->onClicked();
    bool dismissed = false;
    const int check = app.loop().startTimer(std::chrono::milliseconds(10), true, [&] {
        if (app.windows().back() == &surface)
            return;
        dismissed = true;
        // The refused restart leaves the result window, re-enabled, in place.
        ui::TestInput::typeKey(*app.windows().back(), ui::key::Escape);
        EXPECT_EQ(window.step(), InstallerWindow::Step::Result);
        EXPECT_TRUE(frame.primary->isEnabled());
        app.quit(0);
    });
    const int timeout = app.loop().startTimer(std::chrono::seconds(5), false, [&] { app.quit(1); });
    EXPECT_EQ(app.run(), 0);
    app.loop().stopTimer(check);
    app.loop().stopTimer(timeout);
    EXPECT_TRUE(dismissed);
    EXPECT_EQ(restarts, 1);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Result);
    EXPECT_FALSE(surface.isHidden());
}
