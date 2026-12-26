// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "RecoveryConfiguration.h"

#include "AtomicFile.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

namespace tilanux::recovery {
namespace {

// A reason is one sentence or two; anything longer is cut, never allowed to
// grow the file without bound.
constexpr size_t kMaximumLineValue = 512;
// The configuration is a handful of lines; a larger file is not one.
constexpr std::uintmax_t kMaximumFileSize = 64 * 1024;

constexpr int kMaximumKeepAutomatic = 100;

std::string_view trim(std::string_view text)
{
    const auto first = text.find_first_not_of(" \t\r");
    if (first == std::string_view::npos)
        return {};
    const auto last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

template <typename Integer>
std::optional<Integer> parseUnsigned(std::string_view text)
{
    Integer value{};
    if (text.empty() || text.front() == '-' || text.front() == '+')
        return std::nullopt;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc() || end != text.data() + text.size())
        return std::nullopt;
    return value;
}

} // namespace

std::string_view protectionStateName(ProtectionState state)
{
    switch (state) {
    case ProtectionState::Enabled:
        return "enabled";
    case ProtectionState::Unavailable:
        return "unavailable";
    case ProtectionState::Disabled:
        return "disabled";
    }
    return "disabled";
}

std::optional<ProtectionState> protectionStateFromName(std::string_view name)
{
    if (name == "enabled")
        return ProtectionState::Enabled;
    if (name == "unavailable")
        return ProtectionState::Unavailable;
    if (name == "disabled")
        return ProtectionState::Disabled;
    return std::nullopt;
}

std::string singleLine(std::string_view text)
{
    std::string line;
    line.reserve(std::min(text.size(), kMaximumLineValue));
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 0x20 || byte == 0x7f)
            continue;
        line.push_back(c);
    }
    if (line.size() > kMaximumLineValue) {
        // Cut at a character boundary: never inside a UTF-8 sequence.
        size_t cut = kMaximumLineValue;
        while (cut > 0 && (static_cast<unsigned char>(line[cut]) & 0xc0) == 0x80)
            --cut;
        line.resize(cut);
    }
    return line;
}

Outcome<RecoveryConfiguration> parseRecoveryConfiguration(std::string_view text)
{
    std::map<std::string, std::string, std::less<>> values;
    size_t lineNumber = 0;
    while (!text.empty()) {
        const auto end = text.find('\n');
        const std::string_view line = trim(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        ++lineNumber;
        if (line.empty() || line.front() == '#')
            continue;
        const auto separator = line.find('=');
        if (separator == std::string_view::npos)
            return Failure{"line " + std::to_string(lineNumber) + " is not key=value"};
        const std::string key(trim(line.substr(0, separator)));
        const std::string value(trim(line.substr(separator + 1)));
        if (key != "enabled" && key != "state" && key != "reason" && key != "min_free_bytes"
            && key != "keep_automatic")
            return Failure{"line " + std::to_string(lineNumber) + ": unknown key '" + singleLine(key) + "'"};
        if (!values.emplace(key, value).second)
            return Failure{"line " + std::to_string(lineNumber) + ": '" + key + "' is set twice"};
    }

    for (const char* key : {"enabled", "state", "reason", "min_free_bytes", "keep_automatic"}) {
        if (!values.contains(key))
            return Failure{std::string("'") + key + "' is missing"};
    }

    RecoveryConfiguration configuration;
    const auto state = protectionStateFromName(values["state"]);
    if (!state)
        return Failure{"state must be enabled, unavailable or disabled"};
    configuration.state = *state;

    const std::string& enabled = values["enabled"];
    if (enabled != "true" && enabled != "false")
        return Failure{"enabled must be true or false"};
    if ((enabled == "true") != configuration.enabled())
        return Failure{"enabled=" + enabled + " contradicts state=" + values["state"]};

    if (values["reason"].size() > kMaximumLineValue)
        return Failure{"reason is longer than " + std::to_string(kMaximumLineValue) + " bytes"};
    configuration.reason = singleLine(values["reason"]);

    const auto minFree = parseUnsigned<std::uint64_t>(values["min_free_bytes"]);
    if (!minFree)
        return Failure{"min_free_bytes must be a whole number of bytes"};
    configuration.minFreeBytes = *minFree;

    const auto keep = parseUnsigned<int>(values["keep_automatic"]);
    if (!keep || *keep < 1 || *keep > kMaximumKeepAutomatic)
        return Failure{"keep_automatic must be between 1 and " + std::to_string(kMaximumKeepAutomatic)};
    configuration.keepAutomatic = *keep;
    return configuration;
}

std::string serializeRecoveryConfiguration(const RecoveryConfiguration& configuration)
{
    const std::string reason = singleLine(configuration.reason);
    std::ostringstream out;
    out << "# Recovery protection of this system, written by tilanux-recovery.\n"
           "# Change it with \"tilanux-recovery enable\" or \"tilanux-recovery disable\".\n"
        << "enabled=" << (configuration.enabled() ? "true" : "false") << "\n"
        << "state=" << protectionStateName(configuration.state) << "\n"
        << "reason=" << trim(reason) << "\n"
        << "min_free_bytes=" << configuration.minFreeBytes << "\n"
        << "keep_automatic=" << configuration.keepAutomatic << "\n";
    return out.str();
}

Outcome<RecoveryConfiguration> readRecoveryConfiguration(const std::string& path)
{
    std::error_code error;
    const auto status = std::filesystem::status(path, error);
    if (status.type() == std::filesystem::file_type::not_found)
        return RecoveryConfiguration{};
    if (error)
        return Failure{path + ": " + error.message()};
    if (status.type() != std::filesystem::file_type::regular)
        return Failure{path + " is not a regular file"};
    const auto size = std::filesystem::file_size(path, error);
    if (error)
        return Failure{path + ": " + error.message()};
    if (size > kMaximumFileSize)
        return Failure{path + " is too large to be the recovery configuration"};

    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Failure{path + " cannot be read"};
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad())
        return Failure{path + " cannot be read"};

    auto parsed = parseRecoveryConfiguration(text);
    if (!parsed)
        return Failure{path + ": " + parsed.error()};
    return parsed;
}

Status writeRecoveryConfiguration(const RecoveryConfiguration& configuration, const std::string& path)
{
    return replaceFile(path, serializeRecoveryConfiguration(configuration), 0644);
}

} // namespace tilanux::recovery
