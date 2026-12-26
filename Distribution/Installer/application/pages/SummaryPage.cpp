// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "DiskPresentation.h"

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

// Why the plan's system cannot have recovery protection, in one sentence.
static std::string recoveryObstacleText(const installer::PartitionPlan& plan)
{
    using installer::RecoveryObstacle;
    const auto separate = [](const char* mountPoint) {
        return format(tr("“{mount}” is on a partition of its own, which a snapshot of the system would not include."),
                      {{"mount", mountPoint}});
    };
    switch (plan.recoveryObstacle()) {
    case RecoveryObstacle::None:
        return {};
    case RecoveryObstacle::NoSystemPartition:
        return format(tr("No partition is given “{mount}”."), {{"mount", "/"}});
    case RecoveryObstacle::SystemNotBtrfs:
        return format(tr("Snapshots need the partition for “{mount}” to be formatted with Btrfs."), {{"mount", "/"}});
    case RecoveryObstacle::SystemNotFormatted:
        return format(tr("Snapshots need the partition for “{mount}” to be formatted by the installer."),
                      {{"mount", "/"}});
    case RecoveryObstacle::SystemNotInSubvolume:
        return format(tr("Snapshots need the system in the Btrfs subvolume “{subvolume}”."),
                      {{"subvolume", installer::kSystemSubvolume}});
    case RecoveryObstacle::SeparateBoot:
        return separate("/boot");
    case RecoveryObstacle::SeparateUsr:
        return separate("/usr");
    case RecoveryObstacle::SeparateVar:
        return separate("/var");
    case RecoveryObstacle::SeparateOpt:
        return separate("/opt");
    case RecoveryObstacle::HomeInsideSystem:
        return format(
                tr("“{mount}” would be part of the system, so restoring a snapshot would also roll back your files."),
                {{"mount", "/home"}});
    }
    return {};
}

SummaryPage::SummaryPage()
{
    setTitle(tr("Ready to Install"));
    setSubtitle(tr("Check your choices. Go back to change any of them."));
    m_card = content()->addChild<AssistantCard>();
    m_disk = m_card->addChild<SummaryItem>();
    m_disk->setSeparatorVisible(false);
    m_warning = content()->addChild<Callout>();
    m_recovery = content()->addChild<Callout>();
    m_recovery->setVisible(false);
}

void SummaryPage::setSummary(const DiskInfo& disk, const installer::PartitionPlan* plan)
{
    const std::string name = diskName(disk);
    m_disk->setPicture(std::make_unique<ThemeIcon>(diskIcon(disk), SummaryItem::kPictureSize));
    const auto capacity = formatSize(disk.size);
    const auto mode = plan ? format(tr("Partitioned manually, {disk}"), {{"disk", capacity}})
                           : std::string(tr("Automatic")) + " · " + capacity;
    m_disk->setText(name, disk.path + " · " + mode);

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

    // The automatic layout always has recovery protection; a plan made by
    // hand says when it does not, and why.
    const std::string obstacle = plan ? recoveryObstacleText(*plan) : std::string();
    m_recovery->setVisible(!obstacle.empty());
    if (!obstacle.empty()) {
        // TRANSLATORS: At the review of partitions chosen by hand; the reason follows as the next sentence.
        const std::string notice = tr("System snapshots will not be available to undo a failed update.");
        m_recovery->setText(notice + " " + obstacle, false);
    }
    requestLayout();
}

double SummaryPage::contentHeight(double width) const
{
    double height = m_disk->heightForWidth(width) + kSummaryGap + m_warning->heightForWidth(width);
    if (m_recovery->isVisible())
        height += kSummaryGap + m_recovery->heightForWidth(width);
    return height;
}

void SummaryPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    const double cardHeight = m_disk->heightForWidth(bounds.width);
    m_disk->setGeometry({0, 0, bounds.width, cardHeight});
    m_card->setGeometry({0, 0, bounds.width, cardHeight});
    const double warningTop = cardHeight + kSummaryGap;
    const double warningHeight = m_warning->heightForWidth(bounds.width);
    m_warning->setGeometry({0, warningTop, bounds.width, warningHeight});
    if (m_recovery->isVisible())
        m_recovery->setGeometry({0, warningTop + warningHeight + kSummaryGap, bounds.width,
                                 m_recovery->heightForWidth(bounds.width)});
}
