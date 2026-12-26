// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The status file read back: every record the component writes, the
// unknown state of an unreadable configuration among them, parses to the
// record it was written from, and anything else is refused.
#include "RecoveryStatus.h"

#include "base/File.h"

#include <gtest/gtest.h>

#include <chrono>
#include <fstream>
#include <string>
#include <vector>

using namespace tilanux::recovery;

namespace {

// 2026-12-26T12:00:00Z.
const std::chrono::system_clock::time_point kTime{std::chrono::seconds(1798286400)};

TimeshiftSnapshot automaticSnapshot()
{
    TimeshiftSnapshot snapshot;
    snapshot.name = "2026-12-26_12-00-00";
    snapshot.kind = SnapshotKind::Automatic;
    snapshot.dpkgStatusDigest = std::string(64, 'a');
    snapshot.description = automaticSnapshotDescription(snapshot.dpkgStatusDigest);
    return snapshot;
}

TimeshiftSnapshot manualSnapshot()
{
    TimeshiftSnapshot snapshot;
    snapshot.name = "2026-12-20_09-30-00";
    snapshot.kind = SnapshotKind::Manual;
    snapshot.description = "before the driver change";
    return snapshot;
}

std::string withTimestamp(const std::string& timestamp)
{
    return R"({"state":"enabled","decision":"refused","reason":"r","timestamp":")" + timestamp + "\"}";
}

} // namespace

TEST(RecoveryStatusFile, EveryRecordRoundTrips)
{
    RecoveryStatusRecord refused;
    refused.state = ProtectionState::Enabled;
    refused.decision = kRefusedDecision;
    refused.reason = "The root file system has 1.0 GiB (1073741824 bytes) free.";
    refused.time = kTime;

    RecoveryStatusRecord snapshot = refused;
    snapshot.decision = "snapshot";
    snapshot.reason = "Took the automatic snapshot 2026-12-26_12-00-00 before this package change.";
    snapshot.snapshots = std::vector<TimeshiftSnapshot>{manualSnapshot(), automaticSnapshot()};

    RecoveryStatusRecord none = refused;
    none.decision = "already-captured";
    none.snapshots = std::vector<TimeshiftSnapshot>{};

    RecoveryStatusRecord disabled;
    disabled.state = ProtectionState::Disabled;
    disabled.decision = "disabled";
    disabled.reason = "Disabled by the administrator.";
    disabled.time = kTime;

    for (const RecoveryStatusRecord& record : {refused, snapshot, none, disabled}) {
        const auto parsed = parseRecoveryStatus(serializeRecoveryStatus(record));
        ASSERT_TRUE(parsed.ok()) << parsed.error() << "\n" << serializeRecoveryStatus(record);
        EXPECT_EQ(parsed.value(), record) << serializeRecoveryStatus(record);
    }
}

TEST(RecoveryStatusFile, AnUnreadableConfigurationIsRecordedAsUnknown)
{
    RecoveryStatusRecord record;
    record.state = std::nullopt;
    record.decision = kRefusedDecision;
    record.reason = "The recovery configuration cannot be read (/etc/tilanux/recovery.conf: line 3 is not key=value).";
    record.time = kTime;

    const std::string text = serializeRecoveryStatus(record);
    EXPECT_NE(text.find(R"("state":"unknown")"), std::string::npos) << text;
    const auto parsed = parseRecoveryStatus(text);
    ASSERT_TRUE(parsed.ok()) << parsed.error();
    EXPECT_EQ(parsed.value(), record);
    EXPECT_FALSE(parsed.value().state.has_value());
}

TEST(RecoveryStatusFile, RejectsWhatTheComponentDoesNotWrite)
{
    const std::string valid = withTimestamp("2026-12-26T12:00:00Z");
    ASSERT_TRUE(parseRecoveryStatus(valid).ok());

    for (const std::string& text : {
             std::string(""),
             std::string("[]"),
             std::string(R"({"state":"enabled","decision":"refused","reason":"r"})"),
             std::string(R"({"state":"maybe","decision":"refused","reason":"r","timestamp":"2026-12-26T12:00:00Z"})"),
             std::string(R"({"state":"enabled","decision":"Refused!","reason":"r","timestamp":"2026-12-26T12:00:00Z"})"),
             std::string(R"({"state":"enabled","decision":"refused","reason":3,"timestamp":"2026-12-26T12:00:00Z"})"),
             std::string(R"({"state":"enabled","decision":"refused","reason":"a\nb","timestamp":"2026-12-26T12:00:00Z"})"),
             std::string(R"({"state":"enabled","decision":"refused","reason":"r","timestamp":"2026-12-26T12:00:00Z","extra":1})"),
             std::string(R"({"state":"enabled","state":"disabled","decision":"refused","reason":"r","timestamp":"2026-12-26T12:00:00Z"})"),
             withTimestamp("2026-12-26 12:00:00"),
             withTimestamp("2026-02-30T12:00:00Z"),
             withTimestamp("2026-12-26T24:00:00Z"),
             withTimestamp("2026-12-26T12:00:00+01:00"),
             // An automatic kind the description does not carry the marker of.
             std::string(R"({"state":"enabled","decision":"snapshot","reason":"r","timestamp":"2026-12-26T12:00:00Z",)"
                         R"("snapshots":[{"name":"2026-12-26_12-00-00","kind":"automatic","description":"mine"}]})"),
             std::string(R"({"state":"enabled","decision":"snapshot","reason":"r","timestamp":"2026-12-26T12:00:00Z",)"
                         R"("snapshots":[{"name":"../etc","kind":"manual","description":"mine"}]})"),
         })
        EXPECT_FALSE(parseRecoveryStatus(text).ok()) << text;

    EXPECT_FALSE(parseRecoveryStatus(std::string(kMaximumRecoveryStatusBytes + 1, ' ')).ok());
}

TEST(RecoveryStatusFile, ReadsTheWrittenFileAndNothingElse)
{
    tilanux::base::file::TemporaryDirectory directory("/tmp", "tilanux-recovery-status-test");
    ASSERT_TRUE(directory.isValid());
    const std::string path = directory.path() + "/tilanux-recovery/status.json";

    // No file: nothing recorded in this boot.
    const auto absent = readRecoveryStatus(path);
    ASSERT_TRUE(absent.ok()) << absent.error();
    EXPECT_FALSE(absent.value().has_value());

    RecoveryStatusRecord record;
    record.state = ProtectionState::Enabled;
    record.decision = kUnprotectedDecision;
    record.reason = "This package change proceeded without a snapshot.";
    record.time = kTime;
    ASSERT_TRUE(writeRecoveryStatus(record, path).ok());
    const auto written = readRecoveryStatus(path);
    ASSERT_TRUE(written.ok()) << written.error();
    ASSERT_TRUE(written.value().has_value());
    EXPECT_EQ(*written.value(), record);

    // Larger than any record: refused before it is parsed.
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << std::string(kMaximumRecoveryStatusBytes + 1, ' ');
    }
    EXPECT_FALSE(readRecoveryStatus(path).ok());

    // Not a regular file.
    EXPECT_FALSE(readRecoveryStatus(directory.path()).ok());
}
