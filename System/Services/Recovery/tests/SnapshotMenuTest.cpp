// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The snapshot menu check on the grub.cfg and grub-btrfs.cfg update-grub
// and grub-btrfs 4.14 write, over a directory tree standing in for the
// Btrfs top level: a complete menu, a retained snapshot without an entry,
// and an entry whose kernel is not in its snapshot.
#include "GrubFixtures.h"
#include "SnapshotMenu.h"
#include "TemporaryTree.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <initializer_list>
#include <string>
#include <vector>

using namespace tilanux::recovery;
using namespace tilanux::recovery::testing;

namespace {

constexpr char kFirst[] = "2026-12-26_12-00-00";
constexpr char kSecond[] = "2026-12-27_08-30-00";
constexpr char kThird[] = "2026-12-28_19-45-10";

TimeshiftSnapshot snapshotNamed(const std::string& name)
{
    TimeshiftSnapshot snapshot;
    snapshot.name = name;
    return snapshot;
}

std::string joined(const std::vector<std::string>& problems)
{
    std::string text;
    for (const std::string& problem : problems)
        text += problem + "\n";
    return text;
}

// The system on @ with its menus, and the snapshots `names` with a kernel
// and an initramfs each.
void addSystem(TemporaryTree& tree, const std::string& grubMenu, const std::string& snapshotMenuText,
               std::initializer_list<const char*> names)
{
    tree.addFile(kernelPath("@"));
    tree.addFile(initramfsPath("@"));
    tree.addFile(std::string("/@") + kGrubMenuFile, grubMenu);
    tree.addFile(std::string("/@") + kSnapshotMenuFile, snapshotMenuText);
    for (const char* name : names) {
        tree.addFile(kernelPath(snapshotSubvolume(name)));
        tree.addFile(initramfsPath(snapshotSubvolume(name)));
    }
}

std::vector<std::string> check(const TemporaryTree& tree, std::initializer_list<const char*> retained)
{
    std::vector<TimeshiftSnapshot> snapshots;
    for (const char* name : retained)
        snapshots.push_back(snapshotNamed(name));
    return checkSnapshotMenu(tree.path(), "@", snapshots, kUuid);
}

} // namespace

TEST(SnapshotMenu, OffersEveryRetainedSnapshot)
{
    TemporaryTree tree;
    addSystem(tree, mainMenu(), snapshotMenu({kFirst, kSecond}), {kFirst, kSecond});
    const std::vector<std::string> problems = check(tree, {kFirst, kSecond});
    EXPECT_TRUE(problems.empty()) << joined(problems);
}

TEST(SnapshotMenu, AStaleEntryOfADeletedSnapshotDoesNotMatter)
{
    // grub-btrfs lists what is on disk; the check asks only for the retained.
    TemporaryTree tree;
    addSystem(tree, mainMenu(), snapshotMenu({kFirst, kSecond}), {kFirst, kSecond});
    const std::vector<std::string> problems = check(tree, {kSecond});
    EXPECT_TRUE(problems.empty()) << joined(problems);
}

TEST(SnapshotMenu, ARetainedSnapshotWithoutAnEntryIsReported)
{
    TemporaryTree tree;
    addSystem(tree, mainMenu(), snapshotMenu({kFirst, kSecond}), {kFirst, kSecond, kThird});
    const std::vector<std::string> problems = check(tree, {kFirst, kSecond, kThird});
    ASSERT_EQ(problems.size(), 1u) << joined(problems);
    EXPECT_NE(problems[0].find(std::string("has no entry for the snapshot ") + kThird), std::string::npos)
        << problems[0];
}

TEST(SnapshotMenu, AnEntryWhoseKernelIsNotInItsSnapshotIsReported)
{
    TemporaryTree tree;
    addSystem(tree, mainMenu(), snapshotMenu({kFirst, kSecond}), {kFirst});
    tree.addFile(initramfsPath(snapshotSubvolume(kSecond)));
    const std::vector<std::string> problems = check(tree, {kFirst, kSecond});
    ASSERT_EQ(problems.size(), 1u) << joined(problems);
    EXPECT_NE(problems[0].find(std::string("does not start the snapshot ") + kSecond), std::string::npos)
        << problems[0];
    EXPECT_NE(problems[0].find("the kernel " + kernelPath(snapshotSubvolume(kSecond)) + " does not exist"),
              std::string::npos)
        << problems[0];
}

TEST(SnapshotMenu, AnEntryMustMountItsOwnSnapshot)
{
    // The second snapshot's entry boots the first snapshot's subvolume.
    TemporaryTree tree;
    const std::string wrong = replaced(snapshotSubmenu(kSecond),
                                       "subvol=\"timeshift-btrfs/snapshots/" + std::string(kSecond),
                                       "subvol=\"timeshift-btrfs/snapshots/" + std::string(kFirst));
    ASSERT_NE(wrong, snapshotSubmenu(kSecond));
    const std::string menu = snapshotMenu({kFirst}) + wrong;
    addSystem(tree, mainMenu(), menu, {kFirst, kSecond});
    const std::vector<std::string> problems = check(tree, {kFirst, kSecond});
    ASSERT_EQ(problems.size(), 1u) << joined(problems);
    EXPECT_NE(problems[0].find("does not mount the subvolume " + snapshotSubvolume(kSecond)), std::string::npos)
        << problems[0];
}

TEST(SnapshotMenu, TheMenuFilesMustBeThere)
{
    {
        // grub-btrfs printed "No snapshots found" and wrote no file.
        TemporaryTree tree;
        addSystem(tree, mainMenu(), "", {kFirst});
        std::filesystem::remove(tree.path() + "/@" + kSnapshotMenuFile);
        const std::vector<std::string> problems = check(tree, {kFirst});
        ASSERT_EQ(problems.size(), 1u) << joined(problems);
        EXPECT_NE(problems[0].find("does not exist"), std::string::npos) << problems[0];
    }
    {
        // grub.cfg was not generated with 41_snapshots-btrfs.
        TemporaryTree tree;
        const std::string withoutSubmenu =
            mainMenu().substr(0, mainMenu().find("### BEGIN /etc/grub.d/41_snapshots-btrfs ###"));
        addSystem(tree, withoutSubmenu, snapshotMenu({kFirst}), {kFirst});
        const std::vector<std::string> problems = check(tree, {kFirst});
        ASSERT_EQ(problems.size(), 1u) << joined(problems);
        EXPECT_NE(problems[0].find("does not load the snapshot menu"), std::string::npos) << problems[0];
    }
    {
        // Nothing is retained: there is nothing to offer.
        TemporaryTree tree;
        EXPECT_TRUE(check(tree, {}).empty());
    }
}
