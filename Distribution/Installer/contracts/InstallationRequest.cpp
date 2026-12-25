// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationRequest.h"

#include "base/File.h"
#include "base/Strings.h"

namespace dbus = tilanux::base::dbus;
namespace strings = tilanux::base::strings;

namespace installer {

dbus::VariantMap toMap(const Options& options)
{
    dbus::VariantMap map {
            {"disk", dbus::Variant(options.disk)},
            {"manual", dbus::Variant(options.manual)},
            {"snapshot", dbus::Variant(options.snapshot)},
    };
    if (!options.languageHint.empty())
        map["languageHint"] = dbus::Variant(options.languageHint);
    if (!options.keyboardHint.empty())
        map["keyboardHint"] = dbus::Variant(options.keyboardHint);
    if (!options.payloadPath.empty())
        map["payloadPath"] = dbus::Variant(options.payloadPath);
    if (!options.payloadDigest.empty())
        map["payloadDigest"] = dbus::Variant(options.payloadDigest);
    if (!options.partitioning.empty())
        map["partitioning"] = dbus::Variant(options.partitioning);
    return map;
}

std::optional<Options> optionsFromMap(const dbus::VariantMap& map)
{
    Options options;
    // disk and snapshot identify the reviewed destination and are required.
    for (auto [key, value] : std::initializer_list<std::pair<const char*, std::string*>> {
                 {"disk", &options.disk},
                 {"snapshot", &options.snapshot},
         }) {
        const auto found = map.find(key);
        if (found == map.end())
            return std::nullopt;
        const std::optional<std::string> text = found->second.get<std::string>();
        if (!text)
            return std::nullopt;
        *value = *text;
    }
    // The hints and the payload pair are optional.
    for (auto [key, value] : std::initializer_list<std::pair<const char*, std::string*>> {
                 {"languageHint", &options.languageHint},
                 {"keyboardHint", &options.keyboardHint},
                 {"payloadPath", &options.payloadPath},
                 {"payloadDigest", &options.payloadDigest},
         }) {
        if (const auto found = map.find(key); found != map.end()) {
            const std::optional<std::string> text = found->second.get<std::string>();
            if (!text)
                return std::nullopt;
            *value = *text;
        }
    }
    if (const auto found = map.find("partitioning"); found != map.end()) {
        const std::optional<dbus::VariantMap> partitioning = found->second.get<dbus::VariantMap>();
        if (!partitioning)
            return std::nullopt;
        options.partitioning = *partitioning;
    }
    const auto mode = map.find("manual");
    if (mode == map.end())
        return std::nullopt;
    const auto manual = mode->second.get<bool>();
    if (!manual || *manual != map.contains("partitioning") || *manual != !options.partitioning.empty())
        return std::nullopt;
    options.manual = *manual;
    return options;
}

bool isValidLocale(const std::string& locale, const std::string& supported)
{
    const std::optional<std::string> list = tilanux::base::file::read(supported);
    for (const std::string& line : strings::split(list.value_or(""), '\n')) {
        if (strings::splitWhitespace(line) == std::vector<std::string> {locale, "UTF-8"})
            return true;
    }
    return false;
}

} // namespace installer
