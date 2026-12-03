// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "base/async_guard.h"
#include "base/signal.h"

#include "ui/label.h"
#include "ui/layout.h"
#include "ui/scroll_view.h"
#include "ui/view.h"
#include "tilanux/packagekit/operation.h"

namespace store {

namespace ui = tilanux::ui;

class StoreWindow;

// The page a package file opens: a .deb, a .flatpak bundle, a .flatpakref
// or a .flatpakrepo, inspected where inspection is possible, warned about
// where the file is not what a repository signed, and installed only after
// an explicit confirmation. The kind is read from the file's own content,
// never from its name alone, and one file's answers never write into the
// next file's page.
class SideloadPage : public ui::View
{
public:
    explicit SideloadPage(StoreWindow& store);

    // A file the desktop handed over; empty clears the page.
    void setPath(const std::string& path);

protected:
    void layout() override;
    void paint(ui::Painter& painter) override;

private:
    void clear();
    void refresh();
    void inspectDeb(const std::string& path);
    void inspectFlatpakFile(const std::string& path);
    void install();

    // The kind a path's content says it is, with the name as a hint only.
    static int detectKind(const std::string& path);

    StoreWindow& m_store;
    ui::ScrollView* m_scroll = nullptr;
    ui::Column* m_content = nullptr;
    std::vector<ui::View*> m_dynamic;
    std::vector<tilanux::base::Subscription> m_subscriptions;

    // What the page is looking at.
    std::string m_path;
    enum class Kind {
        None,
        Deb,
        FlatpakBundle,
        FlatpakRef,
        FlatpakRepo,
        Unknown,
    };
    Kind m_kind = Kind::None;
    // The inspection of one file at a time: every answer carries the
    // generation of the file it was asked about, and an answer that
    // belongs to an earlier file writes nothing.
    uint64_t m_generation = 0;
    // Expires when the page goes; the answers check it.
    AsyncGuard m_guard;
    // What the inspection answered.
    std::string m_name;
    std::string m_version;
    std::string m_summary;
    std::string m_detail;
    // The Flatpak the file names or holds, where it said so.
    std::string m_ref;
    std::string m_url;
    bool m_runtime = false;
    // The .deb simulation: what installing would add, change and remove.
    std::shared_ptr<std::vector<std::string>> m_wouldInstall;
    std::shared_ptr<std::vector<std::string>> m_wouldRemove;
    bool m_inspected = false;
    bool m_blocked = false;
    std::string m_error;
    std::string m_warning;
    // The operations' answers re-build the page, in the next layout pass.
    bool m_dirtyLayout = false;
};

} // namespace store
