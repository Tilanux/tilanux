// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "ui/CellLayout.h"
#include "ui/Icon.h"
#include "ui/Keys.h"
#include "ui/Painter.h"
#include "ui/Theme.h"

#include <algorithm>

using namespace tilanux::ui;
using tilanux::i18n::tr;

class UtilitiesPage::Row : public View
{
public:
    Row(UtilitiesPage& page, Action action, const char* icon, std::string title, std::string detail)
        : m_page(page), m_action(action)
    {
        setAccessibleName(title + ". " + detail);
        m_icon = addChild<ThemeIcon>(icon, kArtwork);
        m_title = addLabel(this, std::move(title), 16, 600);
        m_detail = addLabel(this, std::move(detail), 13);
        m_title->setWrap(true);
        m_detail->setWrap(true);
        setTracksHover(true);
    }

    AccessibleRole accessibleRole() const override { return AccessibleRole::ListItem; }
    bool accessibleSelected() const override { return m_action == m_page.selection(); }
    bool acceptsPointer() const override { return true; }

    double heightForWidth(double width) const override
    {
        return std::max(kArtwork, textHeight(width)) + 32;
    }

protected:
    void layout() override
    {
        const auto bounds = localRect();
        const double width = bounds.width - kTextLeft - kCardPadding;
        const double top = rounding::centeredStart(bounds.height, textHeight(bounds.width));
        const double titleHeight = m_title->heightForWidth(width);
        m_icon->setGeometry({kCardPadding, rounding::centeredStart(bounds.height, kArtwork), kArtwork, kArtwork});
        m_title->setGeometry({kTextLeft, top, width, titleHeight});
        m_detail->setColor(Theme::current().text.withAlpha(0.72));
        m_detail->setGeometry({kTextLeft, top + titleHeight + 4, width, m_detail->heightForWidth(width)});
    }

    void paint(Painter& painter) override
    {
        const auto& theme = Theme::current();
        const RectF plate = localRect().adjusted(1, 3, -1, -3);
        if (accessibleSelected()) {
            painter.fillRoundedRect(plate, kCardRadius, theme.highlight.withAlpha(theme.darkMode ? 0.24 : 0.12),
                                    themeCorners());
            painter.strokeRoundedRect(plate, kCardRadius, theme.highlight, painter.borderWidth(2), themeCorners());
        } else if (isHovered()) {
            painter.fillRoundedRect(plate, kCardRadius, theme.text.withAlpha(0.05), themeCorners());
        }
    }

    void hoverChanged() override { requestPaint(); }

    void pointerPress(const PointerEvent& event) override
    {
        if (event.button != MouseButton::Left)
            return;
        m_double = event.clickCount == 2 && accessibleSelected();
        m_page.setFocus();
        m_page.select(m_action);
    }

    void pointerRelease(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left && m_double && localRect().contains(event.position)
            && accessibleSelected() && m_page.onActivated)
            m_page.onActivated();
        m_double = false;
    }

private:
    double textHeight(double width) const
    {
        const double available = width - kTextLeft - kCardPadding;
        return m_title->heightForWidth(available) + 4 + m_detail->heightForWidth(available);
    }

    static constexpr double kArtwork = 52;
    static constexpr double kTextLeft = kCardPadding + kArtwork + 18;
    UtilitiesPage& m_page;
    Action m_action;
    ThemeIcon* m_icon;
    Label* m_title;
    Label* m_detail;
    bool m_double = false;
};

UtilitiesPage::UtilitiesPage()
    : Page(Kind::Hero)
{
    setTitle(tr("Tilanux Utilities"));
    setAccessibleName(tr("Tilanux Utilities"));
    content()->addChild<Row>(*this, Action::Install, "system-software-install", tr("Install Tilanux"),
                             tr("Install Tilanux on this computer."));
    content()->addChild<Row>(*this, Action::Try, "desktop", tr("Try Tilanux"),
                             tr("Explore the live desktop without installing."));
    content()->addChild<Row>(*this, Action::DiskUtility, "gnome-disks", tr("Disk Utility"),
                             tr("Inspect and manage storage devices."));
}

void UtilitiesPage::select(Action action)
{
    m_selection = action;
    for (const auto& row : content()->children())
        row->requestPaint();
}

bool UtilitiesPage::keyPress(const KeyEvent& event)
{
    if (event.modifiers != NoModifier)
        return false;
    if (event.key == key::Up || event.key == key::Down) {
        const int next = int(m_selection) + (event.key == key::Down ? 1 : -1);
        select(Action(std::clamp(next, 0, int(Action::DiskUtility))));
        return true;
    }
    return false;
}

double UtilitiesPage::contentHeight(double width) const
{
    double height = 0;
    for (const auto& row : content()->children())
        height += row->heightForWidth(width);
    return height;
}

void UtilitiesPage::layoutContent()
{
    const double width = content()->geometry().width;
    double y = 0;
    for (const auto& row : content()->children()) {
        const double height = row->heightForWidth(width);
        row->setGeometry({0, y, width, height});
        y += height;
    }
}
