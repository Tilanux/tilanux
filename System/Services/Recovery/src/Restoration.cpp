// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "Restoration.h"

#include "BootEntryCheck.h"
#include "BootloaderReinstallation.h"
#include "CommandRunner.h"
#include "RecoveryConfiguration.h"
#include "ScopedMount.h"
#include "SnapshotMenu.h"
#include "SystemLayout.h"
#include "Timeshift.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace tilanux::recovery {
namespace {

// Timeshift snapshots one subvolume and moves another; it also mounts the
// device and rereads every snapshot. A run this long has hung.
constexpr std::chrono::seconds kRestoreDeadline{900};

// Releases the mounts beneath a system root in the reverse of the order
// they were made, before the root itself.
class MountStack
{
public:
    MountStack() = default;
    MountStack(const MountStack&) = delete;
    MountStack& operator=(const MountStack&) = delete;
    ~MountStack()
    {
        while (!m_mounts.empty())
            m_mounts.pop_back();
    }

    void push(ScopedMount mount) { m_mounts.push_back(std::move(mount)); }

private:
    std::vector<ScopedMount> m_mounts;
};

Outcome<SubvolumeIdentity> requireSubvolume(const std::string& topLevel, const std::string& subvolume,
                                            const std::string& what)
{
    auto identity = subvolumeAt(topLevel + "/" + subvolume);
    if (!identity)
        return Failure{"cannot read " + what + ": " + identity.error()};
    if (!identity.value())
        return Failure{what + " (" + subvolume + ") does not exist"};
    return *identity.value();
}

// The subvolume /home is mounted from, as a path from the top level, when
// it is on the root file system; empty otherwise.
std::string homeSubvolume(const SystemLayout& layout)
{
    const MountEntry* home = visibleMount(layout.mounts, "/home");
    if (!home || home->fileSystemType != "btrfs" || home->source != layout.rootDevice || home->root.size() < 2)
        return {};
    return home->root.substr(1);
}

// The snapshot of `snapshots` whose @ is the subvolume `id`; empty when none is.
std::string snapshotHolding(const std::string& topLevel, const std::vector<TimeshiftSnapshot>& snapshots,
                            std::uint64_t id)
{
    for (const TimeshiftSnapshot& snapshot : snapshots) {
        const auto identity = subvolumeAt(topLevel + "/" + timeshiftSnapshotSubvolume(snapshot.name));
        if (identity && identity.value() && identity.value()->id == id)
            return snapshot.name;
    }
    return {};
}

// Where the system that was on @ is now, for a message.
std::string whereFormerSystemIs(const std::string& topLevel, const RestorationIdentities& before)
{
    auto snapshots = listTimeshiftSnapshots();
    if (!snapshots)
        return "where the replaced system is cannot be told (" + snapshots.error() + ")";
    const std::string name = snapshotHolding(topLevel, snapshots.value(), before.formerSystem.id);
    if (name.empty())
        return "no Timeshift snapshot holds the replaced system";
    return "the replaced system is kept as the Timeshift snapshot " + name;
}

std::string describeSystemSubvolume(SystemSubvolumeState state, std::string_view name)
{
    switch (state) {
    case SystemSubvolumeState::Restored:
        return "@ now holds the snapshot " + std::string(name);
    case SystemSubvolumeState::Unchanged:
        return "@ is unchanged; nothing was restored";
    case SystemSubvolumeState::Missing:
        return "@ no longer exists, so the system cannot start from it; do not restart before a snapshot is "
               "restored to @";
    case SystemSubvolumeState::Other:
        return "@ is a subvolume that is neither the former system nor a snapshot of " + std::string(name)
            + "; do not restart before a snapshot is restored to @";
    }
    return {};
}

// What the mounted top level shows after Timeshift ran, for a failure.
std::string stateAfterTimeshift(const SystemLayout& layout, const RestorationIdentities& before,
                                std::string_view name)
{
    const auto topLevel = BtrfsTopLevel::mount(layout.rootDevice, layout.rootFileSystemUuid);
    if (!topLevel)
        return "what Timeshift changed cannot be told: " + topLevel.error();
    const auto now = subvolumeAt(topLevel.value().path() + "/@");
    if (!now)
        return "what Timeshift changed cannot be told: " + now.error();
    const SystemSubvolumeState state = classifySystemSubvolume(before, now.value());
    std::string text = describeSystemSubvolume(state, name);
    if (state != SystemSubvolumeState::Unchanged)
        text += "; " + whereFormerSystemIs(topLevel.value().path(), before);
    return text;
}

Outcome<RestorationIdentities> readIdentities(const SystemLayout& layout, std::string_view name)
{
    const auto topLevel = BtrfsTopLevel::mount(layout.rootDevice, layout.rootFileSystemUuid);
    if (!topLevel)
        return Failure{topLevel.error()};
    const std::string& top = topLevel.value().path();

    RestorationIdentities identities;
    auto snapshot = requireSubvolume(top, timeshiftSnapshotSubvolume(name), "the snapshot's system subvolume");
    if (!snapshot)
        return Failure{snapshot.error()};
    identities.snapshot = snapshot.value();
    auto system = requireSubvolume(top, "@", "the system subvolume");
    if (!system)
        return Failure{system.error()};
    identities.formerSystem = system.value();
    if (const std::string home = homeSubvolume(layout); !home.empty()) {
        auto identity = requireSubvolume(top, home, "the subvolume /home is mounted from");
        if (!identity)
            return Failure{identity.error()};
        identities.home = identity.value();
    }
    return identities;
}

Status runTimeshiftRestore(std::string_view name)
{
    // --scripted also answers Timeshift's confirmation; BTRFS mode needs no
    // target or GRUB device.
    const auto run = runCommand(kTimeshiftProgram,
                                {"--restore", "--btrfs", "--snapshot", std::string(name), "--scripted"},
                                kRestoreDeadline);
    if (!run)
        return Failure{"cannot run Timeshift: " + run.error()};
    if (!run.value().succeeded())
        return Failure{describeCommandFailure("timeshift --restore", run.value())};
    return Done{};
}

// Reinstalls GRUB from the restored @, mounted by its subvolume id.
Status reinstallFromRestoredSystem(const SystemLayout& layout, const SubvolumeIdentity& restored, Firmware firmware)
{
    auto directory = ScopedDirectory::create("/run", "tilanux-recovery-restored.");
    if (!directory)
        return Failure{directory.error()};
    const std::string& root = directory.value().path();
    auto system = ScopedMount::mount(layout.rootDevice, root, "btrfs", 0,
                                     "subvolid=" + std::to_string(restored.id));
    if (!system)
        return Failure{"cannot mount the restored system: " + system.error()};
    // The subvolume id is the restored @ unless @ changed since.
    const auto mounted = subvolumeAt(root);
    if (!mounted)
        return Failure{mounted.error()};
    if (!mounted.value() || !(*mounted.value() == restored))
        return Failure{"the restored system subvolume changed while it was being mounted"};

    MountStack beneath;
    for (const char* mountPoint : {"/dev", "/proc", "/sys"}) {
        auto bound = ScopedMount::bind(mountPoint, root + mountPoint);
        if (!bound)
            return Failure{bound.error()};
        beneath.push(std::move(bound).value());
    }
    if (firmware == Firmware::Uefi) {
        // The EFI system partition the running system uses; a snapshot of @
        // never contains it.
        const MountEntry* esp = visibleMount(layout.mounts, "/boot/efi");
        if (!esp || esp->fileSystemType != "vfat")
            return Failure{"this UEFI system has no FAT EFI system partition mounted at /boot/efi"};
        auto bound = ScopedMount::bind("/boot/efi", root + "/boot/efi");
        if (!bound)
            return Failure{bound.error()};
        beneath.push(std::move(bound).value());
    }
    return reinstallBootloader(root, firmware);
}

} // namespace

SystemSubvolumeState classifySystemSubvolume(const RestorationIdentities& before,
                                             const std::optional<SubvolumeIdentity>& systemNow)
{
    if (!systemNow)
        return SystemSubvolumeState::Missing;
    if (*systemNow == before.formerSystem)
        return SystemSubvolumeState::Unchanged;
    if (systemNow->parentUuid == before.snapshot.uuid && systemNow->id != before.formerSystem.id
        && systemNow->id != before.snapshot.id && systemNow->uuid != before.snapshot.uuid)
        return SystemSubvolumeState::Restored;
    return SystemSubvolumeState::Other;
}

Status checkRestoredBootMenu(const std::string& topLevel, std::string_view fileSystemUuid)
{
    const auto menu = readGrubMenuFile(topLevel, "@", kGrubMenuFile);
    if (!menu)
        return Failure{"its menu cannot be checked: " + menu.error()};
    if (!menu.value())
        return Failure{"the restored system has no " + std::string(kGrubMenuFile)};
    const std::vector<std::string> problems = restoredMenuProblems(*menu.value(), topLevel, fileSystemUuid);
    if (problems.empty())
        return Done{};
    std::string message = "the restored GRUB menu does not start it:";
    for (const std::string& problem : problems)
        message += "\n" + problem;
    return Failure{message};
}

Outcome<RestorationResult> restoreSnapshot(std::string_view name)
{
    if (!isSnapshotName(name))
        return Failure{"'" + singleLine(name) + "' does not name a Timeshift snapshot (YYYY-MM-DD_HH-MM-SS)"};
    const std::string snapshotName(name);

    auto inspected = inspectRestorationLayout();
    if (!inspected)
        return Failure{"cannot inspect the storage layout: " + inspected.error()};
    const SystemLayout& layout = inspected.value();
    if (layout.assessment.support != LayoutSupport::Supported)
        return Failure{"this system cannot be restored: " + layout.assessment.reason};
    const auto firmware = runningFirmware();
    if (!firmware)
        return Failure{firmware.error()};

    const auto before = listTimeshiftSnapshots();
    if (!before)
        return Failure{before.error()};
    if (std::none_of(before.value().begin(), before.value().end(),
                     [&](const TimeshiftSnapshot& snapshot) { return snapshot.name == snapshotName; }))
        return Failure{"Timeshift has no snapshot " + snapshotName + "; \"tilanux-recovery status\" lists them"};

    if (const auto entered = enterPrivateMountNamespace(); !entered)
        return Failure{entered.error()};
    const auto identities = readIdentities(layout, snapshotName);
    if (!identities)
        return Failure{"nothing was restored: " + identities.error()};
    const RestorationIdentities& previous = identities.value();

    // Timeshift mounts the file system itself; no mount of ours is in its way.
    if (const auto restored = runTimeshiftRestore(snapshotName); !restored)
        return Failure{restored.error() + "; " + stateAfterTimeshift(layout, previous, snapshotName)};

    const auto topLevel = BtrfsTopLevel::mount(layout.rootDevice, layout.rootFileSystemUuid);
    if (!topLevel)
        return Failure{"Timeshift reported the restoration done, but it cannot be confirmed: " + topLevel.error()};
    const std::string& top = topLevel.value().path();

    const auto systemNow = subvolumeAt(top + "/@");
    if (!systemNow)
        return Failure{"Timeshift reported the restoration done, but it cannot be confirmed: " + systemNow.error()};
    const SystemSubvolumeState state = classifySystemSubvolume(previous, systemNow.value());
    if (state != SystemSubvolumeState::Restored)
        return Failure{"Timeshift reported the restoration done, but " + describeSystemSubvolume(state, snapshotName)
                       + (state == SystemSubvolumeState::Unchanged ? std::string()
                                                                    : "; " + whereFormerSystemIs(top, previous))};
    const SubvolumeIdentity& restored = *systemNow.value();

    const auto after = listTimeshiftSnapshots();
    if (!after)
        return Failure{"@ now holds the snapshot " + snapshotName + ", but the snapshots cannot be listed: "
                       + after.error() + "; the boot loader was not reinstalled, so do not restart before it is"};
    RestorationResult result;
    result.replacedSnapshot = snapshotHolding(top, after.value(), previous.formerSystem.id);
    const std::string kept = result.replacedSnapshot.empty()
        ? std::string("no Timeshift snapshot holds the replaced system")
        : "the replaced system is kept as the Timeshift snapshot " + result.replacedSnapshot;

    if (previous.home) {
        const std::string home = homeSubvolume(layout);
        const auto homeNow = subvolumeAt(top + "/" + home);
        if (!homeNow || !homeNow.value() || !(*homeNow.value() == *previous.home))
            return Failure{"@ now holds the snapshot " + snapshotName + " and " + kept + ", but the subvolume /home "
                           "is mounted from (" + home + ") is no longer the one it was"
                           + (homeNow ? std::string() : " (" + homeNow.error() + ")")
                           + "; the boot loader was not reinstalled"};
    }

    if (const auto reinstalled = reinstallFromRestoredSystem(layout, restored, firmware.value()); !reinstalled)
        return Failure{"@ now holds the snapshot " + snapshotName + " and " + kept
                       + ", but GRUB could not be reinstalled from it: " + reinstalled.error()
                       + "; the boot loader may not start the restored system, so do not restart before it is "
                         "reinstalled"};

    if (const auto menu = checkRestoredBootMenu(top, layout.rootFileSystemUuid); !menu)
        return Failure{"@ now holds the snapshot " + snapshotName + " and " + kept + ", and GRUB was reinstalled, but "
                       + menu.error()};

    result.notes = checkSnapshotMenu(top, "@", after.value(), layout.rootFileSystemUuid);
    return result;
}

} // namespace tilanux::recovery
