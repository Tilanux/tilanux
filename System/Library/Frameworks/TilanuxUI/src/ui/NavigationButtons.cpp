// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/NavigationButtons.h"

namespace tilanux::ui {

NavigationButtons::NavigationButtons()
    : m_back(addButton("chevron-left"))
    , m_forward(addButton("chevron-right"))
{
}

} // namespace tilanux::ui
