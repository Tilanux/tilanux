// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "HeaderBar.h"
#include "Style.h"

#include "base/EventLoop.h"
#include "ui/Animation.h"
#include "ui/Application.h"
#include "ui/HeaderButton.h"
#include "ui/HeaderButtonGroup.h"
#include "ui/Label.h"
#include "ui/Painter.h"
#include "ui/SegmentedControl.h"
#include "ui/Theme.h"
#include "ui/Window.h"
#include "ui/WindowControls.h"
#include "ui/WindowHeader.h"

#include <algorithm>
#include <cmath>
#include <memory>

using namespace tilanux::ui;

namespace clockapp {

static constexpr double kPlateHeight = HeaderButtonGroup::kSegment;
// The switch keeps this clear of the window buttons and the page's buttons.
static constexpr double kSwitchMargin = 12;
static constexpr double kSwitchMinimumWidth = 280;
// Around the widest tab's label, in every tab, as the tabs share the width.
static constexpr double kSwitchLabelPadding = 12;

// The page's buttons in a row: glyph buttons next to each other share a plate.
class HeaderBar::Actions : public View
{
public:
    explicit Actions(std::vector<HeaderAction> actions)
    {
        HeaderButtonGroup* group = nullptr;
        for (HeaderAction& action : actions) {
            if (action.glyph.empty()) {
                group = nullptr;
                auto* button = addChild<HeaderTextButton>(action.text, action.prominent);
                button->setEnabled(action.enabled);
                button->onClicked = action.triggered;
                button->setName("header:" + action.id);
                m_items.push_back(button);
                continue;
            }
            if (!group) {
                group = addChild<HeaderButtonGroup>();
                m_items.push_back(group);
            }
            HeaderButton* button = group->addButton(action.glyph);
            button->setName("header:" + action.id);
            button->setToolTip(action.text);
            button->setEnabled(action.enabled);
            button->onClicked = action.triggered;
        }
    }

    SizeF sizeHint() const override
    {
        double width = 0;
        for (const View* item : m_items)
            width += item->sizeHint().width;
        if (!m_items.empty())
            width += kPlateGap * double(m_items.size() - 1);
        return {width, kPlateHeight};
    }

protected:
    void layout() override
    {
        double x = 0;
        for (View* item : m_items) {
            const double width = item->sizeHint().width;
            item->setGeometry({x, 0, width, kPlateHeight});
            x += width + kPlateGap;
        }
    }

private:
    std::vector<View*> m_items;
};

HeaderBar::HeaderBar()
    : m_tabs(addChild<SegmentedControl>())
{
    m_tabs->setName("header:tabs");
    m_tabs->setFontSize(style::points(9.5));
    m_tabs->setPlateInset(0);
}

HeaderBar::~HeaderBar() = default;

void HeaderBar::setActions(std::vector<HeaderAction> actions, bool animated)
{
    // A button of the old row may be the one calling, from its click.
    if (m_actions) {
        std::shared_ptr<View> doomed(takeChild(m_actions));
        Application::instance()->loop().post([doomed] {});
    }
    m_actions = addChild<Actions>(std::move(actions));
    m_actions->setName("header:actions");
    requestLayout();
    if (m_fade)
        m_fade->stop();
    if (!animated || !window()) {
        m_actions->setOpacity(1);
        return;
    }
    if (!m_fade) {
        m_fade = std::make_unique<Animation>(window());
        m_fade->setDuration(std::chrono::milliseconds(220));
        m_fade->setEasing(Animation::Easing::OutCubic);
    }
    Actions* faded = m_actions;
    faded->setLayered(true);
    faded->setOpacity(0);
    m_fade->onUpdate = [faded](double value) { faded->setOpacity(value); };
    m_fade->onFinished = [faded] {
        faded->setOpacity(1);
        faded->setLayered(false);
    };
    m_fade->start();
}

double HeaderBar::controlCentre() const
{
    const auto* header = dynamic_cast<const WindowHeader*>(parent());
    const double top = header ? header->buttonsTop() : (geometry().height - window_controls::kButton) / 2;
    return top + window_controls::kButton / 2;
}

RectF HeaderBar::actionsRect() const
{
    return m_actions ? m_actions->geometry() : RectF{};
}

void HeaderBar::layout()
{
    const Window* window = this->window();
    const double scale = window ? window->scale() : 1;
    const double width = geometry().width;
    const double centre = controlCentre();

    // As far from the end as from the top, as the window buttons keep to the start.
    const double plateTop = style::snap(centre - kPlateHeight / 2, scale);
    double end = width - plateTop;
    if (m_actions) {
        const SizeF size = m_actions->sizeHint();
        end -= size.width;
        m_actions->setGeometry({style::snap(end, scale), plateTop, size.width, kPlateHeight});
    }

    // Centred on the window, moved aside only as far as the buttons beside it need.
    const auto* header = dynamic_cast<const WindowHeader*>(parent());
    const double start = (header ? header->leadingInset() : 0) + kSwitchMargin;
    const double stop = (m_actions && m_actions->sizeHint().width > 0 ? end : width - plateTop) - kSwitchMargin;
    double widest = 0;
    for (size_t i = 0; i < m_tabs->count(); ++i)
        widest = std::max(widest, m_tabs->implicitItemWidth(i));
    const double hint = (widest + 2 * kSwitchLabelPadding) * double(m_tabs->count()) + 2 * m_tabs->padding();
    const double switchWidth = std::clamp(std::max(kSwitchMinimumWidth, hint), 0.0, std::max(0.0, stop - start));
    const double x = std::max(start, std::min(stop - switchWidth, (width - switchWidth) / 2));
    m_tabs->setGeometry({style::snap(x, scale), style::snap(centre - kSwitchHeight / 2, scale),
                         style::snap(switchWidth, scale), kSwitchHeight});
}

} // namespace clockapp
