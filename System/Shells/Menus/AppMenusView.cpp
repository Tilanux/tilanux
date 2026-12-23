// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Menus/AppMenusView.h"

#include <algorithm>
#include <optional>

#include <pwd.h>
#include <unistd.h>

#include "runtime/MainLoop.h"
#include "platform/EmbeddedWindow.h"
#include "tilanux/accounts/AccountPicture.h"
#include "tilanux/accounts/UserAccount.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Menus/BarItem.h"
#include "Shells/Menus/MenuBar.h"
#include "ui/ImageView.h"
#include "ui/Menu.h"
#include "ui/Painter.h"
#include "ui/Window.h"

namespace tilanux::shell {

class AppMenusView::Entry final : public BarItem
{
public:
    Entry(BarContext *bar, const AppMenusModel::Row &row)
        : BarItem(bar)
        , m_row(row)
    {
        if (!bar->installation() && row.kind == AppMenusModel::Kind::User) {
            setInsets(BarContext::kEdgeMargin - (BarContext::kItemGap - BarContext::kHighlightGap) / 2,
                      BarContext::kHighlightGap / 2);
            setGlyphWidth(BarContext::kIconSize);
            m_disc = addChild<Disc>();
            m_avatar = addChild<ui::ImageView>();
            m_avatar->setFillMode(ui::ImageView::FillMode::Stretch);
            m_avatar->setMipmap(true);
            m_avatar->setCornerRadius(BarContext::kIconSize / 2);
            m_avatar->setRendering(ui::ImageView::Rendering::MaskedLayer);
            m_avatar->onStatusChanged = [this](ui::ImageView::Status status) {
                m_disc->setVisible(status != ui::ImageView::Status::Ready);
            };
        } else {
            setInsets(BarContext::kHighlightGap / 2, BarContext::kHighlightGap / 2);
            m_label = addChild<BarLabel>();
            if (bar->installation())
                m_label->elideRight();
            if (row.kind == AppMenusModel::Kind::User) {
                setInsets(10, 6);
                m_label->setText("Tilanux");
                m_label->setWeight(600);
            } else {
                m_label->setText(row.title);
            }
        }
        updateLook();
    }

    bool hasAvatar() const { return m_avatar != nullptr; }
    const AppMenusModel::Row &row() const { return m_row; }

    double preferredWidth() const
    {
        if (m_avatar)
            return BarContext::kItemGap / 2 + BarContext::kEdgeMargin + BarContext::kIconSize
                    + BarContext::kSmallSpacing * 2;
        if (bar()->installation())
            return m_label->sizeHint().width + (m_row.kind == AppMenusModel::Kind::User ? 20 : 16);
        return BarContext::kItemGap + m_label->sizeHint().width + BarContext::kSmallSpacing * 2;
    }

    void setAvatar(const std::string &file, ui::Color color)
    {
        if (!m_avatar)
            return;
        m_disc->setColor(color);
        m_avatar->setSource(file);
        m_disc->setVisible(m_avatar->status() != ui::ImageView::Status::Ready);
    }

    void updateLook()
    {
        if (m_label) {
            if (m_row.kind == AppMenusModel::Kind::Application)
                m_label->setWeight(bar()->installation() || bar()->lightContents() ? 600 : 500);
            m_label->setTextColor(bar()->menuTextColor());
            m_label->setDropShadow(bar()->lightContents());
        }
        barChanged();
    }

protected:
    void layout() override
    {
        if (m_avatar) {
            m_disc->setGeometry(centred({BarContext::kIconSize, BarContext::kIconSize}));
            m_avatar->setGeometry(centred({BarContext::kIconSize, BarContext::kIconSize}));
        }
        if (m_label) {
            auto size = m_label->sizeHint();
            if (bar()->installation())
                size.width = std::min(size.width, std::max(0.0, geometry().width - 16));
            m_label->setGeometry(centred(size));
        }
    }

private:
    class Disc final : public ui::View
    {
    public:
        void setColor(ui::Color color)
        {
            if (color == m_color)
                return;
            m_color = color;
            requestPaint();
        }

    protected:
        void paint(ui::Painter &painter) override { painter.fillEllipse(localRect(), m_color); }

    private:
        ui::Color m_color;
    };

    const AppMenusModel::Row m_row;
    BarLabel *m_label = nullptr;
    Disc *m_disc = nullptr;
    ui::ImageView *m_avatar = nullptr;
};

AppMenusView::AppMenusView(Shell *shell, MenuBarAppMenusHost host)
    : m_host(std::move(host))
{
    setName("app-menus-view");
    MenuBar *menuBar = m_host.menuBar;
    m_model = std::make_unique<AppMenusModel>(shell, menuBar ? &menuBar->appMenuRegistrar() : nullptr,
                                              menuBar ? &menuBar->powerActions() : nullptr);

    m_subscriptions.push_back(m_model->switched.connect([this] {
        if (m_currentIndex > 0)
            close();
    }));
    m_subscriptions.push_back(m_model->rowsChanged.connect([this] { rebuildEntries(); }));
    m_subscriptions.push_back(
            m_model->activationRequested.connect([this](size_t row) { open(int(row), true); }));
    m_subscriptions.push_back(m_model->menuClosed.connect([this] { onMenuClosed(); }));

    if (const passwd *entry = getpwuid(getuid()))
        m_userColor = ui::Color::rgb(accounts::pictureColor(entry->pw_name));
    setUserIcon({});
    if (shell->bus()) {
        if (base::dbus::Connection *system = base::dbus::Connection::system(core::mainLoop())) {
            m_account = std::make_unique<accounts::UserAccount>(system);
            m_subscriptions.push_back(m_account->changed.connect([this] { setUserIcon(m_account->iconFileName()); }));
            setUserIcon(m_account->iconFileName());
        }
    }
    rebuildEntries();
}

AppMenusView::~AppMenusView()
{
    m_subscriptions.clear();
    m_switching = true;
    if (m_openMenu)
        m_openMenu->close();
    m_openMenu = nullptr;
    m_overflowMenu.reset();
    m_model.reset();
}

BarItem *AppMenusView::entry(size_t index) const
{
    return index < m_entries.size() ? m_entries[index] : nullptr;
}

void AppMenusView::setUserIcon(const std::string &file)
{
    m_userIcon = file;
    if (!m_entries.empty())
        m_entries.front()->setAvatar(m_userIcon, m_userColor);
}

void AppMenusView::barChanged()
{
    for (Entry *entry : m_entries)
        entry->updateLook();
    if (m_overflow)
        m_overflow->updateLook();
    requestLayout();
}

void AppMenusView::rebuildEntries()
{
    const std::vector<AppMenusModel::Row> &rows = m_model->rows();

    if (m_overflowMenu && m_overflowMenu->isOpen())
        close();
    if (m_host.bar->installation() && !m_overflow) {
        m_overflowMenu = std::make_unique<ui::Menu>();
        m_overflowMenu->onClosed = [this] { onMenuClosed(); };
        m_overflow = addChild<Entry>(m_host.bar, AppMenusModel::Row {AppMenusModel::Kind::Menu, "…"});
        m_overflow->setName("menu-overflow");
        m_overflow->onClicked = [this](const ui::PointerEvent &) { openOverflow(); };
        m_overflow->onEntered = [this] {
            if (m_openMenu && m_openMenu != m_overflowMenu.get())
                openOverflow();
        };
    }
    size_t keep = 0;
    while (!m_host.bar->installation() && keep < m_entries.size() && keep < rows.size() && m_entries[keep]->row() == rows[keep]
           && rows[keep].kind == AppMenusModel::Kind::User && m_entries[keep]->hasAvatar())
        ++keep;
    while (m_entries.size() > keep) {
        Entry *entry = m_entries.back();
        m_entries.pop_back();
        std::shared_ptr<ui::View> retired(takeChild(entry));
        // Its own pointer handling may be what is running.
        core::mainLoop()->post([retired] {});
    }
    for (size_t i = keep; i < rows.size(); ++i) {
        Entry *entry = addChild<Entry>(m_host.bar, rows[i]);
        entry->setName(rows[i].kind == AppMenusModel::Kind::User ? "user" : "entry-" + rows[i].title);
        const int index = int(i);
        entry->onClicked = [this, index](const ui::PointerEvent &event) {
            if (event.button != ui::MouseButton::Left)
                return;
            if (m_currentIndex == index) {
                close();
            } else if (m_model->hasMenu(size_t(index))) {
                open(index);
            } else {
                close();
                m_model->trigger(size_t(index));
            }
        };
        entry->onEntered = [this, index] {
            if (m_currentIndex != -1 && m_currentIndex != index)
                open(index);
        };
        m_entries.push_back(entry);
    }
    if (!m_entries.empty())
        m_entries.front()->setAvatar(m_userIcon, m_userColor);

    if (m_currentIndex >= 0) {
        const std::optional<size_t> row =
                m_openMenu && m_openMenu->isOpen() ? m_model->rowOf(m_openMenu) : std::nullopt;
        if (row)
            m_currentIndex = int(*row);
        else
            close();
    }
    for (size_t i = 0; i < m_entries.size(); ++i)
        m_entries[i]->setChecked(int(i) == m_currentIndex);
    requestLayout();
}

void AppMenusView::layout()
{
    double x = 0;
    const double height = geometry().height;
    double needed = 0;
    for (auto *entry : m_entries)
        needed += entry->preferredWidth();
    const double available = geometry().width;
    bool overflow = false;
    std::vector<bool> folded(m_entries.size());
    if (m_host.bar->installation() && m_overflow && needed > available) {
        for (size_t i = m_entries.size(); i-- > 0 && needed > available;) {
            if (m_entries[i]->row().kind != AppMenusModel::Kind::Menu)
                continue;
            if (!overflow)
                needed += m_overflow->preferredWidth();
            overflow = true;
            folded[i] = true;
            needed -= m_entries[i]->preferredWidth();
        }
    }
    if (m_overflow)
        m_overflow->setVisible(overflow);
    for (size_t i = 0; i < m_entries.size(); ++i) {
        Entry *entry = m_entries[i];
        entry->setVisible(!folded[i]);
        if (folded[i])
            continue;
        double width = entry->preferredWidth();
        if (m_host.bar->installation() && entry->row().kind == AppMenusModel::Kind::Application)
            width = std::max(0.0, width - std::max(0.0, needed - available));
        entry->setGeometry({x, 0, width, height});
        x += width;
    }
    if (overflow)
        m_overflow->setGeometry({x, 0, m_overflow->preferredWidth(), height});
}

void AppMenusView::openOverflow()
{
    const bool showing = m_overflowMenu->isOpen();
    close();
    if (showing)
        return;
    m_overflowMenu->clear();
    for (size_t i = 0; i < m_entries.size(); ++i) {
        if (!m_entries[i]->isVisible()) {
            m_overflowMenu->addItem(m_entries[i]->row().title, [this, i] {
                if (m_model->hasMenu(i))
                    open(int(i), true);
                else
                    m_model->trigger(i);
            });
        }
    }
    m_openMenu = m_overflowMenu.get();
    m_currentIndex = int(m_entries.size());
    m_overflow->setChecked(true);
    if (m_host.availableGeometry)
        m_openMenu->setAvailableGeometry(m_host.availableGeometry());
    m_openMenu->popupFor(m_overflow, 0);
    if (!m_openMenu->isOpen())
        close();
}

void AppMenusView::open(int index, bool keyboard)
{
    ui::Window *window = this->window();
    if (!window)
        return;
    // Keyboard activation can precede the first frame of a rebuilt menu bar.
    if (auto *embedded = dynamic_cast<ui::EmbeddedWindow *>(window))
        embedded->updateLayout();
    if (index < 0 || size_t(index) >= m_entries.size())
        return;
    Entry *entry = m_entries[size_t(index)];
    if (!entry->isVisible() && m_overflow)
        entry = m_overflow;
    if (m_overflow)
        m_overflow->setChecked(entry == m_overflow);
    ui::Menu *menu = m_model->menuAt(size_t(index));
    if (!menu)
        return;

    if (m_host.closePanels)
        m_host.closePanels();
    if (m_host.closeTrayMenu)
        m_host.closeTrayMenu();

    m_switching = true;
    if (m_openMenu && m_openMenu != menu)
        m_openMenu->close();
    m_switching = false;

    m_currentIndex = index;
    m_openMenu = menu;
    for (size_t i = 0; i < m_entries.size(); ++i)
        m_entries[i]->setChecked(int(i) == m_currentIndex);

    const ui::PointF at = entry->mapToWindow({entry->leftInset(), entry->geometry().height});
    menu->setAvailableGeometry(m_host.availableGeometry ? std::optional<ui::RectF>(m_host.availableGeometry())
                                                        : std::nullopt);
    menu->onNavigateLeft = [this] { step(-1); };
    menu->onNavigateRight = [this] { step(1); };
    m_switching = true;
    menu->close();
    m_switching = false;
    // `keyboard` is ignored: no row is lit until a key or the pointer picks
    // one.
    (void)keyboard;
    menu->popupAt(window, at);
    if (!menu->isOpen())
        onMenuClosed();
}

void AppMenusView::close()
{
    ui::Menu *menu = m_openMenu;
    m_currentIndex = -1;
    if (m_overflow)
        m_overflow->setChecked(false);
    m_openMenu = nullptr;
    for (Entry *entry : m_entries)
        entry->setChecked(false);
    if (menu) {
        m_switching = true;
        menu->close();
        m_switching = false;
    }
}

void AppMenusView::onMenuClosed()
{
    if (m_switching)
        return;
    if (m_openMenu && m_openMenu->isOpen())
        return;
    close();
}

void AppMenusView::step(int step)
{
    const int count = int(m_entries.size());
    for (int offset = 1; offset < count; ++offset) {
        const int index = ((m_currentIndex + step * offset) % count + count) % count;
        if (m_model->hasMenu(size_t(index))) {
            open(index, true);
            return;
        }
    }
}

} // namespace tilanux::shell
