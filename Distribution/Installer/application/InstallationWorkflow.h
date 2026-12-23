// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "DestinationDiscovery.h"
#include "RegionalConfiguration.h"

#include "contracts/InstallationRequest.h"
#include "contracts/PartitionPlan.h"

#include <string>

// The installation's steps and what was configured on them: the step shown,
// where Continue and Back lead from it, the options the summary reviewed and
// how the installation ended. The pages hold the choices themselves; the
// window shows the steps.
class InstallationWorkflow
{
public:
    enum class Step {
        Language,
        Utilities,
        Disk,
        Partition,
        Account,
        TimeZone,
        Summary,
        Progress,
        Result,
    };

    // What the pages hold now.
    struct Choices
    {
        const DiskInfo* disk = nullptr;
        const TimeZone* zone = nullptr;
        bool accountComplete = false;
        // The partitions chosen by hand, used in manual mode.
        const installer::PartitionPlan* partitions = nullptr;
        bool partitionsComplete = false;
    };

    // The steps from choosing the destination up to installing.
    static bool configures(Step step) { return step >= Step::Disk && step < Step::Progress; }

    Step step() const { return m_step; }
    void setStep(Step step) { m_step = step; }

    // The partitions are chosen by hand instead of erasing the disk.
    bool manual() const { return m_manual; }
    void setManual(bool manual) { m_manual = manual; }

    // Where Continue leads from a step that only moves on; the step itself
    // from the others.
    Step next() const;
    // Where Back leads; the step itself where Back does nothing.
    Step previous() const;
    // The first step whose choice a new attempt still needs; the summary when
    // none does.
    Step firstIncomplete(const Choices& choices) const;

    // Every choice is made, and partitions chosen by hand were drafted on the
    // chosen disk as it is now.
    bool readyForReview(const Choices& choices) const;
    // Keeps what the summary shows: the account profile, without the
    // password, with the destination, mode, zone and language chosen. Only
    // once readyForReview().
    void review(installer::Options profile, const Choices& choices, std::string language);
    const installer::Options& reviewed() const { return m_review; }
    // The summary showed the disk as it is now.
    bool reviewedDestination(const DiskInfo& disk) const;
    // The summary showed the disk as it is now, in the mode chosen, with the
    // partition plan that mode needs.
    bool reviewInstallable(const DiskInfo& disk) const;

    // For the installation presentation shown again: drops the reviewed
    // destination, mode and plan, and returns the step to show, the chooser
    // or, when the installation service reported this session's installation
    // succeeded, the result; never a destination or later step. The pages
    // keep the language and time zone.
    Step restore();

    void finish(bool success, std::string error);
    bool succeeded() const { return m_succeeded; }
    // Why the installation failed.
    const std::string& error() const { return m_error; }

private:
    Step m_step = Step::Language;
    bool m_manual = false;
    installer::Options m_review;
    bool m_succeeded = false;
    std::string m_error;
};
