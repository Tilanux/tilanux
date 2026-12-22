// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "base/Strings.h"
#include "ui/Icon.h"

#include <algorithm>
#include <cmath>

using namespace tilanux::ui;
using tilanux::i18n::format;
using tilanux::i18n::tr;
namespace strings = tilanux::base::strings;

static constexpr double kSummaryGap = 12;
SummaryPage::SummaryPage()
{
    setTitle(tr("Ready to Install"));
    setSubtitle(tr("Check your choices. Go back to change any of them."));
    m_card = content()->addChild<Card>();
    m_disk = m_card->addChild<SummaryItem>();
    m_account = m_card->addChild<SummaryItem>();
    m_zone = m_card->addChild<SummaryItem>();
    m_zone->setPicture(std::make_unique<ThemeIcon>("preferences-system-time", SummaryItem::kPictureSize));
    m_zone->setSeparatorVisible(false);
    m_warning = content()->addChild<Callout>();
}

void SummaryPage::setSummary(const installer::Options& options, const DiskInfo& disk, const TimeZone& zone,
                             const installer::PartitionPlan* plan)
{
    const std::string name = diskName(disk);
    m_disk->setPicture(std::make_unique<ThemeIcon>(diskIcon(disk), SummaryItem::kPictureSize));
    const auto capacity = formatSize(disk.size);
    const auto mode = plan ? format(tr("Partitioned manually, {disk}"), {{"disk", capacity}})
                           : std::string(tr("Automatic")) + " · " + capacity;
    m_disk->setText(name, disk.path + " · " + mode);
    if (options.picture.empty())
        m_account->setPicture(std::make_unique<ThemeIcon>("preferences-desktop-user", SummaryItem::kPictureSize));
    else
        m_account->setPicture(std::make_unique<AccountPicture>(accountPicturePath(options.picture)));
    m_account->setText(options.fullName, options.userName + " · " + options.hostName);
    const auto& languages = installerLanguages();
    const auto language = std::find_if(languages.begin(), languages.end(), [&](const InstallerLanguage& item) {
        return item.locale == options.language;
    });
    const auto& nameOfLanguage = language == languages.end() ? options.language : language->name;
    m_zone->setText(zone.country.empty() || zone.country == zone.city ? zone.city : zone.city + ", " + zone.country,
                    zone.id + " · " + zone.offset + " · " + nameOfLanguage);

    m_erases = !plan || plan->hasNewTable() || !plan->erasedPartitions().empty();
    std::vector<std::string> changes;
    if (!plan) {
        changes.push_back(format(tr("Everything on {disk} will be erased. This cannot be undone."), {{"disk", name}}));
    } else {
        if (plan->hasNewTable())
            changes.push_back(tr("Installing will replace the partition table and erase all partitions."));
        else if (!m_erases)
            changes.push_back(tr("No existing partition is erased."));
        else
            changes.push_back(format(tr("Installing will delete or format {partitions}."),
                                     {{"partitions", strings::join(plan->erasedPartitions(), ", ")}}));
        for (const auto& existing : plan->layout().partitions) {
            if (!plan->hasNewTable() && std::find(plan->deleted().begin(), plan->deleted().end(), existing.number)
                                              != plan->deleted().end())
                changes.push_back(std::string(tr("Delete")) + " " + existing.path);
        }
        for (const auto& part : plan->partitions()) {
            if (!part.isNew() && !part.format && part.mountPoint.empty())
                continue;
            std::string row = part.isNew() ? std::string(tr("New partition")) + " · " + formatSize(part.size)
                                          : part.path;
            if (part.format)
                row += " · " + std::string(tr("Format")) + " " + part.fsType;
            if (!part.mountPoint.empty() && part.mountPoint != part.fsType)
                row += " → " + part.mountPoint;
            changes.push_back(std::move(row));
        }
    }
    m_warning->setText(strings::join(changes, "\n"), m_erases);
    requestLayout();
}

double SummaryPage::contentHeight(double width) const
{
    double height = kSummaryGap + m_warning->heightForWidth(width);
    for (const SummaryItem* item : {m_disk, m_account, m_zone})
        height += item->heightForWidth(width);
    return height;
}

void SummaryPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    double cardHeight = 0;
    for (SummaryItem* item : {m_disk, m_account, m_zone}) {
        const double itemHeight = item->heightForWidth(bounds.width);
        item->setGeometry({0, cardHeight, bounds.width, itemHeight});
        cardHeight += itemHeight;
    }
    m_card->setGeometry({0, 0, bounds.width, cardHeight});
    m_warning->setGeometry({0, cardHeight + kSummaryGap, bounds.width, m_warning->heightForWidth(bounds.width)});
}
