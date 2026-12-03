// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <map>
#include <string>
#include <vector>

#include "base/async_guard.h"
#include "base/signal.h"

#include "ui/image_view.h"
#include "ui/layout.h"
#include "ui/label.h"
#include "ui/scroll_view.h"
#include "ui/view.h"
#include "widgets/appwidgets.h"
#include "window/storewindow.h"

namespace store {

namespace ui = tilanux::ui;

class StoreWindow;

// One application's own page: its identity and its action, what the
// sources say about it, and what is installed. Where more than one source
// can install the same application, the page says so and the user picks:
// the choice governs the install and, when both variants are installed,
// the removal; a task that has already begun keeps the ids it was queued
// with, whatever the choice changes to.
class AppDetailsPage : public ui::View
{
public:
    explicit AppDetailsPage(StoreWindow& store);

    // Shows a record; empty clears the page.
    void setRecord(const std::string& recordId);

protected:
    void layout() override;
    void paint(ui::Painter& painter) override;

private:
    void refresh();
    static std::string bytes(uint64_t value);

    StoreWindow& m_store;
    std::string m_recordId;
    ui::ScrollView* m_scroll = nullptr;
    ui::Column* m_content = nullptr;
    std::vector<ui::View*> m_dynamic;
    std::vector<tilanux::base::Subscription> m_subscriptions;
    // The source each record's page last showed, by record id.
    std::map<std::string, SourceChoice> m_choices;
    // The installed Flatpak's permissions, once its metadata answered.
    std::vector<std::string> m_permissions;
    bool m_permissionsAsked = false;
    // Expires when the page goes; the metadata answer checks it.
    AsyncGuard m_guard;
    bool m_dirty = false;
};

} // namespace store
