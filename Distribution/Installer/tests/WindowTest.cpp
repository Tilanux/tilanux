// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationClient.h"
#include "views/Page.h"
#include "InstallerWindow.h"
#include "pages/Pages.h"

#include "ui/Application.h"
#include "base/EventLoop.h"
#include "platform/TestInput.h"
#include "ui/Keys.h"
#include "ui/SearchField.h"
#include "pages/PartitionPage.h"
#include "ui/TextField.h"
#include "views/InstallerFrame.h"

#include <gtest/gtest.h>

using namespace tilanux;

static void findFields(ui::View* view, std::vector<ui::TextField*>& fields)
{
    if (auto* field = dynamic_cast<ui::TextField*>(view))
        fields.push_back(field);
    for (const auto& child : view->children())
        findFields(child.get(), fields);
}

TEST(InstallerWindow, languages)
{
    int argc = 1;
    char name[] = "installer-tests";
    char* argv[] = {name, nullptr};
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    InstallationClient backend(nullptr);
    InstallerWindow window(backend);
    auto* frame = dynamic_cast<InstallerFrame*>(window.window().contentView());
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
    EXPECT_EQ(window.utilitiesPage()->selection(), UtilitiesPage::Action::Try);
    app.setLanguageEnvironment({{"LANGUAGE", "ja"}});
    EXPECT_EQ(window.utilitiesPage()->selection(), UtilitiesPage::Action::Try);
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

    // What was chosen and typed stays when the pages are made again.
    window.showStep(InstallerWindow::Step::Account);
    window.diskPage()->setDisks({{"/dev/sda", "Disk A", 64'000'000'000, false, "snapshot"},
                                 {"/dev/sdb", "Disk B", 128'000'000'000, false, "snapshot"}},
                                DiskInfo{"/dev/sdb", "Disk B", 128'000'000'000, false, "snapshot"});
    std::vector<ui::TextField*> fields;
    findFields(window.accountPage(), fields);
    ASSERT_EQ(fields.size(), 5u);
    EXPECT_EQ(surface.focusView(), fields.front());
    for (ui::TextField* field : fields)
        field->setText("ada");
    window.progressPage()->setProgress(installer::kStageCopy, 0.5);
    installer::Options before;
    window.accountPage()->fill(before);
    EXPECT_TRUE(before.picture.empty() || installer::isValidPictureName(before.picture));

    window.timeZonePage()->setQuery("sing");
    installer::DiskLayout layout;
    layout.snapshot = "snapshot";
    layout.disk = "/dev/sdb";
    layout.table = "gpt";
    layout.size = 128'000'000'000;
    installer::PartitionPlan draft(layout);
    ASSERT_FALSE(draft.freeRegions().empty());
    const auto region = draft.freeRegions().front();
    ASSERT_TRUE(draft.add(region.start, region.size, "/", "ext4"));
    window.partitionPage()->setPlanForCapture(draft);
    window.partitionPage()->select(0);
    fields[1]->setFocus();
    fields[1]->select(0, 2);
    const LanguagePage* language = window.languagePage();
    const DiskPage* disk = window.diskPage();
    const std::string zone = window.timeZonePage()->selectedZone() ? window.timeZonePage()->selectedZone()->id : "";
    app.setLanguageEnvironment({{"LANGUAGE", "de"}});

    EXPECT_EQ(window.step(), InstallerWindow::Step::Account);
    EXPECT_EQ(window.languagePage(), language);
    ASSERT_EQ(surface.focusView(), fields[1]);
    EXPECT_EQ(fields[1]->selectedText(), "ad");
    EXPECT_NE(window.diskPage(), disk);
    ASSERT_TRUE(window.diskPage()->selectedDisk());
    EXPECT_EQ(window.diskPage()->selectedDisk()->path, "/dev/sdb");
    installer::Options options;
    window.accountPage()->fill(options);
    EXPECT_EQ(options.fullName, "ada");
    EXPECT_EQ(options.hostName, "ada");
    ASSERT_EQ(window.partitionPage()->plan().partitions().size(), 1u);
    EXPECT_EQ(window.partitionPage()->plan().partitions().front().mountPoint, "/");
    EXPECT_EQ(window.partitionPage()->selected(), 0);
    std::vector<ui::TextField*> search;
    findFields(window.timeZonePage(), search);
    ASSERT_EQ(search.size(), 1u);
    EXPECT_EQ(search.front()->text(), "sing");
    EXPECT_EQ(options.userName, "ada");
    EXPECT_EQ(options.password, "ada");
    EXPECT_EQ(options.picture, before.picture);
    EXPECT_TRUE(window.accountPage()->isComplete());
    EXPECT_EQ(window.timeZonePage()->selectedZone() ? window.timeZonePage()->selectedZone()->id : "", zone);
    app.setLanguageEnvironment({{"LANGUAGE", ""}});

    // Summary text too long for its line wraps instead of being cut.
    SummaryItem item;
    item.setText("Ada", "ada · ada-pc");
    EXPECT_EQ(item.heightForWidth(kContentWidth), SummaryItem::kHeight);
    item.setText("Ada", "ada · " + std::string(60, 'm') + "-pc");
    EXPECT_GT(item.heightForWidth(kContentWidth), SummaryItem::kHeight);

    // The button at the left of the disk page leads to the partitions, and
    // the way back from the account returns there.
    window.showStep(InstallerWindow::Step::Disk);
    window.window().grab();
    const auto click = [&surface](ui::View* button) {
        ASSERT_TRUE(button->isVisible());
        ASSERT_TRUE(button->isEnabled());
        ui::TestInput::click(surface, button->mapToWindow({button->geometry().width / 2, button->geometry().height / 2}));
    };
    click(frame->other);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Partition);
    window.showStep(InstallerWindow::Step::Account);
    window.window().grab();
    click(frame->back);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Partition);
    window.partitionPage()->setLayout(layout, {"ext4"});
    ASSERT_EQ(window.partitionPage()->plan().partitions().size(), 1u);
    EXPECT_EQ(window.partitionPage()->plan().partitions().front().mountPoint, "/");
    // The automatic branch returns to destination selection.
    window.showStep(InstallerWindow::Step::Disk);
    window.window().grab();
    click(frame->primary);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Account);
    window.showStep(InstallerWindow::Step::Account);
    window.window().grab();
    click(frame->back);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Disk);

    window.showStep(InstallerWindow::Step::Utilities);
    surface.grab();
    const auto& rows = window.utilitiesPage()->content()->children();
    ASSERT_EQ(rows.size(), 3u);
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
    window.showStep(InstallerWindow::Step::Utilities);
    ui::TestInput::typeKey(surface, 'w', ui::ControlModifier);
    ASSERT_NE(app.windows().back(), &surface);
    ui::TestInput::typeKey(*app.windows().back(), ui::key::Escape);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Utilities);

    window.showStep(InstallerWindow::Step::Progress);
    ui::TestInput::typeKey(surface, 'w', ui::ControlModifier);
    window.requestQuit();
    window.tryDesktop();
    EXPECT_EQ(window.step(), InstallerWindow::Step::Progress);
    EXPECT_FALSE(frame->primary->isVisible());
    EXPECT_FALSE(frame->back->isVisible());
    EXPECT_FALSE(frame->other->isVisible());

    // Shown again after the desktop: the chooser, never destination
    // selection, with no credentials, plan or device kept.
    window.showStep(InstallerWindow::Step::Account);
    window.diskPage()->setDisks({{"/dev/sdb", "Disk B", 128'000'000'000, false, "snapshot"}},
                                DiskInfo{"/dev/sdb", "Disk B", 128'000'000'000, false, "snapshot"});
    fields[3]->setText("ada");
    fields[4]->setText("ada");
    window.installationRequested(1);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Utilities);
    EXPECT_TRUE(fields[3]->text().empty());
    EXPECT_TRUE(fields[4]->text().empty());
    EXPECT_FALSE(window.diskPage()->selectedDisk());
    EXPECT_TRUE(window.partitionPage()->plan().partitions().empty());
    EXPECT_TRUE(window.utilitiesPage()->isEnabled());
    EXPECT_EQ(surface.focusView(), window.utilitiesPage());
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
    auto& frame = dynamic_cast<InstallerFrame&>(*surface.contentView());
    using Step = InstallerWindow::Step;
    for (auto step : {Step::Language, Step::Utilities, Step::Disk, Step::Partition, Step::Account,
                      Step::TimeZone, Step::Summary, Step::Progress, Step::Result}) {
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
    auto& frame = dynamic_cast<InstallerFrame&>(*window.window().contentView());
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
    enter();
    ASSERT_EQ(window.step(), InstallerWindow::Step::Account);
    const auto* first = surface.focusView();
    ui::KeyEvent held;
    held.key = ui::key::Return;
    held.repeat = true;
    ui::TestInput::pressKey(surface, held);
    EXPECT_EQ(surface.focusView(), first);
    for (const auto* value : {"Ada Lovelace", "adal", "ada-pc", "sample", "sample"}) {
        ui::TestInput::typeKey(surface, 'a', ui::ControlModifier);
        ui::TestInput::typeText(surface, value);
        enter();
    }
    ASSERT_EQ(window.step(), InstallerWindow::Step::TimeZone);
    ui::TestInput::typeText(surface, "no such city");
    EXPECT_FALSE(window.timeZonePage()->selectedZone());
    ui::TestInput::typeKey(surface, 'a', ui::ControlModifier);
    ui::TestInput::typeText(surface, "Singapore");
    enter();
    ASSERT_TRUE(window.timeZonePage()->selectedZone());
    EXPECT_EQ(window.timeZonePage()->selectedZone()->id, "Asia/Singapore");
    ui::TestInput::typeKey(surface, ui::key::Tab);
    ui::TestInput::typeKey(surface, ui::key::Tab);
    ui::TestInput::typeKey(surface, ui::key::Tab);
    enter();
    ASSERT_EQ(window.step(), InstallerWindow::Step::Summary);
    ui::KeyEvent repeated;
    repeated.key = ui::key::Return;
    repeated.repeat = true;
    ui::TestInput::pressKey(surface, repeated);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Summary);
    EXPECT_FALSE(backend.isRunning());
    EXPECT_EQ(surface.layoutDump().find("sample"), std::string::npos);
    enter();
    EXPECT_EQ(window.step(), InstallerWindow::Step::TimeZone);
}

TEST(InstallerWindow, accountOverridesAndValidation)
{
    int argc = 1;
    char name[] = "installer-tests";
    char* argv[] = {name, nullptr};
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    InstallationClient backend(nullptr);
    InstallerWindow window(backend);
    auto& surface = window.window();
    surface.show();
    window.showStep(InstallerWindow::Step::Account);
    surface.grab();
    ui::TestInput::setKeyboardFocus(surface, true);
    std::vector<ui::TextField*> fields;
    findFields(window.accountPage(), fields);
    ASSERT_EQ(fields.size(), 5u);
    auto type = [&](size_t index, const char* text) {
        fields.at(index)->setFocus();
        ui::TestInput::typeKey(surface, 'a', ui::ControlModifier);
        ui::TestInput::typeText(surface, text);
    };
    type(0, "Ada Lovelace");
    EXPECT_EQ(fields[1]->text(), "ada");
    EXPECT_EQ(fields[2]->text(), "ada-pc");
    type(1, "grace");
    EXPECT_EQ(fields[2]->text(), "grace-pc");
    type(2, "workstation");
    type(0, "Grace Hopper");
    EXPECT_EQ(fields[1]->text(), "grace");
    EXPECT_EQ(fields[2]->text(), "workstation");
    type(3, "a:b");
    type(4, "a:b");
    EXPECT_FALSE(window.accountPage()->isComplete());
    type(3, "synthetic");
    EXPECT_FALSE(window.accountPage()->isComplete());
    type(4, "synthetic");
    ASSERT_TRUE(window.accountPage()->isComplete());
    type(1, "root");
    EXPECT_FALSE(window.accountPage()->isComplete());
    type(1, "grace");
    type(0, "   ");
    EXPECT_FALSE(window.accountPage()->isComplete());
    type(0, "Grace Hopper");
    installer::Options profile;
    window.accountPage()->fillProfile(profile);
    EXPECT_TRUE(profile.password.empty());
    EXPECT_EQ(profile.hostName, "workstation");
    backend.onFinished(false, "Authorization denied");
    EXPECT_TRUE(fields[3]->text().empty());
    EXPECT_TRUE(fields[4]->text().empty());
    auto& frame = dynamic_cast<InstallerFrame&>(*surface.contentView());
    frame.other->onClicked();
    EXPECT_EQ(window.step(), InstallerWindow::Step::Utilities);
}

TEST(InstallerWindow, rebootRefusalAndKeepTrying)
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
    int handoffs = 0;
    dbus::Object session(service.get(), "/Session", "org.tilanux.Session");
    session.addMethod("reboot", "", "", [&](dbus::MethodCall& call) {
        ++restarts;
        call.replyError("org.tilanux.Session.Error.RestartFailed", "Refused");
    });
    dbus::Object shell(service.get(), "/LiveShell", "org.tilanux.LiveShell");
    shell.addMethod("tryDesktop", [&] {
        ++handoffs;
        return true;
    });
    ASSERT_TRUE(session.publish() && shell.publish());
    ASSERT_TRUE(service->requestName("org.tilanux.Session"));
    ASSERT_TRUE(service->requestName("org.tilanux.LiveShell"));
    InstallationClient backend(nullptr);
    InstallerWindow window(backend);
    auto& surface = window.window();
    surface.show();
    auto& frame = dynamic_cast<InstallerFrame&>(*surface.contentView());
    backend.onFinished(true, {});
    surface.grab();
    frame.primary->onClicked();
    frame.primary->onClicked();
    bool dismissed = false;
    const int check = app.loop().startTimer(std::chrono::milliseconds(10), true, [&] {
        if (dismissed) {
            // The installer outlives the handoff, its window kept for the
            // installation presentation shown again.
            if (handoffs == 1 && surface.contentView()->isEnabled())
                app.quit(0);
            return;
        }
        if (app.windows().back() == &surface)
            return;
        dismissed = true;
        ui::TestInput::typeKey(*app.windows().back(), ui::key::Escape);
        EXPECT_EQ(window.step(), InstallerWindow::Step::Result);
        EXPECT_TRUE(frame.primary->isEnabled());
        frame.other->onClicked();
        frame.other->onClicked();
    });
    const int timeout = app.loop().startTimer(std::chrono::seconds(5), false, [&] { app.quit(1); });
    EXPECT_EQ(app.run(), 0);
    app.loop().stopTimer(check);
    app.loop().stopTimer(timeout);
    EXPECT_TRUE(dismissed);
    EXPECT_EQ(restarts, 1);
    EXPECT_EQ(handoffs, 1);
    EXPECT_EQ(window.step(), InstallerWindow::Step::Result);
    EXPECT_FALSE(surface.isHidden());
}
