// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The recovery configuration's text form and its file, and the status file's
// JSON. They run unprivileged against a private temporary directory.
#include "RecoveryConfiguration.h"
#include "RecoveryStatus.h"

#include "base/JSON.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/stat.h>

using namespace tilanux::recovery;

namespace {

constexpr char kEnabledText[] = "# a comment\n"
                                "enabled=true\n"
                                "state=enabled\n"
                                "reason=The root file system is the Btrfs subvolume @, and /home is outside it.\n"
                                "\n"
                                "min_free_bytes=4294967296\n"
                                "keep_automatic=3\n";

class TemporaryDirectory
{
public:
    TemporaryDirectory()
    {
        char pattern[] = "/tmp/tilanux-recovery-test-XXXXXX";
        if (const char* made = ::mkdtemp(pattern))
            m_path = made;
    }
    ~TemporaryDirectory()
    {
        std::error_code error;
        if (!m_path.empty())
            std::filesystem::remove_all(m_path, error);
    }
    const std::string& path() const { return m_path; }

private:
    std::string m_path;
};

mode_t fileMode(const std::string& path)
{
    struct stat st{};
    return ::stat(path.c_str(), &st) == 0 ? st.st_mode & 07777 : 0;
}

} // namespace

TEST(RecoveryConfiguration, ParsesEveryKey)
{
    const auto parsed = parseRecoveryConfiguration(kEnabledText);
    ASSERT_TRUE(parsed.ok()) << parsed.error();
    EXPECT_EQ(parsed.value().state, ProtectionState::Enabled);
    EXPECT_TRUE(parsed.value().enabled());
    EXPECT_EQ(parsed.value().reason, "The root file system is the Btrfs subvolume @, and /home is outside it.");
    EXPECT_EQ(parsed.value().minFreeBytes, 4294967296ULL);
    EXPECT_EQ(parsed.value().keepAutomatic, 3);
}

TEST(RecoveryConfiguration, SerializationRoundTrips)
{
    for (const ProtectionState state :
         {ProtectionState::Enabled, ProtectionState::Unavailable, ProtectionState::Disabled}) {
        RecoveryConfiguration configuration;
        configuration.state = state;
        configuration.reason = "/home is part of @, so restoring a snapshot would also roll back the home directories.";
        configuration.minFreeBytes = 123456789;
        configuration.keepAutomatic = 3;
        const auto parsed = parseRecoveryConfiguration(serializeRecoveryConfiguration(configuration));
        ASSERT_TRUE(parsed.ok()) << parsed.error();
        EXPECT_EQ(parsed.value(), configuration);
    }
}

TEST(RecoveryConfiguration, RejectsMalformedText)
{
    const std::string valid = kEnabledText;
    const auto replaced = [&valid](const std::string& from, const std::string& to) {
        std::string text = valid;
        text.replace(text.find(from), from.size(), to);
        return text;
    };
    // Each case breaks one rule; none may parse.
    const std::string cases[] = {
        replaced("keep_automatic=3\n", ""),                         // a key is missing
        valid + "state=disabled\n",                                 // a key is set twice
        valid + "schedule=hourly\n",                                // an unknown key
        valid + "not a key value line\n",                           // not key=value
        replaced("state=enabled", "state=on"),                      // an unknown state
        replaced("enabled=true", "enabled=false"),                  // enabled contradicts state
        replaced("enabled=true", "enabled=yes"),                    // not a boolean
        replaced("min_free_bytes=4294967296", "min_free_bytes=-1"), // a negative size
        replaced("min_free_bytes=4294967296", "min_free_bytes=4G"), // not a number
        replaced("min_free_bytes=4294967296", "min_free_bytes=99999999999999999999999"), // overflow
        replaced("keep_automatic=3", "keep_automatic=0"),           // nothing kept
        replaced("keep_automatic=3", "keep_automatic=101"),         // beyond the bound
        replaced("reason=The", "reason=" + std::string(600, 'x')),  // an unbounded reason
    };
    for (const std::string& text : cases)
        EXPECT_FALSE(parseRecoveryConfiguration(text).ok()) << text;
}

TEST(RecoveryConfiguration, AbsentFileIsDisabled)
{
    TemporaryDirectory directory;
    ASSERT_FALSE(directory.path().empty());
    const auto read = readRecoveryConfiguration(directory.path() + "/recovery.conf");
    ASSERT_TRUE(read.ok()) << read.error();
    EXPECT_EQ(read.value().state, ProtectionState::Disabled);
    EXPECT_FALSE(read.value().enabled());
    EXPECT_EQ(read.value().keepAutomatic, 3);
}

TEST(RecoveryConfiguration, UnreadableContentIsAFailure)
{
    TemporaryDirectory directory;
    ASSERT_FALSE(directory.path().empty());
    const std::string path = directory.path() + "/recovery.conf";
    std::ofstream(path) << "enabled=maybe\n";
    EXPECT_FALSE(readRecoveryConfiguration(path).ok());
}

TEST(RecoveryConfiguration, WritesAWorldReadableFileThatReadsBack)
{
    TemporaryDirectory directory;
    ASSERT_FALSE(directory.path().empty());
    // The parent directory does not exist yet and is created.
    const std::string path = directory.path() + "/tilanux/recovery.conf";
    RecoveryConfiguration configuration;
    configuration.state = ProtectionState::Unavailable;
    configuration.reason = "The root file system is ext4, not Btrfs.";
    const auto written = writeRecoveryConfiguration(configuration, path);
    ASSERT_TRUE(written.ok()) << written.error();
    EXPECT_EQ(fileMode(path), 0644u);
    EXPECT_EQ(fileMode(directory.path() + "/tilanux"), 0755u);
    const auto read = readRecoveryConfiguration(path);
    ASSERT_TRUE(read.ok()) << read.error();
    EXPECT_EQ(read.value(), configuration);
}

TEST(RecoveryConfiguration, SingleLineDropsControlCharactersAndBoundsLength)
{
    EXPECT_EQ(singleLine("one\nline\twith\x7f controls"), "onelinewith controls");
    // A two-byte character straddling the 512-byte bound is dropped whole,
    // never cut in half.
    EXPECT_EQ(singleLine(std::string(511, 'a') + "\xc3\xa9" + std::string(50, 'b')), std::string(511, 'a'));
    EXPECT_EQ(singleLine(std::string(600, 'a')), std::string(512, 'a'));
}

TEST(RecoveryStatus, SerializesValidJsonWithAndWithoutSnapshots)
{
    namespace json = tilanux::base::json;
    RecoveryStatusRecord record;
    record.state = ProtectionState::Enabled;
    record.decision = "enabled";
    record.reason = "quoted \"reason\" with a \xff byte";
    record.time = std::chrono::system_clock::time_point(std::chrono::seconds(1798286400));

    auto parsed = json::Value::parse(serializeRecoveryStatus(record));
    ASSERT_TRUE(parsed.has_value());
    EXPECT_EQ((*parsed)["state"].toString(), "enabled");
    EXPECT_EQ((*parsed)["decision"].toString(), "enabled");
    EXPECT_EQ((*parsed)["timestamp"].toString(), "2026-12-26T12:00:00Z");
    EXPECT_EQ((*parsed)["reason"].toString(), "quoted \"reason\" with a \xef\xbf\xbd byte");
    EXPECT_FALSE(parsed->contains("snapshots"));

    TimeshiftSnapshot snapshot;
    snapshot.name = "2026-12-26_12-00-00";
    snapshot.kind = SnapshotKind::Automatic;
    snapshot.description = automaticSnapshotDescription(std::string(64, 'a'));
    record.snapshots = std::vector<TimeshiftSnapshot>{snapshot};
    parsed = json::Value::parse(serializeRecoveryStatus(record));
    ASSERT_TRUE(parsed.has_value());
    ASSERT_EQ((*parsed)["snapshots"].size(), 1u);
    EXPECT_EQ((*parsed)["snapshots"][size_t{0}]["name"].toString(), "2026-12-26_12-00-00");
    EXPECT_EQ((*parsed)["snapshots"][size_t{0}]["kind"].toString(), "automatic");
}

TEST(RecoveryStatus, WritesAWorldReadableFile)
{
    TemporaryDirectory directory;
    ASSERT_FALSE(directory.path().empty());
    const std::string path = directory.path() + "/tilanux-recovery/status.json";
    RecoveryStatusRecord record;
    record.decision = "disabled";
    const auto written = writeRecoveryStatus(record, path);
    ASSERT_TRUE(written.ok()) << written.error();
    EXPECT_EQ(fileMode(path), 0644u);
    EXPECT_EQ(fileMode(directory.path() + "/tilanux-recovery"), 0755u);
}
