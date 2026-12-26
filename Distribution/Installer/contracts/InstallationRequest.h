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
#include <string_view>

namespace installer {

inline constexpr char kService[] = "org.tilanux.Installer";
inline constexpr char kPath[] = "/org/tilanux/Installer";
inline constexpr char kInterface[] = "org.tilanux.Installer";

// The stages Progress names, in order. In "verify" the service checks the
// medium's system payload; nothing is written to the destination before it ends.
inline constexpr char kStageVerify[] = "verify";
inline constexpr char kStagePrepare[] = "prepare";
inline constexpr char kStageCopy[] = "copy";
inline constexpr char kStageConfigure[] = "configure";
inline constexpr char kStageBootloader[] = "bootloader";
inline constexpr char kStageFinish[] = "finish";

// Install requires an explicit mode and the snapshot the user reviewed. It
// carries no account, password, picture, host name, time zone or installed-
// system language: personalisation happens once, in the Setup Assistant of the
// installed system. Nor does it name the system payload or its digest: the
// service runs as root and takes both from its own configuration and the
// medium's manifest, never from a client.
struct Options
{
    std::string disk;
    // The installer's own language and keyboard choices, recorded only as
    // preselection hints for the Setup Assistant; the service applies neither
    // to the target. Empty when not chosen. languageHint is a locale such as
    // "de_DE.UTF-8"; keyboardHint an XKB layout with an optional variant,
    // "us" or "fr+oss", the form the setup state records.
    std::string languageHint;
    std::string keyboardHint;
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

// An XKB layout name, optionally followed by '+' and a variant name, such as
// "us", "de+nodeadkeys" or "us+dvorak-alt-intl": lower-case letters, digits,
// and '_' (and '-' in the variant), the layout starting with a letter. Used to
// validate the keyboard hint. Variant names contain '-', so '+' separates.
bool isValidKeyboardLayout(std::string_view layout);

// The disk size below which there is no room for the system and its updates.
inline constexpr uint64_t kMinimumDiskSize = 16'000'000'000;

} // namespace installer
