// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "window/about_window.h"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include "base/dbus.h"
#include "base/i18n.h"
#include "base/process.h"
#include "base/thread_pool.h"
#include "pages/about/aboutformat.h"
#include "ui/application.h"
#include "ui/button.h"
#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/popup_glass.h"
#include "ui/theme.h"
#include "ui/window_header.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace settings {
namespace {

class AboutContent final : public View
{
public:
    AboutContent()
    {
        m_header = addChild<WindowHeader>(32);
        m_header->setCloseOnly(true);
        m_header->setButtonsCentered(true);
        m_device = addChild<ThemeIcon>("computer", 100);
        m_title = addChild<Label>("Tilanux");
        m_title->setFontSize(23);
        m_title->setWeight(600);
        m_model = addChild<Label>();
        m_model->setFontSize(12);
        m_model->setElide(Label::Elide::Middle);
        for (auto* label : {m_title, m_model}) {
            label->setTextAlignment(Label::TextAlignment::Center);
            label->setVerticallyCentered(true);
        }
        m_more = addChild<Button>(tr("More Info…"));
        m_more->onClicked = [this] {
            window()->requestActivationToken([](const std::string& token) {
                std::vector<std::string> environment;
                if (!token.empty())
                    environment.push_back("XDG_ACTIVATION_TOKEN=" + token);
                tilanux::base::Process::startDetached("tilanux-settings", {"-m", "about"}, {}, environment);
            });
        };
        m_read = tilanux::base::runInThread(tilanux::system::systemInfo, [this](const auto& info) {
            if (info.laptop)
                m_device->setIconName("computer-laptop");
            m_model->setText(info.model);
            m_model->setToolTip(info.model);
            addRow(tr("Processor"), info.cpu.model);
            for (const auto& gpu : info.graphics)
                addRow(tr("Graphics"), gpu.name);
            if (info.usableMemoryBytes)
                addRow(tr("Memory"), about::formatByteSize(*info.usableMemoryBytes));
            if (info.root)
                addRow(tr("Storage"), about::storage(info.root));
            addRow(tr("Version"), info.release);
            requestLayout();
        });
    }

    double heightForWidth(double) const override
    {
        return 238 + (m_model->text().empty() ? 0 : 21) + m_rows.size() * 23;
    }

protected:
    void layout() override
    {
        const double width = geometry().width;
        m_header->setGeometry({0, 0, width, 32});
        m_device->setGeometry({(width - 100) / 2, 28, 100, 100});
        m_title->setGeometry({16, 130, width - 32, 32});
        m_model->setGeometry({16, 162, width - 32, 21});
        m_model->setColor(Theme::current().disabledText);
        double y = 176 + (m_model->text().empty() ? 0 : 21);
        double split = 96;
        for (const auto& [key, value] : m_rows)
            split = std::max(split, key->sizeHint().width + 16);
        split = std::min(split, width * 0.42);
        for (const auto& [key, value] : m_rows) {
            key->setGeometry({12, y, split - 12, 23});
            key->setColor(Theme::current().disabledText);
            value->setGeometry({split + 10, y, width - split - 24, 23});
            y += 23;
        }
        const double w = std::min(width - 24, std::max(104.0, m_more->sizeHint().width));
        m_more->setGeometry({(width - w) / 2, y + 12, w, 26});
        if (window() && window()->backgroundGlassAvailable())
            window()->setBackgroundBlur(localRect(), Theme::current().windowRadius);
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
        value->setToolTip(text);
        for (auto* label : {key, value}) {
            label->setVerticallyCentered(true);
            label->setFontSize(12);
            label->setElide(Label::Elide::Right);
        }
        m_rows.emplace_back(key, value);
    }

    WindowHeader* m_header;
    ThemeIcon* m_device;
    Label* m_title;
    Label* m_model;
    Button* m_more;
    std::vector<std::pair<Label*, Label*>> m_rows;
    std::optional<bool> m_dark;
    tilanux::base::Job m_read;
};

} // namespace

int runAboutWindow(Application& application)
{
    constexpr auto service = "org.tilanux.About";
    constexpr auto path = "/About";
    auto* bus = application.sessionBus();
    if (bus && !bus->requestName(service)) {
        tilanux::base::dbus::Proxy existing(bus, service, path, service);
        existing.call("activate", application.takeActivationToken());
        return 0;
    }
    Window window;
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
    if (bus)
        object.publish();
    window.show();
    return application.run();
}

} // namespace settings
