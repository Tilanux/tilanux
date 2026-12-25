// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/DBusTypes.h"

#include <cstdint>
#include <optional>
#include <string>

namespace installer {

inline constexpr char kService[] = "org.tilanux.Installer";
inline constexpr char kPath[] = "/org/tilanux/Installer";
inline constexpr char kInterface[] = "org.tilanux.Installer";

// The stages Progress names, in order.
inline constexpr char kStagePrepare[] = "prepare";
inline constexpr char kStageCopy[] = "copy";
inline constexpr char kStageConfigure[] = "configure";
inline constexpr char kStageBootloader[] = "bootloader";
inline constexpr char kStageFinish[] = "finish";

// Install requires an explicit mode and the snapshot the user reviewed. It
// carries no account, password, picture, host name, time zone or installed-
// system language: personalisation happens once, in the Setup Assistant of the
// installed system.
struct Options
{
    std::string disk;
    // The installer's own language and keyboard choices, recorded only as
    // preselection hints for the Setup Assistant; the service applies neither
    // to the target. Empty when not chosen. languageHint is a locale such as
    // "de_DE.UTF-8".
    std::string languageHint;
    std::string keyboardHint;
    // The system payload the service deploys and the SHA-256 digest it
    // verifies against the on-medium manifest before the first write.
    std::string payloadPath;
    std::string payloadDigest;
    // Only manual installation carries a partition plan.
    tilanux::base::dbus::VariantMap partitioning;
    bool manual = false;
    std::string snapshot;
};

tilanux::base::dbus::VariantMap toMap(const Options& options);
std::optional<Options> optionsFromMap(const tilanux::base::dbus::VariantMap& map);

// A locale the system can generate in UTF-8, as the SUPPORTED file lists it,
// such as "de_DE.UTF-8". Used to validate the language hint.
bool isValidLocale(const std::string& locale, const std::string& supported = "/usr/share/i18n/SUPPORTED");

// The disk size below which there is no room for the system and its updates.
inline constexpr uint64_t kMinimumDiskSize = 16'000'000'000;

} // namespace installer
