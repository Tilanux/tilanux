// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "AptHookPayload.h"

#include "RecoveryConfiguration.h"

#include <array>
#include <cerrno>
#include <cstring>
#include <unistd.h>
#include <unordered_set>

namespace tilanux::recovery {
namespace {

constexpr std::string_view kVersionLine = "VERSION 3";
constexpr std::string_view kListItemSuffix = "::";

char lowerAscii(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

std::string lowered(std::string_view text)
{
    std::string result(text);
    for (char& c : result)
        c = lowerAscii(c);
    return result;
}

bool equalsIgnoringCase(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (lowerAscii(a[i]) != lowerAscii(b[i]))
            return false;
    }
    return true;
}

int hexValue(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

// APT's QuoteString: every byte at or below space, at or above DEL, and
// '%' is written as %xx, so none of them may appear raw.
std::optional<std::string> decodeQuoted(std::string_view text)
{
    std::string decoded;
    decoded.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        const auto byte = static_cast<unsigned char>(text[i]);
        if (byte <= 0x20 || byte >= 0x7f)
            return std::nullopt;
        if (byte != '%') {
            decoded.push_back(text[i]);
            continue;
        }
        if (i + 2 >= text.size())
            return std::nullopt;
        const int high = hexValue(text[i + 1]);
        const int low = hexValue(text[i + 2]);
        if (high < 0 || low < 0)
            return std::nullopt;
        decoded.push_back(static_cast<char>(high * 16 + low));
        i += 2;
    }
    return decoded;
}

// Whether a full option name passes through an unnamed list item (an item
// with an empty tag; Configuration::Item::FullTag joins tags with "::"), of
// which APT's tree may hold any number with the same full name: "A::" for
// an item of list A, "A::::b" for a field of a block in list A, and "" or
// "::b" at the top level.
bool hasUnnamedComponent(std::string_view key)
{
    return key.empty() || key.starts_with(kListItemSuffix) || key.ends_with(kListItemSuffix)
        || key.find("::::") != std::string_view::npos;
}

bool isPackageName(std::string_view name)
{
    if (name.empty())
        return false;
    const auto alphanumeric = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); };
    if (!alphanumeric(name.front()))
        return false;
    for (const char c : name) {
        if (!alphanumeric(c) && c != '+' && c != '-' && c != '.')
            return false;
    }
    return true;
}

// A Debian version as APT prints it: no spaces or control characters.
bool isVersionField(std::string_view version)
{
    if (version.empty())
        return false;
    for (const char c : version) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte <= 0x20 || byte >= 0x7f)
            return false;
    }
    return true;
}

bool isArchitectureField(std::string_view architecture)
{
    if (architecture.empty())
        return false;
    for (const char c : architecture) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
            return false;
    }
    return true;
}

bool isMultiArchField(std::string_view type)
{
    return type == "none" || type == "same" || type == "foreign" || type == "allowed";
}

// "version arch multiarch", where no version is "- - none".
bool isVersionTriple(std::string_view version, std::string_view architecture, std::string_view multiArch)
{
    if (version == "-")
        return architecture == "-" && multiArch == "none";
    return isVersionField(version) && isArchitectureField(architecture) && architecture != "-"
        && isMultiArchField(multiArch);
}

Outcome<PackageAction> parseActionLine(std::string_view line, const std::string& where)
{
    // Eight space-terminated fields, then the action, which may contain spaces.
    std::array<std::string_view, 8> fields;
    for (std::string_view& field : fields) {
        const auto end = line.find(' ');
        if (end == std::string_view::npos)
            return Failure{where + " has fewer than nine fields"};
        field = line.substr(0, end);
        line.remove_prefix(end + 1);
    }
    const std::string_view action = line;

    if (!isPackageName(fields[0]))
        return Failure{where + " does not start with a package name"};
    if (!isVersionTriple(fields[1], fields[2], fields[3]))
        return Failure{where + " has a malformed installed version"};
    if (fields[4] != "<" && fields[4] != ">" && fields[4] != "=")
        return Failure{where + " has a malformed version comparison"};
    if (!isVersionTriple(fields[5], fields[6], fields[7]))
        return Failure{where + " has a malformed new version"};

    PackageAction parsed;
    parsed.package = std::string(fields[0]);
    parsed.oldVersion = std::string(fields[1]);
    parsed.newVersion = std::string(fields[5]);
    if (action == "**CONFIGURE**") {
        parsed.kind = PackageActionKind::Configure;
    } else if (action == "**REMOVE**") {
        parsed.kind = PackageActionKind::Remove;
    } else if (action == "**ERROR**") {
        parsed.kind = PackageActionKind::Unpack;
    } else if (action.size() > 1 && action.front() == '/') {
        parsed.kind = PackageActionKind::Unpack;
        parsed.archive = std::string(action);
    } else {
        return Failure{where + " names no archive and no action"};
    }
    return parsed;
}

} // namespace

std::optional<std::string> AptHookPayload::option(std::string_view name) const
{
    for (const auto& [key, value] : configuration) {
        if (equalsIgnoringCase(key, name))
            return value;
    }
    return std::nullopt;
}

std::vector<std::string> AptHookPayload::listItems(std::string_view name) const
{
    std::vector<std::string> items;
    for (const auto& [key, value] : configuration) {
        if (key.size() < name.size() + kListItemSuffix.size()
            || !equalsIgnoringCase(std::string_view(key).substr(0, name.size()), name)
            || std::string_view(key).substr(name.size(), kListItemSuffix.size()) != kListItemSuffix)
            continue;
        // A direct child only: "name::" or "name::item", not "name::item::sub".
        const std::string_view item = std::string_view(key).substr(name.size() + kListItemSuffix.size());
        if (item.find(kListItemSuffix) == std::string_view::npos)
            items.push_back(value);
    }
    return items;
}

Outcome<AptHookPayload> parseAptHookPayload(std::string_view text)
{
    if (text.size() > kMaximumAptHookPayloadBytes)
        return Failure{"the hook information is larger than " + std::to_string(kMaximumAptHookPayloadBytes)
                       + " bytes"};
    if (text.empty() || text.back() != '\n')
        return Failure{"the hook information does not end with a complete line"};
    text.remove_suffix(1);

    // Every line, without its newline; the last one ended the text.
    std::vector<std::string_view> lines;
    while (true) {
        const auto end = text.find('\n');
        lines.push_back(text.substr(0, end));
        if (end == std::string_view::npos)
            break;
        text.remove_prefix(end + 1);
    }

    if (lines.front() != kVersionLine)
        return Failure{"the hook information does not start with \"VERSION 3\""};

    AptHookPayload payload;
    std::unordered_set<std::string> namedKeys;
    size_t index = 1;
    for (; index < lines.size() && !lines[index].empty(); ++index) {
        const std::string where = "configuration line " + std::to_string(index + 1);
        const std::string_view line = lines[index];
        // A key never holds a raw '=', so the first one separates.
        const auto equals = line.find('=');
        if (equals == std::string_view::npos)
            return Failure{where + " is not key=value"};
        auto key = decodeQuoted(line.substr(0, equals));
        auto value = decodeQuoted(line.substr(equals + 1));
        if (!key || !value)
            return Failure{where + " is not encoded as APT encodes it"};
        if (!hasUnnamedComponent(*key) && !namedKeys.insert(lowered(*key)).second)
            return Failure{where + " sets " + singleLine(*key) + " a second time"};
        payload.configuration.emplace_back(std::move(*key), std::move(*value));
    }
    if (index == lines.size())
        return Failure{"the hook information has no end of its configuration"};

    for (++index; index < lines.size(); ++index) {
        auto action = parseActionLine(lines[index], "package action line " + std::to_string(index + 1));
        if (!action)
            return Failure{action.error()};
        payload.actions.push_back(std::move(action).value());
    }
    return payload;
}

Outcome<std::string> readAptHookInformation(int fd)
{
    std::string text;
    std::array<char, 64 * 1024> buffer;
    while (true) {
        const ssize_t length = ::read(fd, buffer.data(), buffer.size());
        if (length < 0) {
            if (errno == EINTR)
                continue;
            return Failure{"cannot read the hook information on file descriptor " + std::to_string(fd) + ": "
                           + std::strerror(errno)};
        }
        if (length == 0)
            return text;
        if (static_cast<size_t>(length) > kMaximumAptHookPayloadBytes - text.size())
            return Failure{"the hook information is larger than " + std::to_string(kMaximumAptHookPayloadBytes)
                           + " bytes"};
        text.append(buffer.data(), static_cast<size_t>(length));
    }
}

} // namespace tilanux::recovery
