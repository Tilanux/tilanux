// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "base/I18n.h"
#include "base/Signal.h"
#include "ui/CellLayout.h"
#include "widgets/Card.h"
#include "widgets/ListRow.h"
#include "widgets/RowIcon.h"
#include "window/Page.h"
#include "window/PageList.h"
#include "window/SettingsWindow.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace settings::general {

namespace {

// The system-wide pages, in cards of what belongs together: the machine and
// its updates, the clock and the language, the default applications.
class GeneralPage : public Page
{
public:
    explicit GeneralPage(SettingsWindow& window)
        : Page(window, tr("General"))
    {
        const std::vector<std::vector<std::string>> groups = {
            {"about", "softwareupdate", "startupdisk"},
            {"datetime", "language"},
            {"defaultapps"},
        };
        for (const std::vector<std::string>& group : groups) {
            Card* card = content()->addChild<Card>(Card::Style::List);
            for (const std::string& page : group) {
                const PageInfo* info = findPage(page);
                NavigationItem* item = card->addChild<NavigationItem>(tr(info->title.c_str()));
                item->setName("general:" + page);
                item->setLeading<RowIcon>(info->icon, info->iconColor);
                item->onClicked = [&window, page] { window.pushPage(page); };
                m_items.emplace_back(page, item);
            }
        }

        m_subscription = window.subPageAvailabilityChanged.connect([this] { update(); });
        update();
    }

private:
    void update()
    {
        for (const auto& [page, item] : m_items)
            item->setVisible(settingsWindow().isSubPageAvailable(page));
    }

    std::vector<std::pair<std::string, NavigationItem*>> m_items;
    tilanux::base::Subscription m_subscription;
};

} // namespace

static const PageRegistration registration("general", [](SettingsWindow& window) -> std::unique_ptr<Page> {
    return std::make_unique<GeneralPage>(window);
});

} // namespace settings::general
