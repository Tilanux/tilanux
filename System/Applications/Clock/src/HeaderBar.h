// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "Page.h"

#include "ui/View.h"

#include <functional>
#include <memory>
#include <vector>

namespace tilanux::ui {
class Animation;
class SegmentedControl;
}

namespace clockapp {

// The header's tools over the window buttons' line: the tab switch centred
// on the window, the current page's buttons at the end. It lies in a
// ui::WindowHeader, under its buttons.
class HeaderBar : public tilanux::ui::View
{
public:
    // The gap between two plates at the end.
    static constexpr double kPlateGap = 8;
    static constexpr double kSwitchHeight = 28;

    HeaderBar();
    ~HeaderBar() override;

    tilanux::ui::SegmentedControl* tabSwitch() const { return m_tabs; }
    // The page's buttons, faded in when the tab changed.
    void setActions(std::vector<HeaderAction> actions, bool animated);
    // Where the plates and the switch are centred, from the header's top.
    double controlCentre() const;
    // The end buttons' area, in local coordinates, as of the last layout.
    tilanux::ui::RectF actionsRect() const;

protected:
    void layout() override;

private:
    class Actions;

    tilanux::ui::SegmentedControl* m_tabs;
    Actions* m_actions = nullptr;
    std::unique_ptr<tilanux::ui::Animation> m_fade;
};

} // namespace clockapp
