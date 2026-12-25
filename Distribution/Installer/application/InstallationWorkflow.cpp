// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationWorkflow.h"

#include <utility>

using Step = InstallationWorkflow::Step;

Step InstallationWorkflow::next() const
{
    switch (m_step) {
    case Step::Language:
        return Step::Utilities;
    case Step::Disk:
    case Step::Partition:
        return Step::Summary;
    case Step::Utilities:
    case Step::Summary:
    case Step::Progress:
    case Step::Result:
        break;
    }
    return m_step;
}

Step InstallationWorkflow::previous() const
{
    switch (m_step) {
    case Step::Utilities:
        return Step::Language;
    case Step::Disk:
        return Step::Utilities;
    case Step::Partition:
        return Step::Disk;
    case Step::Summary:
        return m_manual ? Step::Partition : Step::Disk;
    case Step::Language:
    case Step::Progress:
    case Step::Result:
        break;
    }
    return m_step;
}

Step InstallationWorkflow::firstIncomplete(const Choices& choices) const
{
    if (m_manual && !choices.partitionsComplete)
        return Step::Partition;
    return Step::Summary;
}

bool InstallationWorkflow::readyForReview(const Choices& choices) const
{
    const DiskInfo* disk = choices.disk;
    if (!disk || disk->path.empty())
        return false;
    if (!m_manual)
        return disk->automatic();
    return choices.partitionsComplete && choices.partitions && choices.partitions->layout().disk == disk->path
            && choices.partitions->layout().snapshot == disk->snapshot;
}

void InstallationWorkflow::review(const Choices& choices, std::string languageHint, std::string keyboardHint)
{
    m_review = {};
    m_review.disk = choices.disk->path;
    m_review.snapshot = choices.disk->snapshot;
    m_review.manual = m_manual;
    if (m_manual)
        m_review.partitioning = choices.partitions->toMap();
    m_review.languageHint = std::move(languageHint);
    m_review.keyboardHint = std::move(keyboardHint);
}

bool InstallationWorkflow::reviewedDestination(const DiskInfo& disk) const
{
    return m_review.disk == disk.path && m_review.snapshot == disk.snapshot;
}

bool InstallationWorkflow::reviewInstallable(const DiskInfo& disk) const
{
    return reviewedDestination(disk) && m_review.manual == m_manual
            && m_review.manual != m_review.partitioning.empty();
}

Step InstallationWorkflow::restore()
{
    m_manual = false;
    m_review = {};
    if (!m_succeeded)
        m_error.clear();
    return m_succeeded ? Step::Result : Step::Utilities;
}

void InstallationWorkflow::finish(bool success, std::string error)
{
    m_succeeded = success;
    m_error = std::move(error);
}
