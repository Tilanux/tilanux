// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <tilanux/system/Notifications.h>
#include <ui/Application.h>
#include <ui/Button.h>
#include <ui/FileChooser.h>
#include <ui/Keys.h>
#include <ui/Label.h>
#include <ui/Layout.h>
#include <ui/ListView.h>
#include <ui/Menu.h>
#include <ui/Painter.h>
#include <ui/SegmentedControl.h>
#include <ui/Theme.h>
#include <ui/Window.h>
#include <ui/WindowHeader.h>

using namespace tilanux::ui;

class AccentRule final : public View
{
public:
    SizeF sizeHint() const override { return {1, 3}; }

private:
    void paint(Painter& painter) override
    {
        painter.fillRect(localRect(), Theme::current().highlight);
    }
};

int main(int argc, char** argv)
{
    const bool verify = argc > 1 && std::string_view(argv[1]) == "--verify";
    Application app(argc, argv, verify ? Application::Platform::Headless : Application::Platform::Wayland);
    app.setApplicationId("org.example.DocumentList");
    std::vector<std::string> documents;
    for (int i = verify ? 2 : 1; i < argc; ++i)
        documents.emplace_back(argv[i]);
    std::vector<std::string> visible;
    Menu menu;
    Window window;
    tilanux::system::Notifications notifications(app.sessionBus());
    FileChooser chooser(&window);
    chooser.setMode(FileChooser::Mode::OpenFiles);
    const auto open = [&] { chooser.open(); };
    const auto quit = [&] { app.quit(); };
    auto* file = menu.addSubmenu("File");
    file->bindCommand(file->addItem("Open…", open), 'o', ControlModifier);
    file->bindCommand(file->addItem("Quit", quit), 'q', ControlModifier);
    window.setMainMenu(&menu);
    window.onCloseRequested = quit;
    window.setTitle("Document List");
    auto column = std::make_unique<Column>();
    column->setSpacing(8);
    column->addChild<WindowHeader>();
    auto* tools = column->addChild<Row>();
    tools->setSpacing(8);
    tools->addChild<Button>("Open…")->onClicked = open;
    auto* order = tools->addChild<SegmentedControl>(std::vector<std::string>{"Added", "Name"});
    auto* style = tools->addChild<SegmentedControl>();
    style->setIconItems({{"list", "Full paths"}, {"grid", "File names"}});
    column->addChild<AccentRule>();
    auto* list = column->addChild<ListView>();
    list->setLayoutHints({.fillWidth = true, .fillHeight = true});
    auto* status = column->addChild<Label>("Choose documents to list");
    list->createItem = [] { return std::make_unique<Label>(); };
    list->bindItem = [&](View* row, size_t index) {
        static_cast<Label*>(row)->setText(visible.at(index));
    };
    const auto refresh = [&](int) {
        visible = documents;
        if (style->currentIndex())
            for (auto& path : visible)
                path = std::filesystem::path(path).filename().string();
        if (order->currentIndex())
            std::sort(visible.begin(), visible.end());
        list->setRowCount(visible.size());
        list->reload();
    };
    order->onCurrentChanged = refresh;
    style->onCurrentChanged = refresh;
    chooser.onAccepted = [&](const auto& paths, const auto&) {
        documents.insert(documents.end(), paths.begin(), paths.end());
        refresh(0);
        notifications.post(app.applicationId(), "folder-documents", "Document List",
                           std::to_string(paths.size()) + " added", 4000,
                           [status](uint32_t id) { status->setText(id ? "Added" : "Notification unavailable"); });
    };
    chooser.onRejected = [status] { status->setText("No documents selected"); };
    refresh(0);
    window.setContentView(std::move(column));
    window.resize({540, 360});
    window.show();
    if (verify) {
        if (documents.size() < 2 || window.grab().isNull())
            return 1;
        const auto* row = dynamic_cast<Label*>(list->itemForRow(0));
        if (!row || row->text() != documents.front() || style->count() != 2)
            return 1;
        style->setCurrentIndex(1);
        order->setCurrentIndex(1);
        refresh(1);
        window.setAppearanceMode(true);
        if (window.grab().isNull() || !window.effectiveDarkMode())
            return 1;
        row = dynamic_cast<Label*>(list->itemForRow(0));
        const auto filename = [](const auto& path) { return std::filesystem::path(path).filename().string(); };
        const auto first = std::min_element(documents.begin(), documents.end(),
                                            [&](const auto& a, const auto& b) { return filename(a) < filename(b); });
        return row && row->text() == filename(*first) && list->rowCount() == documents.size() ? 0 : 1;
    }
    return app.run();
}
