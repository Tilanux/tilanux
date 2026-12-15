// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "widgets/SearchField.h"

#include "base/I18n.h"
#include "widgets/Metrics.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace settings {

static constexpr double kHeight = 28;

SearchField::SearchField()
    : tilanux::ui::SearchField(tr("Search"))
{
    setIconMetrics(metrics::s, metrics::xs, metrics::xs);
    setLayoutHints({.fillWidth = true});
}

SizeF SearchField::sizeHint() const
{
    return {tilanux::ui::SearchField::sizeHint().width, kHeight};
}

} // namespace settings
