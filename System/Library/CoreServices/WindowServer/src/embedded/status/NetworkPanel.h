// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <xkbcommon/xkbcommon-keysyms.h>
#include "base/ThreadPool.h"
#include "base/Timer.h"
#include <algorithm>
#include "tilanux/networkmanager/Client.h"
#include "tilanux/networkmanager/Handler.h"
#include "tilanux/networkmanager/NetworkModel.h"
#include "tilanux/networkmanager/Variants.h"
#include "tilanux/networkmanager/WifiUtils.h"
#include "ui/Button.h"
#include "ui/Icon.h"
#include "ui/Label.h"
#include "ui/Painter.h"
#include "ui/ScrollView.h"
#include "ui/Theme.h"

namespace tilanux::embedded {
class ListButton final : public ui::Button
{
public:
    ListButton(std::string text, const char *icon) : ui::Button(std::move(text))
    {
        if (icon)
            m_icon = addChild<ui::ThemeIcon>(icon, 24);
    }
    void layout() override
    {
        ui::Button::layout();
        if (m_icon)
            m_icon->setGeometry({ui::Theme::current().largeSpacing, (geometry().height - 24) / 2, 24, 24});
    }
    void focusIn(ui::FocusReason reason) override
    {
        ui::Button::focusIn(reason);
        if (reason == ui::FocusReason::Keyboard && parent()) {
            if (auto *scroll = dynamic_cast<ui::ScrollView *>(parent()->parent()))
                scroll->ensureVisible(geometry());
        }
    }
private:
    ui::ThemeIcon *m_icon = nullptr;
};

class List final : public ui::View
{
public:
    explicit List(bool popup = false) : m_popup(popup) {}
    AccessibleRole accessibleRole() const override { return AccessibleRole::List; }
    void paint(ui::Painter &painter) override
    {
        if (m_popup) {
            const auto &theme = ui::Theme::current();
            painter.fillRoundedRect(localRect(), theme.menuRadius, theme.background);
            painter.strokeRoundedRect(localRect(), theme.menuRadius, theme.border);
        }
    }
    bool keyPress(const ui::KeyEvent &event) override
    {
        if (event.key != XKB_KEY_Up && event.key != XKB_KEY_Down && (!m_popup || event.key != XKB_KEY_Tab))
            return false;
        const auto &items = children();
        auto it = std::find_if(items.begin(), items.end(), [](const auto &item) { return item->hasFocus(); });
        if (it == items.end())
            return false;
        for (size_t i = 0; i < items.size(); ++i) {
            if (event.key == XKB_KEY_Down || (event.key == XKB_KEY_Tab && !(event.modifiers & ui::ShiftModifier))) {
                if (++it == items.end())
                    it = items.begin();
            } else {
                if (it == items.begin())
                    it = items.end();
                --it;
            }
            if ((*it)->acceptsFocus() && (*it)->isEnabled()) {
                (*it)->setFocus(ui::FocusReason::Keyboard);
                break;
            }
        }
        return true;
    }
    double heightForWidth(double width) const override { return position(width, false); }
    void layout() override { position(geometry().width, true); }
    ui::Label *label(std::string text)
    {
        auto *value = addChild<ui::Label>(std::move(text));
        value->setWrap(true);
        return value;
    }
    ui::Button *action(std::string text, std::function<void()> clicked, const char *icon = nullptr)
    {
        auto *button = addChild<ListButton>(std::move(text), m_popup ? nullptr : icon);
        button->onClicked = std::move(clicked);
        return button;
    }
private:
    bool m_popup;
    double position(double width, bool apply) const
    {
        const double gap = ui::Theme::current().mediumSpacing;
        double y = gap;
        for (auto &child : children()) {
            const double h = std::max(child->acceptsFocus() ? 36. : 20., child->heightForWidth(width - 2 * gap));
            if (apply)
                child->setGeometry({gap, y, width - 2 * gap, h});
            y += h + gap;
        }
        return y;
    }
};

class NetworkPanel
{
public:
    NetworkPanel();
    void refresh();
    void cancel();
    bool busy() const { return !m_connecting.empty() || m_check.isPending(); }
    bool connected() const { return !m_links.empty(); }
    std::function<void()> changed;
    std::function<void(bool)> joinPage;
    void wireless(List &list);
    void connectivity(List &list);

private:
    void schedule() { if (changed) changed(); }
    void beginJoin(const std::string &device);
    void finishJoin(const char *message);
    void join(const networkmanager::NetworkItem &item, const std::string &password);
    std::vector<std::string> m_links;
    std::string m_testResult, m_joined;
    networkmanager::Client *m_client = networkmanager::Client::instance();
    networkmanager::NetworkModel m_networks;
    networkmanager::Handler m_handler;
    networkmanager::NetworkItem m_selected;
    base::dbus::Match m_deviceState;
    std::string m_connecting, m_status;
    base::Job m_check;
    base::Timer m_timeout;
    std::vector<base::Subscription> m_connections;
};
} // namespace tilanux::embedded
