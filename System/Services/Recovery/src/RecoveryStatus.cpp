// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "RecoveryStatus.h"

#include "AtomicFile.h"

#include "base/JSON.h"

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <initializer_list>
#include <optional>
#include <set>
#include <sys/stat.h>
#include <unistd.h>

namespace tilanux::recovery {
namespace {

namespace json = base::json;

constexpr char kUnknownState[] = "unknown";
// The writer bounds a reason to 512 bytes before it replaces malformed
// UTF-8, which can triple it; a decision is one short word.
constexpr size_t kMaximumReason = 4096;
constexpr size_t kMaximumDecision = 64;

// Closes the descriptor it owns.
class Descriptor
{
public:
    explicit Descriptor(int fd) : m_fd(fd) {}
    ~Descriptor()
    {
        if (m_fd >= 0)
            ::close(m_fd);
    }
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
    int get() const { return m_fd; }

private:
    int m_fd;
};

// The length of the well-formed UTF-8 sequence at the start of `text`, or 0.
size_t utf8SequenceLength(std::string_view text)
{
    const auto byte = [&text](size_t i) { return static_cast<unsigned char>(text[i]); };
    const auto continuation = [&](size_t i, unsigned char low = 0x80, unsigned char high = 0xbf) {
        return i < text.size() && byte(i) >= low && byte(i) <= high;
    };
    const unsigned char lead = byte(0);
    if (lead < 0x80)
        return 1;
    if (lead >= 0xc2 && lead <= 0xdf)
        return continuation(1) ? 2 : 0;
    if (lead == 0xe0)
        return continuation(1, 0xa0) && continuation(2) ? 3 : 0;
    if ((lead >= 0xe1 && lead <= 0xec) || lead == 0xee || lead == 0xef)
        return continuation(1) && continuation(2) ? 3 : 0;
    if (lead == 0xed)
        return continuation(1, 0x80, 0x9f) && continuation(2) ? 3 : 0;
    if (lead == 0xf0)
        return continuation(1, 0x90) && continuation(2) && continuation(3) ? 4 : 0;
    if (lead >= 0xf1 && lead <= 0xf3)
        return continuation(1) && continuation(2) && continuation(3) ? 4 : 0;
    if (lead == 0xf4)
        return continuation(1, 0x80, 0x8f) && continuation(2) && continuation(3) ? 4 : 0;
    return 0;
}

// `text` with every byte that is not part of a well-formed UTF-8 sequence
// replaced by U+FFFD.
std::string validUtf8(std::string_view text)
{
    std::string valid;
    valid.reserve(text.size());
    while (!text.empty()) {
        const size_t length = utf8SequenceLength(text);
        if (length == 0) {
            valid += "\xef\xbf\xbd";
            text.remove_prefix(1);
        } else {
            valid.append(text.substr(0, length));
            text.remove_prefix(length);
        }
    }
    return valid;
}

std::string utcTimestamp(std::chrono::system_clock::time_point time)
{
    const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
    std::tm utc{};
    if (!::gmtime_r(&seconds, &utc))
        return {};
    char text[32];
    const size_t length = std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return std::string(text, length);
}

std::string_view snapshotKindName(SnapshotKind kind)
{
    return kind == SnapshotKind::Automatic ? "automatic" : "manual";
}

// Digits at [offset, offset + count) of `text`, as a number.
std::optional<unsigned> digits(std::string_view text, size_t offset, size_t count)
{
    unsigned value = 0;
    for (size_t i = offset; i < offset + count; ++i) {
        if (text[i] < '0' || text[i] > '9')
            return std::nullopt;
        value = value * 10 + unsigned(text[i] - '0');
    }
    return value;
}

// Exactly the form utcTimestamp writes: YYYY-MM-DDTHH:MM:SSZ, a real date.
std::optional<std::chrono::system_clock::time_point> parseUtcTimestamp(std::string_view text)
{
    if (text.size() != 20 || text[4] != '-' || text[7] != '-' || text[10] != 'T' || text[13] != ':'
        || text[16] != ':' || text[19] != 'Z')
        return std::nullopt;
    const auto year = digits(text, 0, 4);
    const auto month = digits(text, 5, 2);
    const auto day = digits(text, 8, 2);
    const auto hour = digits(text, 11, 2);
    const auto minute = digits(text, 14, 2);
    const auto second = digits(text, 17, 2);
    if (!year || !month || !day || !hour || !minute || !second || *hour > 23 || *minute > 59 || *second > 59)
        return std::nullopt;
    const std::chrono::year_month_day date{std::chrono::year(int(*year)), std::chrono::month(*month),
                                           std::chrono::day(*day)};
    if (!date.ok())
        return std::nullopt;
    return std::chrono::sys_days(date) + std::chrono::hours(*hour) + std::chrono::minutes(*minute)
        + std::chrono::seconds(*second);
}

// The members of `object`, which must be exactly `required` and any of
// `optional`, each once.
Status checkMembers(const json::Value& object, std::initializer_list<std::string_view> required,
                    std::initializer_list<std::string_view> optional, std::string_view what)
{
    std::set<std::string_view> seen;
    for (const json::Value::Member& member : object.toObject()) {
        const std::string& key = member.first;
        const auto known = [&key](std::initializer_list<std::string_view> keys) {
            for (const std::string_view name : keys) {
                if (key == name)
                    return true;
            }
            return false;
        };
        if (!known(required) && !known(optional))
            return Failure{std::string(what) + " has the unknown member '" + singleLine(key) + "'"};
        if (!seen.insert(key).second)
            return Failure{std::string(what) + " has the member '" + key + "' twice"};
    }
    for (const std::string_view name : required) {
        if (!seen.contains(name))
            return Failure{std::string(what) + " has no '" + std::string(name) + "'"};
    }
    return Done{};
}

bool isDecisionWord(std::string_view text)
{
    if (text.empty() || text.size() > kMaximumDecision)
        return false;
    for (const char c : text) {
        if ((c < 'a' || c > 'z') && c != '-')
            return false;
    }
    return true;
}

Outcome<TimeshiftSnapshot> parseSnapshot(const json::Value& value)
{
    if (!value.isObject())
        return Failure{"a snapshot is not an object"};
    if (const auto members = checkMembers(value, {"name", "kind", "description"}, {}, "a snapshot"); !members)
        return Failure{members.error()};
    if (!value["name"].isString() || !value["kind"].isString() || !value["description"].isString())
        return Failure{"a snapshot's name, kind and description must be strings"};
    TimeshiftSnapshot snapshot;
    snapshot.name = value["name"].toString();
    if (!isSnapshotName(snapshot.name))
        return Failure{"'" + singleLine(snapshot.name) + "' does not name a Timeshift snapshot"};
    snapshot.description = value["description"].toString();
    snapshot.dpkgStatusDigest = automaticSnapshotDigest(snapshot.description);
    snapshot.kind = snapshot.dpkgStatusDigest.empty() ? SnapshotKind::Manual : SnapshotKind::Automatic;
    if (value["kind"].toString() != snapshotKindName(snapshot.kind))
        return Failure{"the snapshot " + snapshot.name + " is recorded as " + singleLine(value["kind"].toString())
                       + ", which its description contradicts"};
    return snapshot;
}

} // namespace

std::string serializeRecoveryStatus(const RecoveryStatusRecord& record)
{
    json::Value status = json::Value::object({
        {"state", json::Value(record.state ? protectionStateName(*record.state) : std::string_view(kUnknownState))},
        {"decision", json::Value(validUtf8(singleLine(record.decision)))},
        {"reason", json::Value(validUtf8(singleLine(record.reason)))},
        {"timestamp", json::Value(utcTimestamp(record.time))},
    });
    if (record.snapshots) {
        json::Value::Array snapshots;
        snapshots.reserve(record.snapshots->size());
        for (const TimeshiftSnapshot& snapshot : *record.snapshots) {
            snapshots.push_back(json::Value::object({
                {"name", json::Value(snapshot.name)},
                {"kind", json::Value(snapshotKindName(snapshot.kind))},
                {"description", json::Value(validUtf8(snapshot.description))},
            }));
        }
        status.insert("snapshots", json::Value(std::move(snapshots)));
    }
    return status.serialize(false) + "\n";
}

Status writeRecoveryStatus(const RecoveryStatusRecord& record, const std::string& path)
{
    return replaceFile(path, serializeRecoveryStatus(record), 0644, 0755);
}

Outcome<RecoveryStatusRecord> parseRecoveryStatus(std::string_view text)
{
    if (text.size() > kMaximumRecoveryStatusBytes)
        return Failure{"the status is larger than " + std::to_string(kMaximumRecoveryStatusBytes) + " bytes"};
    const std::optional<json::Value> parsed = json::Value::parse(text);
    if (!parsed || !parsed->isObject())
        return Failure{"the status is not a JSON object"};
    const json::Value& status = *parsed;
    if (const auto members = checkMembers(status, {"state", "decision", "reason", "timestamp"}, {"snapshots"},
                                          "the status");
        !members)
        return Failure{members.error()};
    for (const char* key : {"state", "decision", "reason", "timestamp"}) {
        if (!status[key].isString())
            return Failure{std::string("the status's ") + key + " is not a string"};
    }

    RecoveryStatusRecord record;
    const std::string state = status["state"].toString();
    if (state == kUnknownState) {
        record.state = std::nullopt;
    } else if (const auto known = protectionStateFromName(state)) {
        record.state = *known;
    } else {
        return Failure{"the status's state '" + singleLine(state) + "' is not a protection state"};
    }

    record.decision = status["decision"].toString();
    if (!isDecisionWord(record.decision))
        return Failure{"the status's decision is not one word of lowercase letters and hyphens"};
    record.reason = status["reason"].toString();
    if (record.reason.size() > kMaximumReason)
        return Failure{"the status's reason is longer than " + std::to_string(kMaximumReason) + " bytes"};
    for (const char c : record.reason) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 0x20 || byte == 0x7f)
            return Failure{"the status's reason contains control characters"};
    }

    const auto time = parseUtcTimestamp(status["timestamp"].toString());
    if (!time)
        return Failure{"the status's timestamp is not a UTC time of the form 2026-12-26T12:00:00Z"};
    record.time = *time;

    if (status.contains("snapshots")) {
        const json::Value& snapshots = status["snapshots"];
        if (!snapshots.isArray())
            return Failure{"the status's snapshots are not an array"};
        std::vector<TimeshiftSnapshot> list;
        list.reserve(snapshots.size());
        for (const json::Value& value : snapshots.toArray()) {
            auto snapshot = parseSnapshot(value);
            if (!snapshot)
                return Failure{snapshot.error()};
            list.push_back(std::move(snapshot).value());
        }
        record.snapshots = std::move(list);
    }
    return record;
}

Outcome<std::optional<RecoveryStatusRecord>> readRecoveryStatus(const std::string& path)
{
    // Never through a symbolic link: the writer only renames files here.
    const Descriptor fd(::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    if (fd.get() < 0) {
        const int error = errno;
        if (error == ENOENT)
            return std::optional<RecoveryStatusRecord>();
        return Failure{singleLine(path) + ": " + std::strerror(error)};
    }
    struct stat info{};
    if (::fstat(fd.get(), &info) != 0)
        return Failure{singleLine(path) + ": " + std::strerror(errno)};
    if (!S_ISREG(info.st_mode))
        return Failure{singleLine(path) + " is not a regular file"};
    if (info.st_size < 0 || static_cast<std::uintmax_t>(info.st_size) > kMaximumRecoveryStatusBytes)
        return Failure{singleLine(path) + " is too large to be the recovery status"};

    // One byte more than the limit, so a file that grew is noticed.
    std::string text(kMaximumRecoveryStatusBytes + 1, '\0');
    size_t length = 0;
    while (length < text.size()) {
        const ssize_t got = ::read(fd.get(), text.data() + length, text.size() - length);
        if (got < 0) {
            if (errno == EINTR)
                continue;
            return Failure{singleLine(path) + ": " + std::strerror(errno)};
        }
        if (got == 0)
            break;
        length += static_cast<size_t>(got);
    }
    if (length > kMaximumRecoveryStatusBytes)
        return Failure{singleLine(path) + " is too large to be the recovery status"};
    text.resize(length);

    auto record = parseRecoveryStatus(text);
    if (!record)
        return Failure{singleLine(path) + ": " + record.error()};
    return std::optional<RecoveryStatusRecord>(std::move(record).value());
}

} // namespace tilanux::recovery
