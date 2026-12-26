// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The GRUB menu reader on the configurations update-grub and grub-btrfs
// write, and on GRUB's quoting rules.
#include "GrubFixtures.h"
#include "GrubMenu.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace tilanux::recovery;
using namespace tilanux::recovery::testing;

namespace {

const GrubCommand* findCommand(const std::vector<GrubCommand>& commands, const std::string& name)
{
    for (const GrubCommand& command : commands) {
        if (command.front() == name)
            return &command;
    }
    return nullptr;
}

} // namespace

TEST(GrubMenu, ReadsTheEntriesUpdateGrubWrites)
{
    const auto menu = parseGrubMenu(mainMenu());
    ASSERT_TRUE(menu.ok()) << menu.error();
    const std::vector<GrubMenuEntry>& entries = menu.value().entries;
    ASSERT_EQ(entries.size(), 4u);

    EXPECT_EQ(entries[0].title, "Tilanux GNU/Linux");
    EXPECT_TRUE(entries[0].submenus.empty());
    const GrubCommand* linux = findCommand(entries[0].commands, "linux");
    ASSERT_NE(linux, nullptr);
    EXPECT_EQ((*linux)[1], kernelPath("@"));
    EXPECT_EQ((*linux)[2], std::string("root=UUID=") + kUuid);
    // Both branches of the search hint's if.
    int searches = 0;
    for (const GrubCommand& command : entries[0].commands)
        searches += command.front() == "search" ? 1 : 0;
    EXPECT_EQ(searches, 2);
    // "if ...; then insmod xzio; insmod lzopio; fi" leaves its commands.
    EXPECT_NE(findCommand(entries[0].commands, "insmod"), nullptr);
    EXPECT_EQ(findCommand(entries[0].commands, "then"), nullptr);
    EXPECT_EQ(findCommand(entries[0].commands, "fi"), nullptr);

    EXPECT_EQ(entries[1].submenus, std::vector<std::string>{"Advanced options for Tilanux GNU/Linux"});
    EXPECT_EQ(entries[2].title, std::string("Tilanux GNU/Linux, with Linux ") + kKernelVersion + " (recovery mode)");
    EXPECT_EQ(entries[3].title, "UEFI Firmware Settings");

    // grub-btrfs's submenu holds no entry of its own, only the configfile.
    const GrubCommand* configfile = findCommand(menu.value().commands, "configfile");
    ASSERT_NE(configfile, nullptr);
    EXPECT_EQ((*configfile)[1], "${prefix}/grub-btrfs.cfg");
    // Function bodies are not entries.
    EXPECT_NE(findCommand(menu.value().commands, "set"), nullptr);
}

TEST(GrubMenu, ReadsTheSnapshotMenuGrubBtrfsWrites)
{
    const auto menu = parseGrubMenu(snapshotMenu({"2026-12-26_12-00-00", "2026-12-27_08-30-00"}));
    ASSERT_TRUE(menu.ok()) << menu.error();
    const std::vector<GrubMenuEntry>& entries = menu.value().entries;
    ASSERT_EQ(entries.size(), 3u);
    // The header line.
    EXPECT_TRUE(entries[0].submenus.empty());
    EXPECT_TRUE(entries[0].commands.size() == 1 && entries[0].commands[0].front() == "echo");

    EXPECT_EQ(entries[1].title, std::string("  \"vmlinuz-") + kKernelVersion + "\" & \"initrd.img-" + kKernelVersion
                                    + "\"");
    ASSERT_EQ(entries[1].submenus.size(), 1u);
    const GrubCommand* linux = findCommand(entries[1].commands, "linux");
    ASSERT_NE(linux, nullptr);
    // Quotes inside a word are GRUB's, as in the shell.
    EXPECT_EQ((*linux)[1], kernelPath(snapshotSubvolume("2026-12-26_12-00-00")));
    EXPECT_EQ(linux->back(), "rootflags=rw,relatime,space_cache=v2,subvol=" + snapshotSubvolume("2026-12-26_12-00-00"));
    const GrubCommand* initrd = findCommand(entries[2].commands, "initrd");
    ASSERT_NE(initrd, nullptr);
    EXPECT_EQ((*initrd)[1], initramfsPath(snapshotSubvolume("2026-12-27_08-30-00")));
}

TEST(GrubMenu, FollowsGrubQuoting)
{
    const auto menu = parseGrubMenu("menuentry 'It'\\''s \"here\"' {\n"
                                    "  linux \"/a b/\\$x\\\"\" c\\ d 'e;f' # a comment\n"
                                    "  initrd /one \\\n"
                                    "    /two; echo '{'\n"
                                    "}\n");
    ASSERT_TRUE(menu.ok()) << menu.error();
    ASSERT_EQ(menu.value().entries.size(), 1u);
    const GrubMenuEntry& entry = menu.value().entries[0];
    EXPECT_EQ(entry.title, "It's \"here\"");
    ASSERT_EQ(entry.commands.size(), 3u);
    EXPECT_EQ(entry.commands[0], (GrubCommand{"linux", "/a b/$x\"", "c d", "e;f"}));
    EXPECT_EQ(entry.commands[1], (GrubCommand{"initrd", "/one", "/two"}));
    // A quoted brace opens nothing.
    EXPECT_EQ(entry.commands[2], (GrubCommand{"echo", "{"}));
}

TEST(GrubMenu, RejectsWhatItCannotRead)
{
    for (const char* text : {
             "menuentry 'unterminated {\n}\n",
             "linux \"/boot/vmlinuz\n",
             "menuentry 'open' {\n linux /boot/vmlinuz\n",
             "}\n",
         })
        EXPECT_FALSE(parseGrubMenu(text).ok()) << text;
}
