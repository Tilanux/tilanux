// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "ui/Window.h"
#include "ui/Painter.h"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include "base/DBus.h"
#include "base/I18n.h"
#include "base/AppLauncher.h"
#include "base/ThreadPool.h"
#include "tilanux/system/SystemFormat.h"
#include "ui/Application.h"
#include "ui/Button.h"
#include "ui/Icon.h"
#include "ui/Keys.h"
#include "ui/Menu.h"
#include "ui/Label.h"
#include "ui/PopupGlass.h"
#include "ui/Theme.h"
#include "ui/WindowHeader.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace {

class Device final : public View
{
public:
    void setLaptop(bool laptop)
    {
        m_laptop = laptop;
        requestPaint();
    }

private:
    void paint(Painter& painter) override
    {
        const auto& theme = Theme::current();
        if (!m_laptop) {
            painter.fillRect({44, 67, 12, 12}, theme.disabledText);
            painter.fillRoundedRect({31, 79, 38, 4}, 2, theme.disabledText);
        }
        painter.fillRoundedRect({8, 16, 84, 54}, 5, Color::rgb(0x303338));
        painter.fillRoundedRect({11, 19, 78, 47}, 3, theme.highlight);
        if (m_laptop)
            painter.fillRoundedRect({2, 69, 96, 5}, 2, theme.disabledText);
    }

    bool m_laptop = false;
};

class AboutContent final : public View
{
public:
    AboutContent()
    {
        m_header = addChild<WindowHeader>(32);
        m_header->setCloseOnly(true);
        m_header->setButtonsCentered(true);
        m_device = addChild<Device>();
        m_title = addChild<Label>("Tilanux");
        m_title->setFontSize(23);
        m_title->setWeight(600);
        m_model = addChild<Label>();
        m_model->setFontSize(12);
        m_model->setWrap(true);
        m_model->setWrapAnywhere(true);
        for (auto* label : {m_title, m_model}) {
            label->setTextAlignment(Label::TextAlignment::Center);
            label->setVerticallyCentered(true);
        }
        m_more = addChild<Button>(tr("More Info…"));
        m_more->onClicked = [this] {
            window()->requestActivationToken([](const std::string& token) {
                if (auto* app = Application::instance())
                    app->launcher().launchSystem("tilanux-settings", {"-m", "about"}, {}, token);
            });
        };
        m_read = tilanux::base::runInThread(tilanux::system::systemInfo, [this](const auto& info) {
            m_device->setLaptop(info.laptop);
            m_model->setText(info.model);
            addRow(tr("Processor"), info.cpu.model);
            for (const auto& gpu : info.graphics)
                addRow(tr("Graphics"), gpu.name);
            if (info.usableMemoryBytes)
                addRow(tr("Memory"), tilanux::system::formatByteSize(*info.usableMemoryBytes));
            if (info.root)
                addRow(tr("Storage"), tilanux::system::storage(info.root));
            addRow(tr("Version"), info.release);
            requestLayout();
        });
    }

    double heightForWidth(double width) const override
    {
        return arrange(width, false);
    }

protected:
    void layout() override
    {
        arrange(geometry().width, true);
        if (window() && window()->backgroundGlassAvailable())
            window()->setBackgroundBlur(localRect(), Theme::current().windowRadius);
    }

    double arrange(double width, bool place) const
    {
        const double modelHeight = m_model->text().empty() ? 0 : std::max(21.0, m_model->heightForWidth(width - 32));
        if (place) {
            m_header->setGeometry({0, 0, width, 32});
            m_device->setGeometry({(width - 100) / 2, 28, 100, 100});
            m_title->setGeometry({16, 130, width - 32, 32});
            m_model->setGeometry({16, 162, width - 32, modelHeight});
            m_model->setColor(ColorId::DisabledText);
        }
        double y = 176 + modelHeight;
        double split = 96;
        for (const auto& row : m_rows)
            split = std::max(split, row.first->sizeHint().width + 16);
        split = std::min(split, width * 0.42);
        const double column = width - split - 24;
        for (const auto& [key, value] : m_rows) {
            const double height = std::max({23.0, key->heightForWidth(split - 12), value->heightForWidth(column)});
            if (place) {
                key->setGeometry({12, y, split - 12, height});
                value->setGeometry({split + 10, y, column, height});
            }
            y += height;
        }
        const double height = std::max(26.0, m_more->sizeHint().height);
        if (place) {
            const double w = std::min(width - 24, std::max(104.0, m_more->sizeHint().width));
            m_more->setGeometry({(width - w) / 2, y + 12, w, height});
        }
        return y + height + 36;
    }

    void paint(Painter&) override
    {
        const bool dark = Theme::current().darkMode;
        if (window()->backgroundGlassAvailable() && m_dark != dark) {
            m_dark = dark;
            window()->setBackgroundGlass(popupGlass(dark, SurfaceRole::Utility));
        }
    }

private:
    void addRow(const std::string& name, const std::string& text)
    {
        if (text.empty())
            return;
        auto* key = addChild<Label>(name);
        auto* value = addChild<Label>(text);
        key->setTextAlignment(Label::TextAlignment::Right);
        key->setColor(ColorId::DisabledText);
        for (auto* label : {key, value}) {
            label->setVerticallyCentered(true);
            label->setFontSize(12);
            label->setWrap(true);
            label->setWrapAnywhere(true);
        }
        m_rows.emplace_back(key, value);
    }

    WindowHeader* m_header;
    Device* m_device;
    Label* m_title;
    Label* m_model;
    Button* m_more;
    std::vector<std::pair<Label*, Label*>> m_rows;
    std::optional<bool> m_dark;
    tilanux::base::Job m_read;
};

} // namespace

int main(int argc, char** argv)
{
    Application application(argc, argv, "tilanux-system-information", "tilanux-settings");
    constexpr auto service = "org.tilanux.SystemInformation";
    constexpr auto path = "/SystemInformation";
    auto* bus = application.sessionBus();
    Menu menu;
    Window window;
    auto* appMenu = menu.addSubmenu(tr("System Information"));
    appMenu->setRole(MenuRole::Application);
    const auto close = appMenu->addItem(tr("Close"), [&application] { application.quit(); });
    appMenu->bindCommand(close, 'w', ControlModifier);
    window.setMainMenu(&menu);
    window.setTitle(tr("About Tilanux"));
    window.setUserResizable(false);
    if (window.backgroundGlassAvailable())
        PopupGlass::prepare(window);
    else
        window.setBackgroundColor(ColorId::AlertBackground);
    window.setContentView(std::make_unique<AboutContent>());
    window.resize({360, 0});
    window.setFitsContentHeight(true);
    window.addShortcut(NoModifier, key::Escape, [&application] { application.quit(); });
    tilanux::base::dbus::Object object(bus, path, service);
    object.addMethod("activate", [&window](const std::string& token) { window.activate(token); });
    if (bus && !object.publish())
        return 1;
    if (bus && !bus->requestName(service)) {
        tilanux::base::dbus::Proxy existing(bus, service, path, service);
        return existing.call("activate", application.takeActivationToken()).isError() ? 1 : 0;
    }
    window.show();
    return application.run();
}
