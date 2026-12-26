// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "RecoveryStatus.h"

#include "AtomicFile.h"

#include "base/JSON.h"

#include <ctime>

namespace tilanux::recovery {
namespace {

namespace json = base::json;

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

} // namespace

std::string serializeRecoveryStatus(const RecoveryStatusRecord& record)
{
    json::Value status = json::Value::object({
        {"state", json::Value(protectionStateName(record.state))},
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

} // namespace tilanux::recovery
