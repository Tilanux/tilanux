// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "tilanux/packagekit/RecoveryRefusal.h"

#include <cerrno>
#include <fcntl.h>
#include <initializer_list>
#include <set>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

#include "base/JSON.h"

namespace tilanux::packagekit {

namespace json = base::json;

namespace {

constexpr std::string_view kRefusedDecision = "refused";
// tilanux-recovery bounds a reason to 512 bytes before it replaces
// malformed UTF-8, which can triple it.
constexpr size_t kMaximumReason = 4096;
constexpr size_t kMaximumDecision = 64;

// Closes the descriptor it owns.
class FileDescriptor
{
public:
    explicit FileDescriptor(int fd) : m_fd(fd) {}
    ~FileDescriptor()
    {
        if (m_fd >= 0)
            ::close(m_fd);
    }
    FileDescriptor(const FileDescriptor&) = delete;
    FileDescriptor& operator=(const FileDescriptor&) = delete;
    int get() const { return m_fd; }

private:
    int m_fd;
};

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

// Exactly YYYY-MM-DDTHH:MM:SSZ, a real date.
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

bool isState(std::string_view state)
{
    return state == "enabled" || state == "unavailable" || state == "disabled" || state == "unknown";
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

bool isOneLine(std::string_view text)
{
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 0x20 || byte == 0x7f)
            return false;
    }
    return true;
}

// The record's members and no other. (base::json keeps the last of
// repeated members.)
bool hasRecordMembers(const json::Value& status)
{
    std::set<std::string_view> seen;
    for (const json::Value::Member& member : status.toObject()) {
        const std::string& key = member.first;
        const bool known = key == "state" || key == "decision" || key == "reason" || key == "timestamp"
            || key == "snapshots";
        if (!known)
            return false;
        seen.insert(key);
    }
    for (const char* required : {"state", "decision", "reason", "timestamp"}) {
        if (!seen.contains(required))
            return false;
    }
    return true;
}

} // namespace

std::optional<RecoveryRefusal> parseRecoveryRefusal(std::string_view text)
{
    if (text.size() > kMaximumRecoveryStatusBytes)
        return std::nullopt;
    const std::optional<json::Value> parsed = json::Value::parse(text);
    if (!parsed || !parsed->isObject() || !hasRecordMembers(*parsed))
        return std::nullopt;
    const json::Value& status = *parsed;
    for (const char* key : {"state", "decision", "reason", "timestamp"}) {
        if (!status[key].isString())
            return std::nullopt;
    }
    if (status.contains("snapshots") && !status["snapshots"].isArray())
        return std::nullopt;

    const std::string decision = status["decision"].toString();
    const std::string reason = status["reason"].toString();
    if (!isState(status["state"].toString()) || !isDecisionWord(decision) || reason.empty()
        || reason.size() > kMaximumReason || !isOneLine(reason))
        return std::nullopt;
    const auto time = parseUtcTimestamp(status["timestamp"].toString());
    if (!time || decision != kRefusedDecision)
        return std::nullopt;
    return RecoveryRefusal{reason, *time};
}

std::optional<RecoveryRefusal> RecoveryStatusFile::readRefusal() const
{
    const FileDescriptor fd(::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    if (fd.get() < 0)
        return std::nullopt;
    struct stat info{};
    if (::fstat(fd.get(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_uid != owner
        || (info.st_mode & (S_IWGRP | S_IWOTH)) != 0 || info.st_size < 0
        || static_cast<std::uintmax_t>(info.st_size) > kMaximumRecoveryStatusBytes)
        return std::nullopt;

    // One byte more than the limit, so a file that grew is noticed.
    std::string text(kMaximumRecoveryStatusBytes + 1, '\0');
    size_t length = 0;
    while (length < text.size()) {
        const ssize_t got = ::read(fd.get(), text.data() + length, text.size() - length);
        if (got < 0 && errno == EINTR)
            continue;
        if (got < 0)
            return std::nullopt;
        if (got == 0)
            break;
        length += static_cast<size_t>(got);
    }
    if (length > kMaximumRecoveryStatusBytes)
        return std::nullopt;
    text.resize(length);
    return parseRecoveryRefusal(text);
}

std::optional<std::string> RecoveryStatusFile::refusalOf(uint32_t errorCode,
                                                         std::chrono::system_clock::time_point started) const
{
    if (errorCode != kErrorTransactionError)
        return std::nullopt;
    std::optional<RecoveryRefusal> refusal = readRefusal();
    if (!refusal || refusal->time < std::chrono::floor<std::chrono::seconds>(started))
        return std::nullopt;
    return std::move(refusal->reason);
}

} // namespace tilanux::packagekit
