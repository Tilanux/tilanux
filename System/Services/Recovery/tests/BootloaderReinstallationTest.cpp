// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// Reading the GRUB answers the installer recorded in debconf, and the
// grub-install command lines a restoration runs from them.
#include "BootloaderReinstallation.h"

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

using namespace tilanux::recovery;

namespace {

// As debconf's File driver writes /var/cache/debconf/config.dat.
constexpr char kBiosDatabase[] = R"(Name: debconf/frontend
Template: debconf/frontend
Value: Dialog
Owners: debconf
Flags: seen

Name: grub-pc/install_devices
Template: grub-pc/install_devices
Value: /dev/disk/by-id/ata-QEMU_HARDDISK_QM00001
Owners: grub-pc
Flags: seen
Variables:
 CHOICES = /dev/sda (21474 MB; QEMU_HARDDISK)
 RAW_CHOICES = /dev/disk/by-id/ata-QEMU_HARDDISK_QM00001

Name: grub2/update_nvram
Template: grub2/update_nvram
Owners: grub-efi-amd64
)";

using Commands = std::vector<std::vector<std::string>>;

} // namespace

TEST(BootloaderReinstallation, ReadsTheDebconfDatabase)
{
    const auto questions = parseDebconfDatabase(kBiosDatabase);
    ASSERT_TRUE(questions) << questions.error();
    const std::map<std::string, std::string> expected{
        {"debconf/frontend", "Dialog"},
        {"grub-pc/install_devices", "/dev/disk/by-id/ata-QEMU_HARDDISK_QM00001"},
        {"grub2/update_nvram", ""},
    };
    EXPECT_EQ(questions.value(), expected);
}

TEST(BootloaderReinstallation, RejectsAMalformedDatabase)
{
    EXPECT_FALSE(parseDebconfDatabase("Template: grub-pc/install_devices\nValue: /dev/sda\n"));
    EXPECT_FALSE(parseDebconfDatabase("Name: a\nValue: 1\n\nName: a\nValue: 2\n"));
    EXPECT_FALSE(parseDebconfDatabase("Name: a\nName: b\n"));
    EXPECT_FALSE(parseDebconfDatabase("Name: a\nthis is no field\n"));
    const auto empty = parseDebconfDatabase("");
    ASSERT_TRUE(empty) << empty.error();
    EXPECT_TRUE(empty.value().empty());
}

TEST(BootloaderReinstallation, BiosInstallsToEveryRecordedDevice)
{
    const auto one = grubInstallCommands(Firmware::Bios, parseDebconfDatabase(kBiosDatabase).value());
    ASSERT_TRUE(one) << one.error();
    EXPECT_EQ(one.value(), (Commands{{"/usr/sbin/grub-install", "--target=i386-pc", "--recheck",
                                      "/dev/disk/by-id/ata-QEMU_HARDDISK_QM00001"}}));

    const auto two = grubInstallCommands(Firmware::Bios, {{"grub-pc/install_devices", "/dev/sda, /dev/sdb"}});
    ASSERT_TRUE(two) << two.error();
    EXPECT_EQ(two.value(), (Commands{{"/usr/sbin/grub-install", "--target=i386-pc", "--recheck", "/dev/sda"},
                                     {"/usr/sbin/grub-install", "--target=i386-pc", "--recheck", "/dev/sdb"}}));
}

TEST(BootloaderReinstallation, BiosNeedsAPlainRecordedDevice)
{
    EXPECT_FALSE(grubInstallCommands(Firmware::Bios, {}));
    EXPECT_FALSE(grubInstallCommands(Firmware::Bios, {{"grub-pc/install_devices", ""}}));
    for (const char* device : {"sda", "/dev/", "/dev/../etc/passwd", "/dev/sda --force", "/dev/./sda", "/dev/sda/",
                               "/tmp/disk", "/dev/sd,a"}) {
        EXPECT_FALSE(grubInstallCommands(Firmware::Bios, {{"grub-pc/install_devices", device}})) << device;
    }
}

TEST(BootloaderReinstallation, UefiFollowsTheRecordedAnswers)
{
    const std::vector<std::string> base{"/usr/sbin/grub-install", "--target=x86_64-efi", "--efi-directory=/boot/efi",
                                        "--bootloader-id=debian", "--recheck"};
    const auto unanswered = grubInstallCommands(Firmware::Uefi, {});
    ASSERT_TRUE(unanswered) << unanswered.error();
    EXPECT_EQ(unanswered.value(), Commands{base});

    const auto fresh = grubInstallCommands(Firmware::Uefi, {{"grub2/force_efi_extra_removable", "true"},
                                                            {"grub2/update_nvram", "false"}});
    ASSERT_TRUE(fresh) << fresh.error();
    std::vector<std::string> expected = base;
    expected.emplace_back("--force-extra-removable");
    expected.emplace_back("--no-nvram");
    EXPECT_EQ(fresh.value(), Commands{expected});

    const auto defaults = grubInstallCommands(Firmware::Uefi, {{"grub2/force_efi_extra_removable", "false"},
                                                               {"grub2/update_nvram", "true"}});
    ASSERT_TRUE(defaults) << defaults.error();
    EXPECT_EQ(defaults.value(), Commands{base});

    EXPECT_FALSE(grubInstallCommands(Firmware::Uefi, {{"grub2/update_nvram", "yes"}}));
}
