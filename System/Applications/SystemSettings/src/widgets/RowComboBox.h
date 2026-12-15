// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/RowComboBox.h"
#include "widgets/ListRow.h"

namespace settings {

// The toolkit's list-row choice, which a list row lets reach past its content edge.
class RowComboBox : public tilanux::ui::RowComboBox, public TrailingOverhang
{
public:
    using tilanux::ui::RowComboBox::RowComboBox;

    double trailingOverhang() const override { return tilanux::ui::RowComboBox::trailingOverhang(); }
};

} // namespace settings
