// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include "pages/listpage.h"

namespace store {

namespace ui = titanium::ui;

// What is installed on the machine: the catalog's installed records and
// the desktop entries no source describes, each with its own action.
class InstalledPage : public ListPage
{
public:
    explicit InstalledPage(StoreWindow& store);

protected:
    void catalogChanged() override;

private:
    void refresh();
};

} // namespace store
