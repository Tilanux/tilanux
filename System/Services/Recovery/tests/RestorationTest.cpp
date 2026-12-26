// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// What a restoration concludes about @ from subvolume identities after
// Timeshift ran, whatever Timeshift's exit status said, and whether it
// accepts the GRUB menu the restored system's update-grub wrote, over a
// directory tree standing in for the Btrfs top level.
#include "Restoration.h"

#include "GrubFixtures.h"
#include "TemporaryTree.h"

#include <gtest/gtest.h>

#include <optional>
#include <string>

using namespace tilanux::recovery;
using namespace tilanux::recovery::testing;

namespace {

BtrfsUuid uuid(unsigned char seed)
{
    BtrfsUuid value{};
    value.fill(seed);
    return value;
}

SubvolumeIdentity subvolume(std::uint64_t id, unsigned char seed, std::optional<unsigned char> parent = std::nullopt)
{
    SubvolumeIdentity identity;
    identity.id = id;
    identity.uuid = uuid(seed);
    if (parent)
        identity.parentUuid = uuid(*parent);
    return identity;
}

// @ created by the installer (256), the snapshot's @ taken from it (300).
RestorationIdentities identities()
{
    RestorationIdentities before;
    before.formerSystem = subvolume(256, 1);
    before.snapshot = subvolume(300, 2, 1);
    before.home = subvolume(257, 3);
    return before;
}

// The restored @ with its kernel and initramfs and the grub.cfg `menu`.
void addRestoredSystem(TemporaryTree& tree, const std::string& menu)
{
    tree.addFile(kernelPath("@"), "kernel");
    tree.addFile(initramfsPath("@"), "initramfs");
    tree.addFile("/@/boot/grub/grub.cfg", menu);
}

} // namespace

TEST(Restoration, ANewSnapshotOfTheChosenSnapshotIsRestored)
{
    EXPECT_EQ(classifySystemSubvolume(identities(), subvolume(310, 4, 2)), SystemSubvolumeState::Restored);
}

TEST(Restoration, AnUnchangedSystemIsNotRestored)
{
    // Timeshift exited 0 although its btrfs subvolume snapshot failed.
    EXPECT_EQ(classifySystemSubvolume(identities(), subvolume(256, 1)), SystemSubvolumeState::Unchanged);
}

TEST(Restoration, AMissingSystemIsReported)
{
    // Timeshift moved @ away and did not put the snapshot in its place.
    EXPECT_EQ(classifySystemSubvolume(identities(), std::nullopt), SystemSubvolumeState::Missing);
}

TEST(Restoration, AnyOtherSubvolumeIsNotARestoration)
{
    const RestorationIdentities before = identities();
    // A snapshot of something else.
    EXPECT_EQ(classifySystemSubvolume(before, subvolume(311, 5, 9)), SystemSubvolumeState::Other);
    // A new subvolume, not a snapshot.
    EXPECT_EQ(classifySystemSubvolume(before, subvolume(312, 6)), SystemSubvolumeState::Other);
    // The snapshot itself moved to @ rather than snapshotted.
    EXPECT_EQ(classifySystemSubvolume(before, before.snapshot), SystemSubvolumeState::Other);
}

TEST(RestoredBootMenu, AConsistentMenuCompletesTheRestoration)
{
    TemporaryTree tree;
    addRestoredSystem(tree, mainMenu());
    const Status checked = checkRestoredBootMenu(tree.path(), kUuid);
    EXPECT_TRUE(checked.ok()) << checked.error();
}

TEST(RestoredBootMenu, AMenuThatReferencesAMissingKernelFailsTheRestoration)
{
    // update-grub ran from the restored @, but the menu names a kernel that
    // is not in it: the snapshot's kernel was removed after the menu was
    // written.
    TemporaryTree tree;
    addRestoredSystem(tree, replaced(mainMenu(), kKernelVersion, "6.12.99+deb13-amd64"));
    const Status checked = checkRestoredBootMenu(tree.path(), kUuid);
    ASSERT_FALSE(checked.ok());
    EXPECT_NE(checked.error().find("the restored GRUB menu does not start it"), std::string::npos) << checked.error();
    EXPECT_NE(checked.error().find("does not exist"), std::string::npos) << checked.error();
}

TEST(RestoredBootMenu, AMenuThatReferencesAMissingInitramfsFailsTheRestoration)
{
    TemporaryTree tree;
    tree.addFile(kernelPath("@"), "kernel");
    tree.addFile("/@/boot/grub/grub.cfg", mainMenu());
    const Status checked = checkRestoredBootMenu(tree.path(), kUuid);
    ASSERT_FALSE(checked.ok());
    EXPECT_NE(checked.error().find("the initramfs " + initramfsPath("@") + " does not exist"), std::string::npos)
        << checked.error();
}

TEST(RestoredBootMenu, AMenuOfAnotherSubvolumeOrFileSystemFailsTheRestoration)
{
    {
        // The menu still starts the replaced system's subvolume.
        TemporaryTree tree;
        addRestoredSystem(tree, mainMenu(snapshotSubvolume("2026-12-26_12-00-00")));
        tree.addFile(kernelPath(snapshotSubvolume("2026-12-26_12-00-00")), "kernel");
        tree.addFile(initramfsPath(snapshotSubvolume("2026-12-26_12-00-00")), "initramfs");
        EXPECT_FALSE(checkRestoredBootMenu(tree.path(), kUuid).ok());
    }
    {
        TemporaryTree tree;
        addRestoredSystem(tree, mainMenu());
        EXPECT_FALSE(checkRestoredBootMenu(tree.path(), "7c1d2e3f-4a5b-4c6d-8e7f-9a0b1c2d3e4f").ok());
    }
}

TEST(RestoredBootMenu, NoMenuOrAnUnreadableOneFailsTheRestoration)
{
    {
        TemporaryTree tree;
        tree.addFile(kernelPath("@"), "kernel");
        tree.addFile(initramfsPath("@"), "initramfs");
        const Status checked = checkRestoredBootMenu(tree.path(), kUuid);
        ASSERT_FALSE(checked.ok());
        EXPECT_NE(checked.error().find("has no /boot/grub/grub.cfg"), std::string::npos) << checked.error();
    }
    {
        // A directory where grub.cfg belongs.
        TemporaryTree tree;
        tree.addFile(kernelPath("@"), "kernel");
        tree.addFile(initramfsPath("@"), "initramfs");
        tree.addDirectory("/@/boot/grub/grub.cfg");
        EXPECT_FALSE(checkRestoredBootMenu(tree.path(), kUuid).ok());
    }
}
