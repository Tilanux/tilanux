// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The client's reader of recovery protection's status file: a refusal is
// taken from a well-formed record only, from a file only tilanux-recovery's
// user could have written, and is attributed to a transaction only when
// PackageKit reported the hook's failure and the record is not older.

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#include "base/File.h"
#include "tilanux/packagekit/RecoveryRefusal.h"

using namespace tilanux;
using namespace tilanux::packagekit;

namespace {

constexpr char kReason[] = "Recovery protection stopped this package change before any package changed. The root "
                           "file system has 1.0 GiB (1073741824 bytes) free.";
// 2026-12-26T12:00:00Z.
const std::chrono::system_clock::time_point kTime{std::chrono::seconds(1798286400)};

std::string record(const std::string& decision, const std::string& reason = kReason,
                   const std::string& timestamp = "2026-12-26T12:00:00Z", const std::string& state = "enabled")
{
    return R"({"state":")" + state + R"(","decision":")" + decision + R"(","reason":")" + reason
        + R"(","timestamp":")" + timestamp + "\"}\n";
}

class RecoveryStatusFileTest : public testing::Test
{
protected:
    void SetUp() override { ASSERT_TRUE(m_directory.isValid()); }

    // The file as tilanux-recovery leaves it: 0644, owned by its writer.
    RecoveryStatusFile write(const std::string& text, mode_t mode = 0644)
    {
        const std::string path = m_directory.path() + "/status.json";
        std::filesystem::remove(path);
        {
            std::ofstream out(path, std::ios::binary);
            out << text;
        }
        EXPECT_EQ(::chmod(path.c_str(), mode), 0);
        return {path, ::geteuid()};
    }

    base::file::TemporaryDirectory m_directory{"/tmp", "tilanux-recovery-refusal-test"};
};

} // namespace

TEST(RecoveryRefusal, ReadsARefusalRecord)
{
    const auto refusal = parseRecoveryRefusal(record("refused"));
    ASSERT_TRUE(refusal.has_value());
    EXPECT_EQ(refusal->reason, kReason);
    EXPECT_EQ(refusal->time, kTime);

    // A configuration that could not be read is recorded as unknown.
    EXPECT_TRUE(parseRecoveryRefusal(record("refused", kReason, "2026-12-26T12:00:00Z", "unknown")).has_value());
    // Snapshots may follow; the refusal does not depend on them.
    EXPECT_TRUE(parseRecoveryRefusal(R"({"state":"enabled","decision":"refused","reason":"r",)"
                                     R"("timestamp":"2026-12-26T12:00:00Z","snapshots":[]})")
                    .has_value());
}

TEST(RecoveryRefusal, OtherDecisionsAreNoRefusal)
{
    for (const char* decision : {"snapshot", "unprotected", "already-captured", "enabled", "disabled"})
        EXPECT_FALSE(parseRecoveryRefusal(record(decision)).has_value()) << decision;
}

TEST(RecoveryRefusal, RejectsMalformedRecords)
{
    for (const std::string& text : {
             std::string(),
             std::string("refused"),
             std::string(R"(["refused"])"),
             std::string(R"({"state":"enabled","decision":"refused","reason":"r"})"),
             std::string(R"({"state":"enabled","decision":"refused","reason":"r","timestamp":"2026-12-26T12:00:00Z",)"
                         R"("note":"x"})"),
             std::string(R"({"state":"enabled","decision":"refused","decision":"refused","reason":"r",)"
                         R"("timestamp":"2026-12-26T12:00:00Z"})"),
             std::string(R"({"state":"enabled","decision":"refused","reason":"r","timestamp":"2026-12-26T12:00:00Z",)"
                         R"("snapshots":{}})"),
             std::string(R"({"state":"enabled","decision":"refused","reason":7,"timestamp":"2026-12-26T12:00:00Z"})"),
             record("refused", kReason, "2026-12-26T12:00:00Z", "maybe"),
             record("Refused"),
             record("refused", ""),
             record("refused", "line one\\nline two"),
             record("refused", kReason, "2026-12-26 12:00:00"),
             record("refused", kReason, "2026-13-01T12:00:00Z"),
             record("refused", kReason, "2026-12-26T12:00:60Z"),
             record("refused", std::string(4097, 'a')),
         })
        EXPECT_FALSE(parseRecoveryRefusal(text).has_value()) << text;
}

TEST(RecoveryRefusal, RejectsOversizedText)
{
    std::string text = record("refused");
    text.append(kMaximumRecoveryStatusBytes + 1 - text.size(), ' ');
    EXPECT_FALSE(parseRecoveryRefusal(text).has_value());
}

TEST_F(RecoveryStatusFileTest, ReadsTheRecordTheRecoveryUserWrote)
{
    const RecoveryStatusFile file = write(record("refused"));
    const auto refusal = file.readRefusal();
    ASSERT_TRUE(refusal.has_value());
    EXPECT_EQ(refusal->reason, kReason);
}

TEST_F(RecoveryStatusFileTest, RejectsAnythingElse)
{
    EXPECT_FALSE((RecoveryStatusFile{m_directory.path() + "/absent.json", ::geteuid()}.readRefusal().has_value()));

    // Malformed, or oversized even with a valid record at its start.
    EXPECT_FALSE(write("{\"state\":").readRefusal().has_value());
    std::string oversized = record("refused");
    oversized.append(kMaximumRecoveryStatusBytes + 1 - oversized.size(), ' ');
    EXPECT_FALSE(write(oversized).readRefusal().has_value());

    // Writable by others than its owner, or owned by another user.
    EXPECT_FALSE(write(record("refused"), 0664).readRefusal().has_value());
    EXPECT_FALSE(write(record("refused"), 0646).readRefusal().has_value());
    RecoveryStatusFile foreign = write(record("refused"));
    foreign.owner = ::geteuid() + 1;
    EXPECT_FALSE(foreign.readRefusal().has_value());

    // A symbolic link to a valid record, and a directory.
    const RecoveryStatusFile target = write(record("refused"));
    const std::string link = m_directory.path() + "/link.json";
    ASSERT_EQ(::symlink(target.path.c_str(), link.c_str()), 0);
    EXPECT_FALSE((RecoveryStatusFile{link, ::geteuid()}.readRefusal().has_value()));
    EXPECT_FALSE((RecoveryStatusFile{m_directory.path(), ::geteuid()}.readRefusal().has_value()));
}

TEST_F(RecoveryStatusFileTest, AttributesOnlyAHookFailureNoOlderThanTheTransaction)
{
    const RecoveryStatusFile file = write(record("refused"));

    // Started in the second the refusal was recorded, or before it.
    EXPECT_EQ(file.refusalOf(kErrorTransactionError, kTime + std::chrono::milliseconds(900)), kReason);
    EXPECT_EQ(file.refusalOf(kErrorTransactionError, kTime - std::chrono::minutes(5)), kReason);
    // Started after it: the refusal was another transaction's.
    EXPECT_FALSE(file.refusalOf(kErrorTransactionError, kTime + std::chrono::seconds(1)).has_value());
    // PackageKit reported something other than the hook's failure.
    for (const uint32_t code : {0u, 10u, 48u, 49u})
        EXPECT_FALSE(file.refusalOf(code, kTime).has_value()) << code;

    // A record that is not a refusal explains nothing.
    EXPECT_FALSE(write(record("snapshot")).refusalOf(kErrorTransactionError, kTime).has_value());
}
