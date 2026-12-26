// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The free-space rule the transaction hook applies before a snapshot, at
// and around its threshold, and the measurement it applies it to.
#include "RootFreeSpace.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <linux/magic.h>
#include <string>
#include <sys/vfs.h>

using namespace tilanux::recovery;

namespace {

constexpr std::uint64_t kGiB = 1024ULL * 1024 * 1024;
constexpr std::uint64_t kMax = std::numeric_limits<std::uint64_t>::max();

} // namespace

TEST(RootFreeSpace, TheThresholdItselfIsEnoughAndOneByteLessIsNot)
{
    const std::uint64_t threshold = 4 * kGiB;
    EXPECT_EQ(assessFreeSpace(threshold, threshold).verdict, FreeSpace::Sufficient);
    EXPECT_EQ(assessFreeSpace(threshold + 1, threshold).verdict, FreeSpace::Sufficient);
    EXPECT_EQ(assessFreeSpace(threshold - 1, threshold).verdict, FreeSpace::BelowThreshold);
    EXPECT_EQ(assessFreeSpace(0, threshold).verdict, FreeSpace::BelowThreshold);
}

TEST(RootFreeSpace, TheBoundsOfTheRangeDecideLikeAnyOtherValue)
{
    // A threshold of 0 is always met; the largest one only by the largest space.
    EXPECT_EQ(assessFreeSpace(0, 0).verdict, FreeSpace::Sufficient);
    EXPECT_EQ(assessFreeSpace(kMax, kMax).verdict, FreeSpace::Sufficient);
    EXPECT_EQ(assessFreeSpace(kMax - 1, kMax).verdict, FreeSpace::BelowThreshold);
    EXPECT_EQ(assessFreeSpace(kMax, 0).verdict, FreeSpace::Sufficient);
    EXPECT_EQ(assessFreeSpace(0, 1).verdict, FreeSpace::BelowThreshold);

    for (const std::uint64_t threshold : {std::uint64_t{1}, kGiB, 4 * kGiB, kMax / 2, kMax}) {
        for (const std::uint64_t below : {std::uint64_t{1}, std::uint64_t{4096}, kGiB}) {
            if (below <= threshold)
                EXPECT_EQ(assessFreeSpace(threshold - below, threshold).verdict, FreeSpace::BelowThreshold)
                    << threshold << " - " << below;
        }
        for (const std::uint64_t above : {std::uint64_t{0}, std::uint64_t{1}, kGiB}) {
            if (above <= kMax - threshold)
                EXPECT_EQ(assessFreeSpace(threshold + above, threshold).verdict, FreeSpace::Sufficient)
                    << threshold << " + " << above;
        }
    }
}

TEST(RootFreeSpace, TheReasonNamesTheMeasurementAndTheThreshold)
{
    const FreeSpaceAssessment low = assessFreeSpace(4 * kGiB - 1, 4 * kGiB);
    EXPECT_NE(low.reason.find("3.9 GiB (4294967295 bytes) free"), std::string::npos) << low.reason;
    EXPECT_NE(low.reason.find("4.0 GiB (4294967296 bytes)"), std::string::npos) << low.reason;
    EXPECT_NE(low.reason.find("min_free_bytes"), std::string::npos) << low.reason;

    const FreeSpaceAssessment enough = assessFreeSpace(5 * kGiB, 4 * kGiB);
    EXPECT_NE(enough.reason.find("5.0 GiB (5368709120 bytes) free"), std::string::npos) << enough.reason;
}

TEST(RootFreeSpace, DescribesBytesRoundedDown)
{
    EXPECT_EQ(describeBytes(0), "0.0 MiB (0 bytes)");
    EXPECT_EQ(describeBytes(1536ULL * 1024), "1.5 MiB (1572864 bytes)");
    EXPECT_EQ(describeBytes(kGiB - 1), "1023.9 MiB (1073741823 bytes)");
    EXPECT_EQ(describeBytes(kGiB), "1.0 GiB (1073741824 bytes)");
    EXPECT_EQ(describeBytes(kMax), "17179869183.9 GiB (18446744073709551615 bytes)");
}

TEST(RootFreeSpace, MeasuresOnlyABtrfsRoot)
{
    struct statfs info{};
    ASSERT_EQ(::statfs("/", &info), 0);
    const auto measured = rootFileSystemAvailableBytes();
    if (static_cast<unsigned long>(info.f_type) == BTRFS_SUPER_MAGIC)
        EXPECT_TRUE(measured.ok()) << measured.error();
    else
        EXPECT_FALSE(measured.ok());
}
