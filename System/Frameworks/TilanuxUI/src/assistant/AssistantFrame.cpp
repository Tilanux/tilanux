// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/AssistantFrame.h"

#include "ui/Keys.h"
#include "ui/ScrollView.h"
#include "ui/Window.h"
#include "ui/WindowHeader.h"

#include <algorithm>

namespace tilanux::ui {

using namespace assistant;

namespace {

class PageHost final : public View
{
public:
    SizeF sizeHint() const override
    {
        double width = 0;
        for (const auto& page : children()) {
            if (page->isVisible())
                width = std::max(width, static_cast<AssistantPage*>(page.get())->minimumContentWidth());
        }
        return {width + 2 * kWindowMargin, 0};
    }

    double heightForWidth(double width) const override
    {
        double height = 0;
        for (const auto& page : children()) {
            if (page->isVisible())
                height = std::max(height, page->heightForWidth(width));
        }
        return height;
    }

protected:
    void layout() override
    {
        for (const auto& page : children())
            page->setGeometry(localRect());
    }
};

// A second press on Continue belongs to the previous step.
class NavigationButton final : public DialogButton
{
public:
    using DialogButton::DialogButton;

protected:
    void pointerPress(const PointerEvent& event) override
    {
        if (event.clickCount == 1)
            DialogButton::pointerPress(event);
    }

    bool keyPress(const KeyEvent& event) override
    {
        if (event.repeat && event.key == key::Space)
            return true;
        return DialogButton::keyPress(event);
    }
};

} // namespace

AssistantFrame::AssistantFrame()
{
    m_header = addChild<WindowHeader>(window_controls::kDialogHeaderHeight);
    m_header->setContentUnderButtons(true);
    m_header->setCloseOnly(true);
    m_title = m_header->setContent<Label>();
    m_title->setTextAlignment(Label::TextAlignment::Center);
    m_title->setWeight(600);
    m_title->setVerticallyCentered(true);
    m_viewport = addChild<ScrollView>();
    m_viewport->setScrollDirections(true, true);
    pages = m_viewport->setContent<PageHost>();
    LayoutHints hints;
    hints.fillWidth = hints.fillHeight = true;
    pages->setLayoutHints(hints);
    other = addChild<NavigationButton>();
    back = addChild<NavigationButton>();
    primary = addChild<NavigationButton>(std::string(), true);
}

void AssistantFrame::setHeaderVisible(bool visible)
{
    m_header->setVisible(visible);
    m_viewport->requestLayout();
    requestLayout();
}

void AssistantFrame::setTitle(std::string title)
{
    m_title->setText(std::move(title));
}

void AssistantFrame::resetScroll()
{
    m_viewport->setScrollPosition({});
}

bool AssistantFrame::keyPress(const KeyEvent& event)
{
    if ((event.key == key::PageUp || event.key == key::PageDown) && event.modifiers == NoModifier) {
        auto offset = m_viewport->scrollPosition();
        offset.y += m_viewport->geometry().height * (event.key == key::PageUp ? -1 : 1);
        m_viewport->setScrollPosition(offset);
        return true;
    }
    if ((event.key != key::Return && event.key != key::KeypadEnter) || event.modifiers != NoModifier)
        return false;
    if (!event.repeat) {
        if (back->hasFocus())
            back->onClicked();
        else if (other->hasFocus())
            other->onClicked();
        else
            onContinue();
    }
    return true;
}

void AssistantFrame::pointerPress(const PointerEvent& event)
{
    if (event.button == MouseButton::Left && window())
        window()->startMove();
}

void AssistantFrame::layout()
{
    const RectF inside = localRect();
    const double top = m_header->isVisible() ? m_header->sizeHint().height : 0;
    m_header->setGeometry({0, 0, inside.width, top});
    const double right = inside.width - kWindowMargin;
    double x = right;
    double y = inside.height - kWindowMargin;
    double height = kButtonHeight;
    double preferredWidth = 0;
    for (DialogButton* button : {primary, back, other}) {
        if (!button->isVisible())
            continue;
        const auto size = button->sizeHint();
        height = std::max(height, size.height);
        preferredWidth += (preferredWidth > 0 ? 12 : 0) + std::max(112.0, size.width);
    }
    const double minimum = preferredWidth <= inside.width - 2 * kWindowMargin ? 112 : 96;
    for (DialogButton* button : {primary, back, other}) {
        if (!button->isVisible())
            continue;
        const double width = std::max(minimum, button->sizeHint().width);
        if (x - width < kWindowMargin && x < right) {
            x = right;
            y -= height + 12;
        }
        button->setGeometry({button == other ? kWindowMargin : x - width, y - height, width, height});
        x -= width + 12;
    }
    const double bottom = primary->isVisible() ? y - height - 22 : inside.height;
    m_viewport->setGeometry({0, top, inside.width, std::max(0.0, bottom - top)});
}

} // namespace tilanux::ui
