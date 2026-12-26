// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "Timeshift.h"

#include "AtomicFile.h"
#include "CommandRunner.h"
#include "RecoveryConfiguration.h"

#include "base/JSON.h"

#include <cctype>
#include <optional>

namespace tilanux::recovery {
namespace {

namespace json = base::json;

constexpr char kDigestPrefix[] = "tilanux-auto dpkg-status-sha256=";
constexpr size_t kDigestLength = 64;

// Listing mounts the snapshot device and reads every snapshot's metadata;
// a run this long has hung.
constexpr std::chrono::seconds kListDeadline{300};
// A Btrfs snapshot is a metadata operation, but Timeshift also mounts the
// device, checks free space and rereads every snapshot; deleting waits for
// the subvolume removal. Runs this long have hung.
constexpr std::chrono::seconds kCreateDeadline{600};
constexpr std::chrono::seconds kDeleteDeadline{600};

bool isLowerHex(std::string_view text)
{
    for (const char c : text) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return false;
    }
    return true;
}

bool isDigits(std::string_view text)
{
    if (text.empty())
        return false;
    for (const char c : text) {
        if (c < '0' || c > '9')
            return false;
    }
    return true;
}

std::string_view trim(std::string_view text)
{
    const auto first = text.find_first_not_of(' ');
    if (first == std::string_view::npos)
        return {};
    return text.substr(first, text.find_last_not_of(' ') - first + 1);
}

std::string_view trimEnd(std::string_view text)
{
    const auto last = text.find_last_not_of(' ');
    return last == std::string_view::npos ? std::string_view{} : text.substr(0, last + 1);
}

std::vector<std::string_view> splitLines(std::string_view text)
{
    std::vector<std::string_view> lines;
    while (!text.empty()) {
        const auto end = text.find('\n');
        std::string_view line = text.substr(0, end);
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        lines.push_back(line);
        if (end == std::string_view::npos)
            break;
        text.remove_prefix(end + 1);
    }
    return lines;
}

// The value of a "Label : value" line of Timeshift's device report.
std::optional<std::string_view> reportValue(std::string_view line, std::string_view label)
{
    line = trim(line);
    if (!line.starts_with(label))
        return std::nullopt;
    line = trim(line.substr(label.size()));
    if (line.empty() || line.front() != ':')
        return std::nullopt;
    return trim(line.substr(1));
}

// Timeshift prints its table left-aligned, each column padded to its widest
// cell and followed by two spaces, so the header's labels mark where every
// column of every row starts.
struct TableColumns
{
    size_t name = 0;
    size_t tags = 0;
    size_t description = 0;
};

std::optional<TableColumns> tableColumns(std::string_view header)
{
    if (!header.starts_with("Num "))
        return std::nullopt;
    TableColumns columns;
    columns.name = header.find(" Name ");
    if (columns.name == std::string_view::npos)
        return std::nullopt;
    columns.name += 1;
    columns.tags = header.find(" Tags ", columns.name);
    if (columns.tags == std::string_view::npos)
        return std::nullopt;
    columns.tags += 1;
    columns.description = header.find(" Description", columns.tags);
    if (columns.description == std::string_view::npos)
        return std::nullopt;
    columns.description += 1;
    return columns;
}

Outcome<TimeshiftSnapshot> parseRow(std::string_view row, const TableColumns& columns, size_t expectedIndex)
{
    const std::string where = "snapshot table row " + std::to_string(expectedIndex);
    if (row.size() < columns.description)
        return Failure{where + " is incomplete"};

    // "<index>  >  " before the name.
    const std::string_view lead = trim(row.substr(0, columns.name));
    if (lead.size() < 2 || lead.back() != '>')
        return Failure{where + " has no row marker"};
    const std::string_view index = trim(lead.substr(0, lead.size() - 1));
    if (!isDigits(index) || index != std::to_string(expectedIndex))
        return Failure{where + " is not numbered " + std::to_string(expectedIndex)};

    TimeshiftSnapshot snapshot;
    snapshot.name = std::string(trim(row.substr(columns.name, columns.tags - columns.name)));
    if (!isSnapshotName(snapshot.name))
        return Failure{where + " does not name a Timeshift snapshot"};

    std::string_view tags = trim(row.substr(columns.tags, columns.description - columns.tags));
    while (!tags.empty()) {
        const auto end = tags.find(' ');
        const std::string_view tag = tags.substr(0, end);
        if (!tag.empty()) {
            for (const char c : tag) {
                if (!std::isalpha(static_cast<unsigned char>(c)))
                    return Failure{where + " has a malformed tag"};
            }
            snapshot.tags.emplace_back(tag);
        }
        tags = end == std::string_view::npos ? std::string_view{} : tags.substr(end + 1);
    }

    snapshot.description = std::string(trimEnd(row.substr(columns.description)));
    snapshot.dpkgStatusDigest = automaticSnapshotDigest(snapshot.description);
    snapshot.kind = snapshot.dpkgStatusDigest.empty() ? SnapshotKind::Manual : SnapshotKind::Automatic;
    return snapshot;
}

} // namespace

std::string automaticSnapshotDescription(std::string_view dpkgStatusDigest)
{
    return std::string(kDigestPrefix) + std::string(dpkgStatusDigest);
}

std::string automaticSnapshotDigest(std::string_view description)
{
    if (!description.starts_with(kDigestPrefix))
        return {};
    const std::string_view digest = description.substr(sizeof(kDigestPrefix) - 1);
    if (digest.size() != kDigestLength || !isLowerHex(digest))
        return {};
    return std::string(digest);
}

bool isSnapshotName(std::string_view name)
{
    // YYYY-MM-DD_HH-MM-SS, as Timeshift formats the creation time.
    static constexpr std::string_view pattern = "dddd-dd-dd_dd-dd-dd";
    if (name.size() != pattern.size())
        return false;
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == 'd' ? !(name[i] >= '0' && name[i] <= '9') : name[i] != pattern[i])
            return false;
    }
    return true;
}

std::string timeshiftSnapshotSubvolume(std::string_view name)
{
    return "timeshift-btrfs/snapshots/" + std::string(name) + "/@";
}

bool isFilesystemUuid(std::string_view uuid)
{
    static constexpr std::string_view pattern = "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx";
    if (uuid.size() != pattern.size())
        return false;
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == 'x' ? !isLowerHex(uuid.substr(i, 1)) : uuid[i] != '-')
            return false;
    }
    return true;
}

Outcome<std::vector<TimeshiftSnapshot>> parseTimeshiftList(std::string_view output, int exitCode)
{
    const std::vector<std::string_view> lines = splitLines(output);

    std::optional<std::string_view> mode;
    size_t header = lines.size();
    bool noSnapshots = false;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (!mode)
            mode = reportValue(lines[i], "Mode");
        if (trim(lines[i]) == "No snapshots found")
            noSnapshots = true;
        if (tableColumns(lines[i])) {
            header = i;
            break;
        }
    }

    const bool reportedNoSnapshots = exitCode == 1 && noSnapshots && header == lines.size();
    if (exitCode != 0 && !reportedNoSnapshots)
        return Failure{"timeshift --list exited with status " + std::to_string(exitCode)};
    if (!mode)
        return Failure{"Timeshift reported no snapshot device and mode"};
    if (*mode != "BTRFS")
        return Failure{"Timeshift is in " + singleLine(*mode) + " mode, not BTRFS"};
    if (reportedNoSnapshots)
        return std::vector<TimeshiftSnapshot>{};
    if (header == lines.size())
        return Failure{"Timeshift printed no snapshot table"};
    const TableColumns columns = *tableColumns(lines[header]);
    if (header + 1 >= lines.size() || lines[header + 1].size() < 10
        || lines[header + 1].find_first_not_of('-') != std::string_view::npos)
        return Failure{"the snapshot table has no header rule"};

    std::vector<TimeshiftSnapshot> snapshots;
    for (size_t i = header + 2; i < lines.size() && !trim(lines[i]).empty(); ++i) {
        auto snapshot = parseRow(lines[i], columns, snapshots.size());
        if (!snapshot)
            return Failure{snapshot.error()};
        snapshots.push_back(std::move(snapshot).value());
    }
    if (snapshots.empty())
        return Failure{"Timeshift printed an empty snapshot table"};
    return snapshots;
}

Outcome<std::vector<TimeshiftSnapshot>> listTimeshiftSnapshots()
{
    const auto run = runCommand(kTimeshiftProgram, {"--list", "--scripted"}, kListDeadline);
    if (!run)
        return Failure{run.error()};
    const CommandResult& result = run.value();
    if (result.crashed)
        return Failure{describeCommandFailure("timeshift --list", result)};
    auto snapshots = parseTimeshiftList(result.output, result.exitCode);
    if (!snapshots) {
        std::string message = "cannot read the Timeshift snapshot list: " + snapshots.error();
        if (result.exitCode != 0)
            message += " (" + describeCommandFailure("timeshift", result) + ")";
        return Failure{message};
    }
    return snapshots;
}

Status createTimeshiftSnapshot(std::string_view description)
{
    const auto run = runCommand(kTimeshiftProgram,
                                {"--create", "--btrfs", "--comments", std::string(description), "--scripted"},
                                kCreateDeadline);
    if (!run)
        return Failure{"cannot create a Timeshift snapshot: " + run.error()};
    if (!run.value().succeeded())
        return Failure{"cannot create a Timeshift snapshot: " + describeCommandFailure("timeshift --create", run.value())};
    return Done{};
}

Status deleteTimeshiftSnapshot(std::string_view name)
{
    if (!isSnapshotName(name))
        return Failure{"'" + singleLine(name) + "' does not name a Timeshift snapshot"};
    const auto run = runCommand(kTimeshiftProgram,
                                {"--delete", "--btrfs", "--snapshot", std::string(name), "--scripted"},
                                kDeleteDeadline);
    const std::string what = "cannot delete the snapshot " + std::string(name) + ": ";
    if (!run)
        return Failure{what + run.error()};
    if (!run.value().succeeded())
        return Failure{what + describeCommandFailure("timeshift --delete", run.value())};
    return Done{};
}

std::string timeshiftConfiguration(std::string_view backupDeviceUuid)
{
    json::Value configuration = json::Value::object({
        {"backup_device_uuid", json::Value(backupDeviceUuid)},
        {"parent_device_uuid", json::Value("")},
        {"do_first_run", json::Value("false")},
        {"btrfs_mode", json::Value("true")},
        {"include_btrfs_home_for_backup", json::Value("false")},
        {"include_btrfs_home_for_restore", json::Value("false")},
        {"stop_cron_emails", json::Value("true")},
        {"schedule_monthly", json::Value("false")},
        {"schedule_weekly", json::Value("false")},
        {"schedule_daily", json::Value("false")},
        {"schedule_hourly", json::Value("false")},
        {"schedule_boot", json::Value("false")},
        // Timeshift's own retention counts apply to scheduled snapshots
        // only, of which there are none; its defaults are kept.
        {"count_monthly", json::Value("2")},
        {"count_weekly", json::Value("3")},
        {"count_daily", json::Value("5")},
        {"count_hourly", json::Value("6")},
        {"count_boot", json::Value("5")},
        {"date_format", json::Value("%Y-%m-%d %H:%M:%S")},
        // The exclusion lists apply to RSYNC mode, which is not used.
        {"exclude", json::Value(json::Value::Array{})},
        {"exclude-apps", json::Value(json::Value::Array{})},
    });
    return configuration.serialize(false) + "\n";
}

Status writeTimeshiftConfiguration(std::string_view backupDeviceUuid, const std::string& path)
{
    if (!isFilesystemUuid(backupDeviceUuid))
        return Failure{"'" + std::string(backupDeviceUuid) + "' is not a file system UUID"};
    return replaceFile(path, timeshiftConfiguration(backupDeviceUuid), 0644);
}

} // namespace tilanux::recovery
