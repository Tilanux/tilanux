// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "TargetConfiguration.h"

#include "InstallationCommands.h"
#include "TargetMounts.h"

#include "contracts/InstallationRequest.h"
#include "contracts/PartitionPlan.h"

#include "base/File.h"
#include "base/Strings.h"

#include <filesystem>
#include <optional>
#include <sys/stat.h>

namespace file = tilanux::base::file;
namespace fs = std::filesystem;
namespace strings = tilanux::base::strings;

bool configureTarget(InstallationCommands& commands, const installer::Options& options,
                     const std::vector<TargetPartition>& partitions)
{
    std::vector<FileSystemMount> mounts;
    for (const TargetPartition& partition : partitions) {
        const std::string uuid = commands.uuidOf(partition.device);
        if (uuid.empty())
            return commands.fail("The file system on " + partition.device + " has no UUID.");
        mounts.push_back({uuid, partition.mountPoint, partition.fsType});
    }
    if (!commands.writeFile(commands.inTarget("/etc/fstab"), fstab(mounts))
        || !commands.writeFile(commands.inTarget("/etc/hostname"), options.hostName + '\n')
        || !commands.writeFile(commands.inTarget("/etc/hosts"), hosts(options.hostName)))
        return false;

    std::error_code error;
    fs::remove(commands.inTarget("/etc/localtime"), error);
    fs::create_symlink("/usr/share/zoneinfo/" + options.timeZone, commands.inTarget("/etc/localtime"), error);
    if (error)
        return commands.fail("Cannot set the time zone: " + error.message());

    // The language and keyboard the live system was started with, then the
    // language chosen.
    for (const char* path : {"/etc/default/locale", "/etc/locale.gen", "/etc/default/keyboard"}) {
        if (fs::exists(path))
            fs::copy_file(path, commands.inTarget(path), fs::copy_options::overwrite_existing, error);
    }
    if (!options.language.empty() && !writeLanguage(commands.target(), options.language))
        return commands.fail("Cannot set the language to " + options.language + '.');
    if (fs::exists(commands.inTarget("/usr/sbin/locale-gen")) && !commands.chroot({"locale-gen"}))
        return false;

    // A machine of its own, not the live image's.
    fs::remove(commands.inTarget("/etc/machine-id"), error);
    fs::remove(commands.inTarget("/var/lib/dbus/machine-id"), error);
    if (!commands.exec({"systemd-machine-id-setup", "--root=" + commands.target()}))
        return false;
    if (fs::exists(commands.inTarget("/var/lib/dbus")))
        fs::create_symlink("/etc/machine-id", commands.inTarget("/var/lib/dbus/machine-id"), error);

    // Networks joined while trying the system, Wi-Fi passwords included.
    const std::string connections = "/etc/NetworkManager/system-connections";
    if (fs::is_directory(connections) && fs::is_directory(commands.inTarget(connections))) {
        for (const auto& entry : fs::directory_iterator(connections, error)) {
            const std::string destination = commands.inTarget(connections) + '/' + entry.path().filename().string();
            if (entry.is_regular_file()
                && fs::copy_file(entry.path(), destination, fs::copy_options::overwrite_existing, error))
                ::chmod(destination.c_str(), 0600);
        }
    }
    return true;
}

bool writeLanguage(const std::string& root, const std::string& locale)
{
    const std::string defaultLocalePath = root + "/etc/default/locale";
    const std::string localeGenPath = root + "/etc/locale.gen";
    if (!file::writeAtomically(defaultLocalePath, defaultLocale(file::read(defaultLocalePath).value_or(""), locale))
        || !file::writeAtomically(localeGenPath, localeGen(file::read(localeGenPath).value_or(""), locale)))
        return false;
    ::chmod(defaultLocalePath.c_str(), 0644);
    ::chmod(localeGenPath.c_str(), 0644);
    return true;
}

std::string fstab(const std::vector<FileSystemMount>& mounts)
{
    std::string text = "# <file system> <mount point> <type> <options> <dump> <pass>\n";
    std::vector<std::string> mountPoints;
    for (const FileSystemMount& mount : mounts)
        mountPoints.push_back(mount.mountPoint);
    for (const size_t index : mountOrder(mountPoints)) {
        const FileSystemMount& mount = mounts[index];
        const std::string device = "UUID=" + mount.uuid;
        if (mount.mountPoint == installer::kMountSwap) {
            text += device + " none swap sw 0 0\n";
        } else if (mount.fsType == "vfat") {
            text += device + ' ' + mount.mountPoint + " vfat umask=0077 0 1\n";
        } else {
            // fsck checks ext4 only: the root first, the rest after it.
            const char* pass = mount.fsType != "ext4" ? "0" : mount.mountPoint == "/" ? "1" : "2";
            text += device + ' ' + mount.mountPoint + ' ' + mount.fsType + " defaults,noatime 0 " + pass + '\n';
        }
    }
    return text;
}

std::string hosts(const std::string& hostName)
{
    return "127.0.0.1\tlocalhost\n"
           "127.0.1.1\t" + hostName + "\n"
           "\n"
           "::1\t\tlocalhost ip6-localhost ip6-loopback\n"
           "ff02::1\t\tip6-allnodes\n"
           "ff02::2\t\tip6-allrouters\n";
}

std::string defaultLocale(std::string_view defaultLocaleFile, const std::string& locale)
{
    std::string text = "LANG=" + locale + '\n';
    for (const std::string& line : strings::split(defaultLocaleFile, '\n')) {
        // Each of these would put the messages in another language.
        if (line.empty() || line.starts_with("LANG=") || line.starts_with("LANGUAGE=") || line.starts_with("LC_ALL=")
            || line.starts_with("LC_MESSAGES="))
            continue;
        text += line + '\n';
    }
    return text;
}

std::string localeGen(std::string_view localeGenFile, const std::string& locale)
{
    const std::vector<std::string> entry {locale, "UTF-8"};
    std::string_view body = localeGenFile;
    if (body.ends_with('\n'))
        body.remove_suffix(1);
    std::string text;
    bool enabled = false;
    for (const std::string& line : body.empty() ? std::vector<std::string>() : strings::split(body, '\n')) {
        std::string_view uncommented = line;
        while (uncommented.starts_with('#'))
            uncommented.remove_prefix(1);
        if (!enabled && strings::splitWhitespace(uncommented) == entry) {
            text += locale + " UTF-8\n";
            enabled = true;
            continue;
        }
        text += line + '\n';
    }
    if (!enabled)
        text += locale + " UTF-8\n";
    return text;
}
