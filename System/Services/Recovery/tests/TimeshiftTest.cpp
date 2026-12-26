// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The Timeshift snapshot list reader, the automatic snapshot marker and the
// Timeshift configuration tilanux-recovery writes. The list texts are laid
// out the way Timeshift 24.06 prints them (AppConsole.vala, print_grid):
// every column left-aligned, padded to its widest cell, followed by two
// spaces, and a 78-dash rule under the header.
#include "Timeshift.h"

#include "base/JSON.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <utility>
#include <vector>

using namespace tilanux::recovery;

namespace {

using Row = std::array<std::string, 5>;

constexpr char kDeviceReport[] = "Device : /dev/vda2\n"
                                 "UUID   : 0f6a8f2e-3c1d-4b7a-9e55-2d4c6b8a1f00\n"
                                 "Path   : /run/timeshift/4242/backup\n"
                                 "Mode   : BTRFS\n"
                                 "Status : OK\n"
                                 "3 snapshots, 18.2 GB free\n"
                                 "\n";

std::string timeshiftGrid(const std::vector<Row>& rows)
{
    std::vector<Row> grid;
    grid.push_back(Row{"Num", "", "Name", "Tags", "Description"});
    grid.insert(grid.end(), rows.begin(), rows.end());
    std::array<size_t, 5> widths{};
    for (const Row& row : grid) {
        for (size_t column = 0; column < row.size(); ++column)
            widths[column] = std::max(widths[column], row[column].size());
    }
    std::string text;
    for (size_t index = 0; index < grid.size(); ++index) {
        for (size_t column = 0; column < grid[index].size(); ++column) {
            text += grid[index][column];
            text += std::string(widths[column] - grid[index][column].size() + 2, ' ');
        }
        text += "\n";
        if (index == 0)
            text += std::string(78, '-') + "\n";
    }
    return text + "\n";
}

const std::string kDigest = "3f7b1c0d9e2a4b6c8d0e1f2a3b4c5d6e7f8091a2b3c4d5e6f708192a3b4c5d6e";

} // namespace

TEST(TimeshiftList, ParsesSnapshotsAndTheirKinds)
{
    const std::string output = std::string(kDeviceReport)
        + timeshiftGrid({
            {"0", ">", "2026-12-20_09-00-00", "O", "before trying a new kernel"},
            {"1", ">", "2026-12-26_11-00-00", "O", automaticSnapshotDescription(kDigest)},
            {"2", ">", "2026-12-26_12-00-00", "O B", ""},
        });
    const auto parsed = parseTimeshiftList(output, 0);
    ASSERT_TRUE(parsed.ok()) << parsed.error();
    const auto& snapshots = parsed.value();
    ASSERT_EQ(snapshots.size(), 3u);

    EXPECT_EQ(snapshots[0].name, "2026-12-20_09-00-00");
    EXPECT_EQ(snapshots[0].kind, SnapshotKind::Manual);
    EXPECT_EQ(snapshots[0].description, "before trying a new kernel");
    EXPECT_EQ(snapshots[0].tags, std::vector<std::string>{"O"});

    EXPECT_EQ(snapshots[1].kind, SnapshotKind::Automatic);
    EXPECT_EQ(snapshots[1].dpkgStatusDigest, kDigest);

    EXPECT_EQ(snapshots[2].kind, SnapshotKind::Manual);
    EXPECT_EQ(snapshots[2].description, "");
    EXPECT_EQ(snapshots[2].tags, (std::vector<std::string>{"O", "B"}));
}

TEST(TimeshiftList, NoSnapshotsIsAnEmptyList)
{
    // Timeshift exits 1 when it has no snapshot to list.
    const auto parsed = parseTimeshiftList(std::string(kDeviceReport) + "No snapshots found\n", 1);
    ASSERT_TRUE(parsed.ok()) << parsed.error();
    EXPECT_TRUE(parsed.value().empty());
}

TEST(TimeshiftList, FailuresAreNeverAnEmptyList)
{
    const std::string table = timeshiftGrid({{"0", ">", "2026-12-20_09-00-00", "O", "manual"}});
    std::string rsync = kDeviceReport;
    rsync.replace(rsync.find("BTRFS"), 5, "RSYNC");
    const std::pair<std::string, int> cases[] = {
        {std::string(kDeviceReport), 1},                                   // failed, and not for lack of snapshots
        {std::string(kDeviceReport) + "No snapshots found\n", 2},          // another exit status
        {std::string(kDeviceReport) + table, 1},                           // a table, yet a failure status
        {rsync + table, 0},                                                // RSYNC mode
        {rsync + "No snapshots found\n", 1},                               // RSYNC mode, empty
        {"Device : Not Selected\n\n" + table, 0},                          // no device and mode
        {std::string(kDeviceReport), 0},                                   // no table
    };
    for (const auto& [output, exitCode] : cases)
        EXPECT_FALSE(parseTimeshiftList(output, exitCode).ok()) << exitCode << "\n" << output;
}

TEST(TimeshiftList, MalformedRowsAreFailures)
{
    const Row rows[] = {
        Row{"0", ">", "not-a-snapshot", "O", ""},      // not a snapshot name
        Row{"1", ">", "2026-12-20_09-00-00", "O", ""},  // numbered out of order
        Row{"0", "", "2026-12-20_09-00-00", "O", ""},   // no row marker
        Row{"0", ">", "2026-12-20_09-00-00", "O1", ""}, // a tag that is not letters
    };
    for (const Row& row : rows)
        EXPECT_FALSE(parseTimeshiftList(std::string(kDeviceReport) + timeshiftGrid({row}), 0).ok()) << row[2];

    // A description spanning two lines leaves a line that is no row.
    std::string table = timeshiftGrid({{"0", ">", "2026-12-20_09-00-00", "O", "first"}});
    table.insert(table.size() - 1, "second line of the description\n");
    EXPECT_FALSE(parseTimeshiftList(std::string(kDeviceReport) + table, 0).ok());
}

TEST(TimeshiftMarker, OnlyTheExactMarkerIsAutomatic)
{
    EXPECT_EQ(automaticSnapshotDigest(automaticSnapshotDescription(kDigest)), kDigest);
    std::string upper = kDigest;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return char(std::toupper(c)); });
    for (const std::string& description : {
             std::string("tilanux-auto"),
             "tilanux-auto dpkg-status-sha256=" + kDigest.substr(1),
             "tilanux-auto dpkg-status-sha256=" + kDigest + " extra",
             "tilanux-auto dpkg-status-sha256=" + upper,
             " tilanux-auto dpkg-status-sha256=" + kDigest,
             "my tilanux-auto dpkg-status-sha256=" + kDigest,
         })
        EXPECT_TRUE(automaticSnapshotDigest(description).empty()) << description;
}

TEST(TimeshiftConfiguration, BtrfsModeWithoutSchedulesOrHome)
{
    namespace json = tilanux::base::json;
    const std::string uuid = "0f6a8f2e-3c1d-4b7a-9e55-2d4c6b8a1f00";
    const auto parsed = json::Value::parse(timeshiftConfiguration(uuid));
    ASSERT_TRUE(parsed.has_value());
    const json::Value& configuration = *parsed;
    EXPECT_EQ(configuration["backup_device_uuid"].toString(), uuid);
    EXPECT_EQ(configuration["btrfs_mode"].toString(), "true");
    EXPECT_EQ(configuration["do_first_run"].toString(), "false");
    EXPECT_EQ(configuration["include_btrfs_home_for_backup"].toString(), "false");
    EXPECT_EQ(configuration["include_btrfs_home_for_restore"].toString(), "false");
    for (const char* schedule :
         {"schedule_monthly", "schedule_weekly", "schedule_daily", "schedule_hourly", "schedule_boot"})
        EXPECT_EQ(configuration[schedule].toString(), "false") << schedule;
}

TEST(TimeshiftConfiguration, RejectsAnythingButAFileSystemUuid)
{
    EXPECT_TRUE(isFilesystemUuid("0f6a8f2e-3c1d-4b7a-9e55-2d4c6b8a1f00"));
    for (const char* uuid : {"", "0F6A8F2E-3C1D-4B7A-9E55-2D4C6B8A1F00", "0f6a8f2e3c1d4b7a9e552d4c6b8a1f00",
                             "0f6a8f2e-3c1d-4b7a-9e55-2d4c6b8a1f0", "\"; rm -rf /; \""})
        EXPECT_FALSE(writeTimeshiftConfiguration(uuid, "/nonexistent/timeshift.json").ok()) << uuid;
}
