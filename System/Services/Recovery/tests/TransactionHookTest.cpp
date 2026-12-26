// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// How the transaction hook reads the setup state: present is pending,
// absent is not, and a state that cannot be checked is neither. Which
// refusals the per-invocation override can lift, and what a refusal on a
// layout that cannot be protected, a booted snapshot among them, says.
#include "TransactionHook.h"

#include <gtest/gtest.h>

#include <cerrno>
#include <string>
#include <system_error>

using namespace tilanux::recovery;

TEST(TransactionHookSetupState, PresentIsPendingAndAbsentIsNot)
{
    const auto present = setupPending("/proc/self/status");
    ASSERT_TRUE(present.ok()) << present.error();
    EXPECT_TRUE(present.value());

    const auto absent = setupPending("/nonexistent-tilanux-test/setup-pending");
    ASSERT_TRUE(absent.ok()) << absent.error();
    EXPECT_FALSE(absent.value());
}

TEST(TransactionHookRefusal, OnlyASnapshotThatCannotBeTakenIsOverridable)
{
    EXPECT_TRUE(overridable(RefusalKind::SnapshotUnavailable));
    // Running from a snapshot, or from anything but @, is never lifted.
    EXPECT_FALSE(overridable(RefusalKind::UnprotectableLayout));
    EXPECT_FALSE(overridable(RefusalKind::Undetermined));
}

TEST(TransactionHookRefusal, RunningFromASnapshotIsRefusedAndSaysWhy)
{
    const auto mounts = parseMountInfo(
        "22 1 0:21 /timeshift-btrfs/snapshots/2026-12-26_12-00-00/@ / rw shared:1 - btrfs /dev/vda2 rw\n"
        "24 22 0:21 /@home /home rw shared:2 - btrfs /dev/vda2 rw,subvol=/@home\n");
    ASSERT_TRUE(mounts.ok()) << mounts.error();
    const LayoutAssessment assessment = assessLayout(mounts.value());
    ASSERT_EQ(assessment.support, LayoutSupport::Unsupported);
    ASSERT_EQ(assessment.root, RunningRoot::TimeshiftSnapshot);

    const std::string reason = unprotectableLayoutReason(assessment);
    for (const char* part : {"running from a Timeshift snapshot", "would change the snapshot, not the installed system",
                             "boot loader", "Restart into the installed system",
                             "Tilanux::Recovery::AllowUnprotected does not apply."})
        EXPECT_NE(reason.find(part), std::string::npos) << part << "\n" << reason;
    // It fits the status file's line (singleLine's 512 bytes) whole, after
    // the preamble every refusal record starts with.
    const std::string preamble = "Recovery protection stopped this package change before any package changed. ";
    EXPECT_LE(preamble.size() + reason.size(), 512u) << reason;
}

TEST(TransactionHookRefusal, EveryUnprotectableLayoutSaysTheOverrideDoesNotApply)
{
    for (const char* text : {
             "22 1 0:21 /rootfs / rw shared:1 - btrfs /dev/vda2 rw,subvol=/rootfs\n"
             "24 22 0:21 /@home /home rw shared:2 - btrfs /dev/vda2 rw,subvol=/@home\n",
             "22 1 0:21 /@ / rw shared:1 - btrfs /dev/vda2 rw,subvol=/@\n",
         }) {
        const auto mounts = parseMountInfo(text);
        ASSERT_TRUE(mounts.ok()) << mounts.error();
        const LayoutAssessment assessment = assessLayout(mounts.value());
        ASSERT_EQ(assessment.support, LayoutSupport::Unsupported) << text;
        const std::string reason = unprotectableLayoutReason(assessment);
        EXPECT_EQ(reason.rfind(assessment.reason, 0), 0u) << reason;
        EXPECT_NE(reason.find("Tilanux::Recovery::AllowUnprotected does not apply."), std::string::npos) << reason;
        EXPECT_EQ(reason.find("snapshot, not the installed system"), std::string::npos) << reason;
    }
}

TEST(TransactionHookSetupState, AnUncheckableStateIsAFailure)
{
    // ENOTDIR: a path component is a file. SetupState reports that as an
    // Unknown presence; the hook must not read it as "setup is complete",
    // and its refusal names the path and the reason.
    const auto uncheckable = setupPending("/proc/self/status/setup-pending");
    ASSERT_FALSE(uncheckable.ok());
    EXPECT_NE(uncheckable.error().find("/proc/self/status/setup-pending"), std::string::npos) << uncheckable.error();
    EXPECT_NE(uncheckable.error().find(std::generic_category().message(ENOTDIR)), std::string::npos)
            << uncheckable.error();
}
