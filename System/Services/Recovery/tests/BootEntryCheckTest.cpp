// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// Whether a restored system's GRUB menu starts it, over a directory tree
// standing in for the Btrfs top level: the configuration update-grub
// writes for @, and the ways it can fail to reference a kernel and an
// initramfs that exist in @.
#include "BootEntryCheck.h"
#include "GrubFixtures.h"
#include "TemporaryTree.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace tilanux::recovery;
using namespace tilanux::recovery::testing;

namespace {

std::string joined(const std::vector<std::string>& problems)
{
    std::string text;
    for (const std::string& problem : problems)
        text += problem + "\n";
    return text;
}

std::vector<std::string> problemsOf(const std::string& config, const TemporaryTree& tree)
{
    const auto menu = parseGrubMenu(config);
    EXPECT_TRUE(menu.ok()) << menu.error();
    if (!menu.ok())
        return {"unreadable"};
    return restoredMenuProblems(menu.value(), tree.path(), kUuid);
}

// @ with its kernel and initramfs.
void addSystem(TemporaryTree& tree, std::string_view subvolume = "@")
{
    tree.addFile(kernelPath(subvolume), "kernel");
    tree.addFile(initramfsPath(subvolume), "initramfs");
}

} // namespace

TEST(RestoredMenu, TheMenuUpdateGrubWritesForTheRestoredSystemStartsIt)
{
    TemporaryTree tree;
    addSystem(tree);
    const std::vector<std::string> problems = problemsOf(mainMenu(), tree);
    EXPECT_TRUE(problems.empty()) << joined(problems);
}

TEST(RestoredMenu, AMissingKernelOrInitramfsFails)
{
    {
        TemporaryTree tree;
        tree.addFile(initramfsPath("@"));
        const std::vector<std::string> problems = problemsOf(mainMenu(), tree);
        ASSERT_FALSE(problems.empty());
        EXPECT_NE(problems.front().find("first entry"), std::string::npos) << problems.front();
        EXPECT_NE(problems.front().find("the kernel " + kernelPath("@") + " does not exist"), std::string::npos)
            << problems.front();
    }
    {
        TemporaryTree tree;
        tree.addFile(kernelPath("@"));
        const std::vector<std::string> problems = problemsOf(mainMenu(), tree);
        ASSERT_FALSE(problems.empty());
        EXPECT_NE(problems.front().find("the initramfs " + initramfsPath("@") + " does not exist"), std::string::npos)
            << problems.front();
    }
    {
        // An empty initramfs, as a failed update-initramfs leaves it.
        TemporaryTree tree;
        tree.addFile(kernelPath("@"));
        tree.addFile(initramfsPath("@"), "");
        const std::vector<std::string> problems = problemsOf(mainMenu(), tree);
        ASSERT_FALSE(problems.empty());
        EXPECT_NE(problems.front().find("is empty"), std::string::npos) << problems.front();
    }
}

TEST(RestoredMenu, AnEntryWithoutAnInitramfsFails)
{
    TemporaryTree tree;
    addSystem(tree);
    const std::string config = replaced(mainMenu(), std::string("\tinitrd\t") + initramfsPath("@") + "\n", "");
    const std::vector<std::string> problems = problemsOf(config, tree);
    ASSERT_FALSE(problems.empty());
    EXPECT_NE(problems.front().find("loads no initramfs"), std::string::npos) << problems.front();
}

TEST(RestoredMenu, TheFirstEntryMustStartAtOfThisFileSystem)
{
    TemporaryTree tree;
    addSystem(tree);
    addSystem(tree, snapshotSubvolume("2026-12-26_12-00-00"));
    struct Case
    {
        std::string config;
        std::string problemPart;
    };
    const Case cases[] = {
        // A menu generated while the snapshot was the root.
        {mainMenu(snapshotSubvolume("2026-12-26_12-00-00")), "is not in /@/boot/"},
        {replaced(mainMenu(), "rootflags=subvol=@", "rootflags=subvol=@other"), "does not mount the subvolume @"},
        {replaced(mainMenu(), std::string("root=UUID=") + kUuid, "root=/dev/vda2"),
         "does not name the file system as the root"},
        {replaced(mainMenu(), std::string("--set=root ") + kUuid, "--set=root 11111111-2222-3333-4444-555555555555"),
         "selects the file system 11111111-2222-3333-4444-555555555555"},
        {"menuentry 'UEFI Firmware Settings' {\n fwsetup\n}\n" + mainMenu(), "loads no Linux kernel"},
        {"", "has no entries"},
    };
    for (const Case& c : cases) {
        const std::vector<std::string> problems = problemsOf(c.config, tree);
        ASSERT_FALSE(problems.empty()) << c.problemPart;
        EXPECT_NE(problems.front().find(c.problemPart), std::string::npos) << joined(problems);
    }
}

TEST(RestoredMenu, NoOtherEntryMayLoadAMissingFileOfAt)
{
    TemporaryTree tree;
    addSystem(tree);
    const std::string missing = "/@/boot/vmlinuz-6.1.0-gone-amd64";
    const std::string config = mainMenu() + "menuentry 'Old kernel' {\n search --fs-uuid --set=root " + kUuid
        + "\n linux " + missing + " root=UUID=" + kUuid + "\n initrd " + initramfsPath("@") + "\n}\n";
    const std::vector<std::string> problems = problemsOf(config, tree);
    ASSERT_EQ(problems.size(), 1u) << joined(problems);
    EXPECT_NE(problems.front().find("\"Old kernel\""), std::string::npos) << problems.front();
    EXPECT_NE(problems.front().find(missing + " does not exist"), std::string::npos) << problems.front();
}

TEST(BootFile, IsARegularNonEmptyFileReachedWithoutLinks)
{
    TemporaryTree tree;
    tree.addFile("/@/boot/vmlinuz-1", "kernel");
    tree.addSymlink("/@/boot/vmlinuz-2", "vmlinuz-1");
    tree.addSymlink("/@/linked", "boot");
    tree.addDirectory("/@/boot/directory");
    EXPECT_EQ(bootFileProblem(tree.path(), "/@/boot/vmlinuz-1"), "");
    EXPECT_NE(bootFileProblem(tree.path(), "/@/boot/vmlinuz-2").find("is a symbolic link"), std::string::npos);
    EXPECT_NE(bootFileProblem(tree.path(), "/@/linked/vmlinuz-1").find("symbolic link"), std::string::npos);
    EXPECT_NE(bootFileProblem(tree.path(), "/@/boot/directory").find("not a regular file"), std::string::npos);
    EXPECT_NE(bootFileProblem(tree.path(), "/@/boot/../boot/vmlinuz-1").find(". or .."), std::string::npos);
    EXPECT_NE(bootFileProblem(tree.path(), "@/boot/vmlinuz-1").find("not a path from the top"), std::string::npos);
    EXPECT_NE(bootFileProblem(tree.path(), "/@/boot/vmlinuz-3").find("does not exist"), std::string::npos);
}

TEST(BootFile, BootableKernelsHaveAMatchingInitramfs)
{
    TemporaryTree tree;
    tree.addFile("/@/boot/vmlinuz-6.12.48+deb13-amd64");
    tree.addFile("/@/boot/initrd.img-6.12.48+deb13-amd64");
    tree.addFile("/@/boot/vmlinuz-6.12.41+deb13-amd64");      // no initramfs
    tree.addFile("/@/boot/initrd.img-6.12.30+deb13-amd64");   // no kernel
    tree.addFile("/@/boot/vmlinuz-6.12.10+deb13-amd64");
    tree.addFile("/@/boot/initrd.img-6.12.10+deb13-amd64", ""); // empty
    tree.addFile("/@/boot/config-6.12.48+deb13-amd64");
    const auto kernels = bootableKernels(tree.path(), "@");
    ASSERT_TRUE(kernels.ok()) << kernels.error();
    EXPECT_EQ(kernels.value(), std::vector<std::string>{"6.12.48+deb13-amd64"});

    tree.addDirectory("/empty/boot");
    const auto none = bootableKernels(tree.path(), "empty");
    ASSERT_TRUE(none.ok()) << none.error();
    EXPECT_TRUE(none.value().empty());
    EXPECT_FALSE(bootableKernels(tree.path(), "missing").ok());
}
