// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The mountinfo reader and the layout classification, on mountinfo texts of
// the layouts the installer creates and of the ones it must refuse.
#include "SystemLayout.h"

#include <gtest/gtest.h>

#include <string>

using namespace tilanux::recovery;

namespace {

// The installer's layout: @ at /, @home at /home, the ESP at /boot/efi.
constexpr char kInstalledLayout[] =
    "22 1 0:21 /@ / rw,relatime shared:1 - btrfs /dev/vda2 rw,space_cache=v2,subvolid=256,subvol=/@\n"
    "23 22 0:5 / /proc rw,nosuid,nodev,noexec,relatime shared:4 - proc proc rw\n"
    "24 22 0:21 /@home /home rw,relatime shared:2 - btrfs /dev/vda2 rw,space_cache=v2,subvolid=257,subvol=/@home\n"
    "25 22 254:1 / /boot/efi rw,relatime shared:3 - vfat /dev/vda1 rw,fmask=0077,dmask=0077\n";

LayoutAssessment assess(const std::string& text)
{
    const auto mounts = parseMountInfo(text);
    EXPECT_TRUE(mounts.ok()) << mounts.error();
    return mounts.ok() ? assessLayout(mounts.value()) : LayoutAssessment{};
}

} // namespace

TEST(SystemLayout, ParsesFieldsAndEscapes)
{
    const auto mounts = parseMountInfo(
        "36 35 98:0 /mnt\\040one /media/my\\134disk rw,noatime master:1 shared:7 - ext3 /dev/root rw,errors=continue\n");
    ASSERT_TRUE(mounts.ok()) << mounts.error();
    ASSERT_EQ(mounts.value().size(), 1u);
    const MountEntry& mount = mounts.value().front();
    EXPECT_EQ(mount.root, "/mnt one");
    EXPECT_EQ(mount.mountPoint, "/media/my\\disk");
    EXPECT_EQ(mount.fileSystemType, "ext3");
    EXPECT_EQ(mount.source, "/dev/root");
}

TEST(SystemLayout, RejectsMalformedMountInfo)
{
    for (const char* text : {
             "22 1 0:21 /@ / rw shared:1 btrfs /dev/vda2 rw\n",          // no separator
             "22 1 0:21 /@ / rw - btrfs\n",                              // too few fields
             "x 1 0:21 /@ / rw shared:1 - btrfs /dev/vda2 rw\n",         // not a mount id
             "22 1 021 /@ / rw shared:1 - btrfs /dev/vda2 rw\n",         // not a device number
             "22 1 0:21 /@\\09 / rw shared:1 - btrfs /dev/vda2 rw\n",    // a broken escape
         })
        EXPECT_FALSE(parseMountInfo(text).ok()) << text;
}

TEST(SystemLayout, TheInstalledLayoutIsSupported)
{
    const LayoutAssessment assessment = assess(kInstalledLayout);
    EXPECT_EQ(assessment.support, LayoutSupport::Supported) << assessment.reason;
}

TEST(SystemLayout, TheTopmostRootMountDecides)
{
    // An ext4 root mounted over by the Btrfs @ is a Btrfs @ root.
    const std::string text = "20 1 8:1 / / rw - ext4 /dev/sda1 rw\n" + std::string(kInstalledLayout);
    EXPECT_EQ(assess(text).support, LayoutSupport::Supported);
}

TEST(SystemLayout, UnsupportedLayoutsAreRefusedWithAReason)
{
    const std::string home =
        "24 22 0:21 /@home /home rw,relatime shared:2 - btrfs /dev/vda2 rw,subvolid=257,subvol=/@home\n";
    struct Case
    {
        std::string text;
        std::string reasonPart;
    };
    const Case cases[] = {
        {"22 1 8:2 / / rw,relatime shared:1 - ext4 /dev/vda2 rw\n", "ext4, not Btrfs"},
        {"22 1 0:21 / / rw shared:1 - btrfs /dev/vda2 rw,subvolid=5,subvol=/\n" + home, "top level"},
        {"22 1 0:21 /rootfs / rw shared:1 - btrfs /dev/vda2 rw,subvol=/rootfs\n" + home, "subvolume rootfs, not @"},
        {"22 1 0:21 /timeshift-btrfs/snapshots/2026-12-26_12-00-00/@ / rw shared:1 - btrfs /dev/vda2 rw\n" + home,
         "running from a Timeshift snapshot"},
        {std::string(kInstalledLayout) + "26 22 8:3 / /boot rw shared:5 - ext4 /dev/vda3 rw\n",
         "/boot is a separate mount"},
        {std::string(kInstalledLayout) + "26 22 0:21 /@var /var rw shared:5 - btrfs /dev/vda2 rw,subvol=/@var\n",
         "/var is a separate mount"},
        {"22 1 0:21 /@ / rw shared:1 - btrfs /dev/vda2 rw,subvol=/@\n", "/home is part of @"},
        {"22 1 0:21 /@ / rw shared:1 - btrfs /dev/vda2 rw,subvol=/@\n"
         "24 22 0:21 /@/srv/home /home rw shared:2 - btrfs /dev/vda2 rw,subvol=/@\n",
         "/home is part of @"},
    };
    for (const Case& c : cases) {
        const LayoutAssessment assessment = assess(c.text);
        EXPECT_EQ(assessment.support, LayoutSupport::Unsupported) << c.text;
        EXPECT_NE(assessment.reason.find(c.reasonPart), std::string::npos) << assessment.reason;
    }
}

TEST(SystemLayout, HomeOnAnotherFileSystemIsOutsideTheSnapshot)
{
    const std::string text = "22 1 0:21 /@ / rw shared:1 - btrfs /dev/vda2 rw,subvol=/@\n"
                             "24 22 8:17 / /home rw shared:2 - ext4 /dev/vdb1 rw\n";
    EXPECT_EQ(assess(text).support, LayoutSupport::Supported);
}

TEST(SystemLayout, NoVisibleRootIsUnsupported)
{
    EXPECT_EQ(assessLayout({}).support, LayoutSupport::Unsupported);
    EXPECT_EQ(assessLayout({}).root, RunningRoot::Other);
}

TEST(SystemLayout, NamesWhatTheRunningRootIs)
{
    const std::string home =
        "24 22 0:21 /@home /home rw,relatime shared:2 - btrfs /dev/vda2 rw,subvolid=257,subvol=/@home\n";
    struct Case
    {
        std::string text;
        RunningRoot root;
    };
    const Case cases[] = {
        {kInstalledLayout, RunningRoot::AtSubvolume},
        // Booted from the snapshot menu: grub-btrfs mounts the snapshot's @.
        {"22 1 0:21 /timeshift-btrfs/snapshots/2026-12-26_12-00-00/@ / rw shared:1 - btrfs /dev/vda2 rw\n" + home,
         RunningRoot::TimeshiftSnapshot},
        {"22 1 0:21 /rootfs / rw shared:1 - btrfs /dev/vda2 rw,subvol=/rootfs\n" + home, RunningRoot::Other},
        {"22 1 0:21 / / rw shared:1 - btrfs /dev/vda2 rw,subvolid=5,subvol=/\n" + home, RunningRoot::Other},
        {"22 1 8:2 / / rw,relatime shared:1 - ext4 /dev/vda2 rw\n", RunningRoot::Other},
        // @ itself, in a layout whose snapshot would not be the whole system.
        {std::string(kInstalledLayout) + "26 22 8:3 / /boot rw shared:5 - ext4 /dev/vda3 rw\n",
         RunningRoot::AtSubvolume},
        {"22 1 0:21 /@ / rw shared:1 - btrfs /dev/vda2 rw,subvol=/@\n", RunningRoot::AtSubvolume},
    };
    for (const Case& c : cases)
        EXPECT_EQ(assess(c.text).root, c.root) << c.text;
}

TEST(SystemLayout, ABootedSnapshotIsNamed)
{
    const std::string home = "24 22 0:21 /@home /home rw shared:2 - btrfs /dev/vda2 rw,subvol=/@home\n";
    EXPECT_EQ(assess("22 1 0:21 /timeshift-btrfs/snapshots/2026-12-26_12-00-00/@ / rw shared:1 - btrfs /dev/vda2 rw\n"
                     + home)
                  .bootedSnapshot,
              "2026-12-26_12-00-00");
    // Below Timeshift's directory, but not a snapshot's @ by Timeshift's name.
    for (const char* root : {"/timeshift-btrfs/snapshots/latest/@", "/timeshift-btrfs/snapshots/2026-12-26_12-00-00/@/srv",
                             "/timeshift-btrfs/snapshots/2026-12-26_12-00-00/@home"}) {
        const LayoutAssessment assessment =
            assess("22 1 0:21 " + std::string(root) + " / rw shared:1 - btrfs /dev/vda2 rw\n" + home);
        EXPECT_EQ(assessment.root, RunningRoot::TimeshiftSnapshot) << root;
        EXPECT_TRUE(assessment.bootedSnapshot.empty()) << root;
    }
    EXPECT_TRUE(assess(kInstalledLayout).bootedSnapshot.empty());
}

TEST(SystemLayout, RestorationRunsOnTheInstalledSystemAndOnABootedSnapshot)
{
    const auto assessRestoration = [](const std::string& text) {
        const auto mounts = parseMountInfo(text);
        EXPECT_TRUE(mounts.ok()) << mounts.error();
        return mounts.ok() ? assessRestorationLayout(mounts.value()) : LayoutAssessment{};
    };

    const LayoutAssessment installed = assessRestoration(kInstalledLayout);
    EXPECT_EQ(installed.support, LayoutSupport::Supported) << installed.reason;
    EXPECT_EQ(installed.root, RunningRoot::AtSubvolume);

    // Booted from the snapshot menu: restoring is how the snapshot becomes
    // the installed system, so the layout check that refuses APT accepts it.
    const std::string snapshotRoot =
        "22 1 0:21 /timeshift-btrfs/snapshots/2026-12-26_12-00-00/@ / rw shared:1 - btrfs /dev/vda2 rw\n";
    const std::string home = "24 22 0:21 /@home /home rw shared:2 - btrfs /dev/vda2 rw,subvol=/@home\n";
    const LayoutAssessment booted = assessRestoration(snapshotRoot + home);
    EXPECT_EQ(booted.support, LayoutSupport::Supported) << booted.reason;
    EXPECT_EQ(booted.root, RunningRoot::TimeshiftSnapshot);
    EXPECT_EQ(booted.bootedSnapshot, "2026-12-26_12-00-00");
    EXPECT_NE(booted.reason.find("2026-12-26_12-00-00"), std::string::npos) << booted.reason;

    struct Case
    {
        std::string text;
        std::string reasonPart;
    };
    const Case refused[] = {
        {"22 1 0:21 /timeshift-btrfs/snapshots/latest/@ / rw shared:1 - btrfs /dev/vda2 rw\n" + home,
         "not the @ of a snapshot Timeshift names"},
        {snapshotRoot + home + "26 22 8:3 / /boot rw shared:5 - ext4 /dev/vda3 rw\n", "/boot is a separate mount"},
        // /home inside the @ a restoration replaces.
        {snapshotRoot + "24 22 0:21 /@/home /home rw shared:2 - btrfs /dev/vda2 rw,subvol=/@\n", "/home is part of @"},
        {snapshotRoot, "/home is part of @"},
        {"22 1 0:21 /rootfs / rw shared:1 - btrfs /dev/vda2 rw,subvol=/rootfs\n" + home, "subvolume rootfs, not @"},
        {"22 1 8:2 / / rw,relatime shared:1 - ext4 /dev/vda2 rw\n", "ext4, not Btrfs"},
    };
    for (const Case& c : refused) {
        const LayoutAssessment assessment = assessRestoration(c.text);
        EXPECT_EQ(assessment.support, LayoutSupport::Unsupported) << c.text;
        EXPECT_NE(assessment.reason.find(c.reasonPart), std::string::npos) << assessment.reason;
    }
}

TEST(SystemLayout, TheTransactionHookStillRefusesABootedSnapshot)
{
    const LayoutAssessment assessment =
        assess("22 1 0:21 /timeshift-btrfs/snapshots/2026-12-26_12-00-00/@ / rw shared:1 - btrfs /dev/vda2 rw\n"
               "24 22 0:21 /@home /home rw shared:2 - btrfs /dev/vda2 rw,subvol=/@home\n");
    EXPECT_EQ(assessment.support, LayoutSupport::Unsupported);
    EXPECT_EQ(assessment.root, RunningRoot::TimeshiftSnapshot);
}
