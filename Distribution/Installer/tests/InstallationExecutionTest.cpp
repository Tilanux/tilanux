// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "BootloaderInstallation.h"
#include "InstallationExecution.h"
#include "PartitionCreation.h"
#include "StorageDeviceDiscovery.h"
#include "TargetConfiguration.h"
#include "TargetMounts.h"
#include "TargetPackages.h"

#include "base/File.h"

#include <filesystem>
#include <gtest/gtest.h>
#include <map>

TEST(Plan, newPartition)
{
    EXPECT_EQ(newPartition(2048, 1048576, "U", "EFI"), "start=2048, size=1048576, type=U, name=\"EFI\"\n");
    EXPECT_EQ(newPartition(4096, 100, "L", ""), "start=4096, size=100, type=L\n");
}

TEST(Plan, partitionPaths)
{
    EXPECT_EQ(partitionPath("/dev/sda", 2), "/dev/sda2");
    EXPECT_EQ(partitionPath("/dev/nvme0n1", 1), "/dev/nvme0n1p1");
    EXPECT_EQ(partitionPath("/dev/mmcblk0", 2), "/dev/mmcblk0p2");
    EXPECT_EQ(partitionPath("/dev/loop7", 2), "/dev/loop7p2");
}

TEST(Plan, onDisk)
{
    EXPECT_TRUE(isOnDisk("/dev/sda", "/dev/sda"));
    EXPECT_TRUE(isOnDisk("/dev/sda1", "/dev/sda"));
    EXPECT_TRUE(isOnDisk("/dev/sda12", "/dev/sda"));
    EXPECT_FALSE(isOnDisk("/dev/sdaa", "/dev/sda"));
    EXPECT_FALSE(isOnDisk("/dev/sdb1", "/dev/sda"));
    EXPECT_TRUE(isOnDisk("/dev/nvme0n1p2", "/dev/nvme0n1"));
    EXPECT_FALSE(isOnDisk("/dev/nvme0n10", "/dev/nvme0n1"));
    EXPECT_FALSE(isOnDisk("/dev/loop10", "/dev/loop1"));
    EXPECT_TRUE(isOnDisk("/dev/loop1p1", "/dev/loop1"));
    EXPECT_FALSE(isOnDisk("/dev/loop1p", "/dev/loop1"));
}

TEST(Plan, fstab)
{
    const std::string text = fstab({{"S", "swap", "swap"},
                                    {"H", "/home", "btrfs"},
                                    {"E", "/boot/efi", "vfat"},
                                    {"R", "/", "ext4"},
                                    {"V", "/var", "ext4"}});
    EXPECT_EQ(text, "# <file system> <mount point> <type> <options> <dump> <pass>\n"
                    "UUID=R / ext4 defaults,noatime 0 1\n"
                    "UUID=H /home btrfs defaults,noatime 0 0\n"
                    "UUID=V /var ext4 defaults,noatime 0 2\n"
                    "UUID=E /boot/efi vfat umask=0077 0 1\n"
                    "UUID=S none swap sw 0 0\n");
}

TEST(Plan, mountOrder)
{
    EXPECT_EQ(mountOrder({"/boot/efi", "swap", "/", "/boot", "/home"}),
              (std::vector<size_t> {2, 3, 4, 0, 1}));
}

TEST(Plan, unsquashfsProgress)
{
    EXPECT_DOUBLE_EQ(*unsquashfsProgress("42"), 0.42);
    EXPECT_DOUBLE_EQ(*unsquashfsProgress("100"), 1);
    EXPECT_FALSE(unsquashfsProgress("Parallel unsquashfs: Using 16 processors"));
    EXPECT_FALSE(unsquashfsProgress("140"));
}

TEST(Plan, codename)
{
    EXPECT_EQ(codename("PRETTY_NAME=\"Debian GNU/Linux 13 (trixie)\"\nVERSION_CODENAME=trixie\n"), "trixie");
    EXPECT_EQ(codename("ID=debian\n"), "");
}

TEST(Plan, subvolumeMounts)
{
    TargetPartition esp {"/dev/vda1", "/boot/efi", "vfat", true, {}};
    TargetPartition root {"/dev/vda2", "/", "btrfs", true, {{"@", "/"}, {"@home", "/home"}}};
    TargetPartition swap {"/dev/vda3", "swap", "swap", true, {}};
    const std::vector<TargetFileSystem> fileSystems = targetFileSystems({esp, root, swap});
    EXPECT_EQ(fileSystems, (std::vector<TargetFileSystem> {{"/dev/vda1", "/boot/efi", "vfat", ""},
                                                           {"/dev/vda2", "/", "btrfs", "@"},
                                                           {"/dev/vda2", "/home", "btrfs", "@home"},
                                                           {"/dev/vda3", "swap", "swap", ""}}));
    // The system partition is mounted through its subvolumes only, by name.
    EXPECT_EQ(mountArguments(fileSystems[1]),
              (std::vector<std::string> {"-t", "btrfs", "-o", "subvol=@", "/dev/vda2"}));
    EXPECT_EQ(mountArguments(fileSystems[2]),
              (std::vector<std::string> {"-t", "btrfs", "-o", "subvol=@home", "/dev/vda2"}));
    EXPECT_EQ(mountArguments(fileSystems[0]), (std::vector<std::string> {"/dev/vda1"}));
    std::vector<std::string> mountPoints;
    for (const TargetFileSystem& fileSystem : fileSystems)
        mountPoints.push_back(fileSystem.mountPoint);
    EXPECT_EQ(mountOrder(mountPoints), (std::vector<size_t> {1, 2, 0, 3}));

    // A Btrfs "/" with /home on a partition of its own, and one kept as it is.
    root.subvolumes = {{"@", "/"}};
    const TargetPartition home {"/dev/vda4", "/home", "ext4", false, {}};
    EXPECT_EQ(targetFileSystems({root, home}), (std::vector<TargetFileSystem> {{"/dev/vda2", "/", "btrfs", "@"},
                                                                                {"/dev/vda4", "/home", "ext4", ""}}));
    root.subvolumes.clear();
    root.format = false;
    EXPECT_EQ(mountArguments(targetFileSystems({root}).front()), (std::vector<std::string> {"/dev/vda2"}));
}

// The fstab of the file systems the target is mounted from, with each
// device's UUID, as the configuration stage writes it.
static std::string fstabOf(const std::vector<TargetPartition>& partitions,
                           const std::map<std::string, std::string>& uuids)
{
    std::vector<FileSystemMount> mounts;
    for (const TargetFileSystem& fileSystem : targetFileSystems(partitions))
        mounts.push_back({uuids.at(fileSystem.device), fileSystem.mountPoint, fileSystem.fsType, fileSystem.subvolume});
    return fstab(mounts);
}

TEST(TargetConfiguration, fstabOfAutomaticBtrfs)
{
    const TargetPartition esp {"/dev/vda1", "/boot/efi", "vfat", true, {}};
    const TargetPartition root {"/dev/vda2", "/", "btrfs", true, {{"@", "/"}, {"@home", "/home"}}};
    const std::map<std::string, std::string> uuids {{"/dev/vda1", "E"}, {"/dev/vda2", "R"}};
    // Both subvolumes by name on the one file system; no swap entry.
    EXPECT_EQ(fstabOf({esp, root}, uuids), "# <file system> <mount point> <type> <options> <dump> <pass>\n"
                                           "UUID=R / btrfs defaults,noatime,subvol=@ 0 0\n"
                                           "UUID=R /home btrfs defaults,noatime,subvol=@home 0 0\n"
                                           "UUID=E /boot/efi vfat umask=0077 0 1\n");
    // A BIOS plan: its BIOS boot partition is no file system.
    EXPECT_EQ(fstabOf({root}, uuids), "# <file system> <mount point> <type> <options> <dump> <pass>\n"
                                      "UUID=R / btrfs defaults,noatime,subvol=@ 0 0\n"
                                      "UUID=R /home btrfs defaults,noatime,subvol=@home 0 0\n");
}

TEST(TargetConfiguration, fstabOfManualPlans)
{
    // A Btrfs "/" in @ with /home on a kept partition of its own, and swap.
    const TargetPartition esp {"/dev/sda1", "/boot/efi", "vfat", false, {}};
    const TargetPartition root {"/dev/sda2", "/", "btrfs", true, {{"@", "/"}}};
    const TargetPartition home {"/dev/sda3", "/home", "ext4", false, {}};
    const TargetPartition swap {"/dev/sda4", "swap", "swap", true, {}};
    const std::map<std::string, std::string> uuids {
            {"/dev/sda1", "E"}, {"/dev/sda2", "R"}, {"/dev/sda3", "H"}, {"/dev/sda4", "S"}};
    EXPECT_EQ(fstabOf({swap, home, esp, root}, uuids), "# <file system> <mount point> <type> <options> <dump> <pass>\n"
                                                       "UUID=R / btrfs defaults,noatime,subvol=@ 0 0\n"
                                                       "UUID=H /home ext4 defaults,noatime 0 2\n"
                                                       "UUID=E /boot/efi vfat umask=0077 0 1\n"
                                                       "UUID=S none swap sw 0 0\n");
    // A kept Btrfs "/" is mounted whole, without a subvolume.
    const TargetPartition kept {"/dev/sda2", "/", "btrfs", false, {}};
    EXPECT_EQ(fstabOf({kept, swap}, uuids), "# <file system> <mount point> <type> <options> <dump> <pass>\n"
                                            "UUID=R / btrfs defaults,noatime 0 0\n"
                                            "UUID=S none swap sw 0 0\n");
}

TEST(TargetConfiguration, setupStateCommand)
{
    installer::Options options;
    EXPECT_EQ(setupStateCommand(options), (std::vector<std::string> {"/usr/bin/tilanux-setup-state", "set-pending"}));
    options.languageHint = "de_DE.UTF-8";
    EXPECT_EQ(setupStateCommand(options), (std::vector<std::string> {"/usr/bin/tilanux-setup-state", "set-pending",
                                                                     "--language", "de_DE.UTF-8"}));
    options.keyboardHint = "de+nodeadkeys";
    EXPECT_EQ(setupStateCommand(options),
              (std::vector<std::string> {"/usr/bin/tilanux-setup-state", "set-pending", "--language", "de_DE.UTF-8",
                                         "--keyboard", "de+nodeadkeys"}));
    options.languageHint.clear();
    EXPECT_EQ(setupStateCommand(options), (std::vector<std::string> {"/usr/bin/tilanux-setup-state", "set-pending",
                                                                     "--keyboard", "de+nodeadkeys"}));
}

TEST(TargetConfiguration, recoveryOutcome)
{
    using installer::RecoveryObstacle;
    EXPECT_EQ(recoveryOutcome(RecoveryObstacle::None, 0), RecoveryOutcome::Protected);
    EXPECT_EQ(recoveryOutcome(RecoveryObstacle::SeparateBoot, 3), RecoveryOutcome::Unavailable);
    EXPECT_EQ(recoveryOutcome(RecoveryObstacle::SystemNotBtrfs, 3), RecoveryOutcome::Unavailable);
    // The plan and the target's own check disagree (11.9).
    EXPECT_EQ(recoveryOutcome(RecoveryObstacle::None, 3), RecoveryOutcome::UnexpectedlyUnavailable);
    EXPECT_EQ(recoveryOutcome(RecoveryObstacle::HomeInsideSystem, 0), RecoveryOutcome::UnexpectedlyProtected);
    // Anything else is a failure, whatever the plan.
    for (const int status : {1, 2, 4, 125, 126, 127, 255}) {
        EXPECT_EQ(recoveryOutcome(RecoveryObstacle::None, status), RecoveryOutcome::Failed);
        EXPECT_EQ(recoveryOutcome(RecoveryObstacle::SeparateVar, status), RecoveryOutcome::Failed);
    }
}

TEST(Bootloader, debconfSelections)
{
#if defined(__aarch64__)
    GTEST_SKIP() << "The package names checked are amd64's.";
#else
    const BootloaderTarget bios {.uefi = false, .freshEsp = false, .nvram = true, .disk = "/dev/sda", .offlinePool = {}};
    EXPECT_EQ(bootloaderSelections(bios, "/dev/disk/by-id/ata-DISK_1"),
              "grub-pc grub-pc/install_devices multiselect /dev/disk/by-id/ata-DISK_1\n");
    BootloaderTarget uefi {.uefi = true, .freshEsp = true, .nvram = true, .disk = "/dev/sda", .offlinePool = {}};
    EXPECT_EQ(bootloaderSelections(uefi, {}), "grub-efi-amd64 grub2/force_efi_extra_removable boolean true\n");
    // A shared EFI system partition keeps its removable media path.
    uefi.freshEsp = false;
    EXPECT_EQ(bootloaderSelections(uefi, {}), "");
    uefi.nvram = false;
    EXPECT_EQ(bootloaderSelections(uefi, {}), "grub-efi-amd64 grub2/update_nvram boolean false\n");
#endif
}

TEST(Bootloader, persistentDiskPath)
{
    namespace fs = std::filesystem;
    tilanux::base::file::TemporaryDirectory directory {"/tmp"};
    ASSERT_TRUE(directory.isValid());
    const std::string disk = directory.path() + "/sda";
    const std::string other = directory.path() + "/sdb";
    ASSERT_TRUE(tilanux::base::file::writeAtomically(disk, ""));
    ASSERT_TRUE(tilanux::base::file::writeAtomically(other, ""));
    const std::string byId = directory.path() + "/by-id";
    fs::create_directory(byId);
    // Without a link the disk's own path is its only name.
    EXPECT_EQ(persistentDiskPath(disk, byId), disk);
    fs::create_symlink("../sdb", byId + "/ata-OTHER");
    fs::create_symlink("../sda", byId + "/wwn-0x5000");
    fs::create_symlink("../sda", byId + "/ata-DISK_1");
    EXPECT_EQ(persistentDiskPath(disk, byId), byId + "/ata-DISK_1");
    EXPECT_EQ(persistentDiskPath(other, byId), byId + "/ata-OTHER");
}

namespace {

// A system payload and its manifest in a directory of their own, for the
// installation's first stage. The destination disk does not exist: anything
// past the verification fails at the destination check, before any write.
struct PayloadFixture
{
    tilanux::base::file::TemporaryDirectory directory {"/tmp"};
    InstallationExecution::Paths paths;
    installer::Options options;
    std::vector<std::string> stages;

    PayloadFixture()
    {
        paths.log = directory.path() + "/install.log";
        paths.payload = directory.path() + "/filesystem.squashfs";
        paths.manifest = directory.path() + "/payload.manifest";
        paths.target = directory.path() + "/target";
        paths.jobRecord = directory.path() + "/job";
        options.disk = directory.path() + "/unavailable";
    }

    void write(const std::string& payload, const std::string& sha256)
    {
        namespace file = tilanux::base::file;
        ASSERT_TRUE(file::writeAtomically(paths.payload, payload));
        ASSERT_TRUE(file::writeAtomically(paths.manifest, "sha256=" + sha256 + "\nbytes=" + std::to_string(payload.size())
                                                                  + "\nkernel_package=linux-image-amd64\n"
                                                                    "kernel_version=6.12.43-1\n"
                                                                    "revision=ed641ea80123456789abcdef0123456789abcdef\n"));
    }

    std::string run()
    {
        InstallationExecution job(paths, options, {});
        job.onProgress = [this](const std::string& stage, double fraction) {
            EXPECT_LT(fraction, 1);
            stages.push_back(stage);
        };
        return job.run();
    }

    // The log records every command before it runs.
    bool ranCommands() const
    {
        const std::optional<std::string> log = tilanux::base::file::read(paths.log);
        return !log || log->starts_with("$ ") || log->find("\n$ ") != std::string::npos;
    }
};

// SHA-256 of "abc", FIPS 180-4 example B.1.
constexpr char kAbcDigest[] = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";

} // namespace

TEST(InstallationExecution, missingManifestFailsBeforeAccessingStorage)
{
    PayloadFixture fixture;
    ASSERT_TRUE(fixture.directory.isValid());
    const std::string report = fixture.run();
    EXPECT_NE(report.find(fixture.paths.manifest), std::string::npos);
    EXPECT_NE(report.find("installation medium is damaged"), std::string::npos);
    EXPECT_NE(report.find("Nothing on " + fixture.options.disk + " was changed"), std::string::npos);
    EXPECT_EQ(fixture.stages, std::vector<std::string> {installer::kStageVerify});
    EXPECT_FALSE(fixture.ranCommands());
    const auto log = tilanux::base::file::read(fixture.paths.log);
    ASSERT_TRUE(log);
    EXPECT_NE(log->find("Failed"), std::string::npos);
}

TEST(InstallationExecution, missingPayloadFailsBeforeAccessingStorage)
{
    PayloadFixture fixture;
    ASSERT_TRUE(fixture.directory.isValid());
    fixture.write("abc", kAbcDigest);
    std::filesystem::remove(fixture.paths.payload);
    const std::string report = fixture.run();
    EXPECT_NE(report.find(fixture.paths.payload), std::string::npos);
    EXPECT_NE(report.find("installation medium is damaged"), std::string::npos);
    EXPECT_EQ(fixture.stages, std::vector<std::string> {installer::kStageVerify});
    EXPECT_FALSE(fixture.ranCommands());
}

TEST(InstallationExecution, mismatchedPayloadIsRefusedBeforeTheFirstWrite)
{
    PayloadFixture fixture;
    ASSERT_TRUE(fixture.directory.isValid());
    // The manifest names "abc"; the medium holds something else.
    fixture.write("abc", kAbcDigest);
    ASSERT_TRUE(tilanux::base::file::writeAtomically(fixture.paths.payload, "abd"));
    const std::string report = fixture.run();
    EXPECT_NE(report.find("installation medium is damaged"), std::string::npos);
    EXPECT_NE(report.find("SHA-256"), std::string::npos);
    EXPECT_NE(report.find("Nothing on " + fixture.options.disk + " was changed"), std::string::npos);
    // The disk was not even released, let alone confirmed or partitioned.
    for (const std::string& stage : fixture.stages)
        EXPECT_EQ(stage, installer::kStageVerify);
    EXPECT_FALSE(fixture.ranCommands());
    EXPECT_FALSE(std::filesystem::exists(fixture.paths.target));
}

TEST(InstallationExecution, verifiedPayloadLeadsToTheDestinationCheck)
{
    PayloadFixture fixture;
    ASSERT_TRUE(fixture.directory.isValid());
    fixture.write("abc", kAbcDigest);
    const std::string report = fixture.run();
    // Past verification, the reviewed destination is checked before the
    // first write; this one does not exist.
    EXPECT_EQ(report.find("damaged"), std::string::npos);
    EXPECT_NE(report.find("changed after they were reviewed"), std::string::npos);
    EXPECT_NE(report.find("Nothing on " + fixture.options.disk + " was changed"), std::string::npos);
    ASSERT_FALSE(fixture.stages.empty());
    EXPECT_EQ(fixture.stages.front(), installer::kStageVerify);
    EXPECT_EQ(fixture.stages.back(), installer::kStagePrepare);
    EXPECT_FALSE(fixture.ranCommands());
    const auto log = tilanux::base::file::read(fixture.paths.log);
    ASSERT_TRUE(log);
    EXPECT_NE(log->find("The system payload matches its manifest."), std::string::npos);
}
