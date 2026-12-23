// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationRequestHandler.h"
#include "StorageDeviceDiscovery.h"

#include "base/File.h"

#include <filesystem>
#include <gtest/gtest.h>

namespace fs = std::filesystem;

static void write(const fs::path& path, const std::string& contents)
{
    fs::create_directories(path.parent_path());
    ASSERT_TRUE(tilanux::base::file::writeAtomically(path, contents));
}

TEST(Disks, utilityJobsThatOutliveTheirClient)
{
    namespace dbus = tilanux::base::dbus;
    InstallationRequestHandler::StorageObjects objects;
    const dbus::ObjectPath target{"/block_devices/sda1"};
    EXPECT_TRUE(InstallationRequestHandler::jobsAllowInstallation(objects, "/dev/sda"));
    objects[{"/jobs/1"}]["org.freedesktop.UDisks2.Job"]["Objects"] =
            dbus::Variant(std::vector<dbus::ObjectPath>{target});
    EXPECT_FALSE(InstallationRequestHandler::jobsAllowInstallation(objects, "/dev/sda"));
    const std::string node = "/dev/sda1";
    std::vector<uint8_t> bytes(node.begin(), node.end());
    bytes.push_back(0);
    objects[target]["org.freedesktop.UDisks2.Block"]["Device"] = dbus::Variant(bytes);
    EXPECT_FALSE(InstallationRequestHandler::jobsAllowInstallation(objects, "/dev/sda"));
    EXPECT_TRUE(InstallationRequestHandler::jobsAllowInstallation(objects, "/dev/sdb"));
}

TEST(Disks, partitionMustMatchKernelBeforeFormatting)
{
    tilanux::base::file::TemporaryDirectory sys("/tmp", "installer-test");
    ASSERT_TRUE(sys.isValid());
    const fs::path partition = fs::path(sys.path()) / "block/nvme0n1/nvme0n1p1";
    write(partition / "start", "2048\n");
    write(partition / "size", "8192\n");
    EXPECT_TRUE(matchesPartition("/dev/nvme0n1", "/dev/nvme0n1p1", 1048576, 4194304, sys.path()));
    EXPECT_FALSE(matchesPartition("/dev/nvme0n1", "/dev/nvme0n1p1", 0, 4194304, sys.path()));
    EXPECT_FALSE(matchesPartition("/dev/nvme0n1", "/dev/nvme0n1p1", 1048576, 4194816, sys.path()));
    EXPECT_FALSE(matchesPartition("/dev/nvme0n1", "/dev/nvme0n1p2", 1048576, 4194304, sys.path()));
}

TEST(Disks, list)
{
    tilanux::base::file::TemporaryDirectory sys("/tmp", "installer-test");
    ASSERT_TRUE(sys.isValid());
    const fs::path block = fs::path(sys.path()) / "block";
    write(block / "nvme0n1/size", "1000215216\n");
    write(block / "nvme0n1/ro", "0\n");
    write(block / "nvme0n1/removable", "0\n");
    write(block / "nvme0n1/device/model", "YMTC PC005 512GB   \n");
    write(block / "sda/size", "60000000\n");
    write(block / "sda/removable", "1\n");
    write(block / "sda/device/vendor", "SanDisk \n");
    write(block / "sda/device/model", "Ultra\n");
    write(block / "sdb/size", "60000000\n");
    write(block / "loop0/size", "100\n");
    write(block / "zram0/size", "100\n");
    write(block / "sr0/size", "100\n");
    write(block / "sdc/size", "100\n");
    write(block / "sdc/ro", "1\n");
    write(block / "sdd/size", "0\n");

    const std::vector<Disk> disks = listDisks(sys.path(), "sdb");
    ASSERT_EQ(disks.size(), 2u);
    EXPECT_EQ(disks[0].path, "/dev/nvme0n1");
    EXPECT_EQ(disks[0].model, "YMTC PC005 512GB");
    EXPECT_EQ(disks[0].size, 1000215216ull * 512);
    EXPECT_FALSE(disks[0].removable);
    EXPECT_EQ(disks[1].path, "/dev/sda");
    EXPECT_EQ(disks[1].model, "SanDisk Ultra");
    EXPECT_TRUE(disks[1].removable);
}
