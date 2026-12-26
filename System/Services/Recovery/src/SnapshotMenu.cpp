// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "SnapshotMenu.h"

#include "BootEntryCheck.h"
#include "BtrfsFileSystem.h"
#include "CommandRunner.h"
#include "GrubMenu.h"
#include "TextFile.h"

#include <optional>

namespace tilanux::recovery {
namespace {

bool loadsSnapshotMenu(const GrubMenu& menu)
{
    for (const GrubCommand& command : menu.commands) {
        if (command.size() == 2 && command[0] == "configfile" && command[1].ends_with("/grub-btrfs.cfg"))
            return true;
    }
    return false;
}

// Why grub-btrfs could not list it, when that can be told: it lists only
// snapshot subvolumes (`btrfs subvolume list -s`), and the @ the first
// restoration replaces, which Timeshift keeps as a snapshot, was created as
// a subvolume.
std::string whyNotListed(const std::string& topLevel, const std::string& subvolume)
{
    const auto identity = subvolumeAt(topLevel + "/" + subvolume);
    if (identity && identity.value() && !identity.value()->isSnapshot())
        return "; its @ was created as a subvolume, not taken as a snapshot (the system a restoration replaced "
               "keeps the subvolume the installer created), and grub-btrfs lists only snapshots";
    return {};
}

// Both files hold a few entries per kernel; anything this large is not one
// update-grub wrote.
constexpr std::size_t kMaximumMenuBytes = 16 * 1024 * 1024;

} // namespace

Outcome<std::optional<GrubMenu>> readGrubMenuFile(const std::string& topLevel, std::string_view systemSubvolume,
                                                  const char* file)
{
    const std::string grubPath = "/" + std::string(systemSubvolume) + file;
    const auto text = readTextFile(topLevel + grubPath, kMaximumMenuBytes);
    if (!text)
        return Failure{text.error()};
    if (!text.value())
        return std::optional<GrubMenu>{};
    auto menu = parseGrubMenu(*text.value());
    if (!menu)
        return Failure{grubPath + " cannot be read: " + menu.error()};
    return std::optional<GrubMenu>(std::move(menu).value());
}

Status regenerateSnapshotMenu()
{
    const auto run = runCommand(kUpdateGrubProgram, {}, kUpdateGrubDeadline);
    if (!run)
        return Failure{"cannot regenerate the GRUB menu: " + run.error()};
    if (!run.value().succeeded())
        return Failure{"cannot regenerate the GRUB menu: " + describeCommandFailure("update-grub", run.value())};
    return Done{};
}

std::vector<std::string> checkSnapshotMenu(const std::string& topLevel, std::string_view systemSubvolume,
                                           const std::vector<TimeshiftSnapshot>& snapshots,
                                           std::string_view fileSystemUuid)
{
    if (snapshots.empty())
        return {};

    const auto grubMenu = readGrubMenuFile(topLevel, systemSubvolume, kGrubMenuFile);
    if (!grubMenu)
        return {"the snapshot menu cannot be checked: " + grubMenu.error()};
    if (!grubMenu.value())
        return {"the GRUB menu /" + std::string(systemSubvolume) + kGrubMenuFile + " does not exist"};
    if (!loadsSnapshotMenu(*grubMenu.value()))
        return {"the GRUB menu does not load the snapshot menu (grub-btrfs.cfg)"};

    const auto menu = readGrubMenuFile(topLevel, systemSubvolume, kSnapshotMenuFile);
    if (!menu)
        return {"the snapshot menu cannot be checked: " + menu.error()};
    if (!menu.value())
        return {"the snapshot menu /" + std::string(systemSubvolume) + kSnapshotMenuFile
                + " does not exist, so it offers none of the " + std::to_string(snapshots.size())
                + " retained snapshots"};

    std::vector<std::string> problems;
    for (const TimeshiftSnapshot& snapshot : snapshots) {
        const std::string subvolume = timeshiftSnapshotSubvolume(snapshot.name);
        const std::string boot = "/" + subvolume + "/boot/";
        std::string firstProblem;
        bool offered = false;
        bool listed = false;
        for (const GrubMenuEntry& entry : menu.value()->entries) {
            const std::optional<BootEntry> boots = bootEntryOf(entry);
            if (!boots || !boots->kernel.starts_with(boot))
                continue;
            listed = true;
            const std::string problem = bootEntryProblem(*boots, topLevel, fileSystemUuid, subvolume);
            if (problem.empty()) {
                offered = true;
                break;
            }
            if (firstProblem.empty())
                firstProblem = "its entry \"" + entry.title + "\" does not start it: " + problem;
        }
        if (offered)
            continue;
        if (!listed)
            problems.push_back("the snapshot menu has no entry for the snapshot " + snapshot.name
                               + whyNotListed(topLevel, subvolume));
        else
            problems.push_back("the snapshot menu does not start the snapshot " + snapshot.name + ": " + firstProblem);
    }
    return problems;
}

std::vector<std::string> checkRunningSnapshotMenu(const SystemLayout& layout,
                                                  const std::vector<TimeshiftSnapshot>& snapshots)
{
    if (snapshots.empty())
        return {};
    if (const auto entered = enterPrivateMountNamespace(); !entered)
        return {"the snapshot menu cannot be checked: " + entered.error()};
    const auto topLevel = BtrfsTopLevel::mount(layout.rootDevice, layout.rootFileSystemUuid);
    if (!topLevel)
        return {"the snapshot menu cannot be checked: " + topLevel.error()};
    return checkSnapshotMenu(topLevel.value().path(), "@", snapshots, layout.rootFileSystemUuid);
}

} // namespace tilanux::recovery
