// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tilanux::recovery {

// What APT tells a DPkg::Pre-Install-Pkgs hook that asked for version 3 of
// the hook protocol (apt.conf(5), "HOW APT CALLS DPKG"; written by
// pkgDPkgPM::SendPkgsInfo in apt-pkg/deb/dpkgpm.cc, the same in APT 3.0.3
// and 3.0.4, Debian trixie's). APT writes it to the file descriptor named
// by APT_HOOK_INFO_FD (standard input unless DPkg::Tools::Options::<program>::InfoFD
// says otherwise):
//
//   VERSION 3
//   <key>=<value>          one line per configuration option with a value
//   ...
//   <empty line>
//   <package action>       one line per package dpkg is about to act on
//   ...
//
// Configuration keys are full option names ("DPkg::Options::" for an
// unnamed list item, so a list is several lines with the same key), and in
// keys '=', '"', newline, '%', space, control and non-ASCII bytes are
// written as %xx (QuoteString in apt-pkg/contrib/strutl.cc); in values the
// same except '=' and '"'. A package action line has nine fields separated
// by single spaces:
//
//   name old-version old-arch old-multiarch op new-version new-arch new-multiarch action
//
// A missing version is "-" with architecture "-" and multi-arch "none"; op
// is '<' (upgrade or new installation), '>' (downgrade or removal) or '='
// (no version change); multi-arch is none, same, foreign or allowed; and
// action is the absolute path of the .deb being unpacked, **CONFIGURE**,
// **REMOVE**, or **ERROR** where APT has no absolute path for an archive it
// unpacks. The path is the last field and may contain spaces.

enum class PackageActionKind {
    Unpack,    // an archive is unpacked: installation, upgrade, downgrade, reinstallation
    Configure, // an unpacked package is configured
    Remove,    // a package is removed or purged
};

struct PackageAction
{
    std::string package;    // without an architecture qualifier
    std::string oldVersion; // "-" when not installed
    std::string newVersion; // "-" when not installed afterwards
    PackageActionKind kind = PackageActionKind::Unpack;
    std::string archive;    // Unpack only: the .deb, empty for **ERROR**

    bool operator==(const PackageAction&) const = default;
};

// The hook information APT writes is bounded by the configuration and the
// transaction; anything this large is not APT's.
inline constexpr std::size_t kMaximumAptHookPayloadBytes = 64 * 1024 * 1024;

struct AptHookPayload
{
    // Every configuration line, decoded, in APT's order.
    std::vector<std::pair<std::string, std::string>> configuration;
    // The package actions, in the order dpkg performs them. Empty when APT
    // runs dpkg for nothing but pending triggers.
    std::vector<PackageAction> actions;

    // The value of the option `name`, compared as APT does (ignoring
    // case); absent when APT has no value for it.
    std::optional<std::string> option(std::string_view name) const;
    // The items of the list option `name`, in order: the values of
    // "name::" (unnamed items) and of "name::<item>" (named items).
    std::vector<std::string> listItems(std::string_view name) const;
};

// Reads the payload strictly: it must start with "VERSION 3", every
// configuration line must be a well-encoded key=value, an option whose name
// has no unnamed (list item) component may appear only once (APT's
// configuration tree cannot hold it twice), the configuration must end
// with an empty line, every package action line must have the nine
// well-formed fields, and the text must end with a newline. Anything else
// is a failure, never a partial payload: the hook must not mistake a
// truncated or foreign input for "no package changes".
Outcome<AptHookPayload> parseAptHookPayload(std::string_view text);

// Reads `fd` to its end, at most kMaximumAptHookPayloadBytes. The
// descriptor stays open: it is the one APT handed this process.
Outcome<std::string> readAptHookInformation(int fd);

} // namespace tilanux::recovery
