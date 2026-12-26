// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// What a restoration concludes about @ from subvolume identities after
// Timeshift ran, whatever Timeshift's exit status said.
#include "Restoration.h"

#include <gtest/gtest.h>

#include <optional>

using namespace tilanux::recovery;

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
