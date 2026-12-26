// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/DBusTypes.h"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

// The system payload is the installed system's SquashFS image, built from its
// own package selection and carried on the installation medium beside, never
// inside, the installation environment's image. The service deploys it as
// data after checking it against the medium's payload manifest.
//
// Both lie below the medium's root, outside /live, which live-boot mounts.
inline constexpr char kPayloadOnMedium[] = "/system/filesystem.squashfs";
inline constexpr char kManifestOnMedium[] = "/system/payload.manifest";

// The payload manifest, system/payload.manifest, written by the image
// builder. The format, exactly:
//
//   - UTF-8 text of at most kManifestMaximumSize bytes, no NUL, no '\r'.
//   - Only lines of the form key=value, each ended by '\n' (the last too). No
//     blank lines, no comments, no spaces around '=' or at either end. The
//     value is everything after the first '='.
//   - Each of these keys exactly once, in any order, and no other key:
//       sha256=<the payload's SHA-256, 64 lower-case hexadecimal digits>
//       bytes=<the payload's size in bytes: decimal digits, no sign, no
//              leading zero, greater than 0, at most 2^64 - 1>
//       kernel_package=<the Debian kernel package the payload installs, such
//                      as linux-image-6.12.43+deb13-amd64: a Debian package
//                      name, [a-z0-9][a-z0-9+.-]+>
//       kernel_version=<that package's Debian version, such as 6.12.43-1:
//                      [0-9A-Za-z.+~:-]+ starting with a digit>
//       revision=<the source commit the payload was built from, 40
//                lower-case hexadecimal digits>
//
// For example:
//
//   sha256=3f5c...e1 (64 digits)
//   bytes=2684354560
//   kernel_package=linux-image-6.12.43+deb13-amd64
//   kernel_version=6.12.43-1
//   revision=ed641ea8... (40 digits)
//
// The manifest travels on the same medium as the payload, so it detects a
// damaged or incomplete medium, not one rewritten on purpose; the medium's own
// published checksum covers that.
struct PayloadManifest
{
    std::string sha256;
    uint64_t bytes = 0;
    std::string kernelPackage;
    std::string kernelVersion;
    std::string revision;
};

// Larger than any valid manifest; a bigger file is not one.
inline constexpr size_t kManifestMaximumSize = 4096;

// Empty when `text` is a manifest in the format above, which then fills
// `manifest`; otherwise what is wrong with it. Nothing is trusted: every key,
// value and line is checked.
std::string parsePayloadManifest(std::string_view text, PayloadManifest& manifest);

// parsePayloadManifest() of the regular file at `path`, read up to
// kManifestMaximumSize bytes.
std::string readPayloadManifest(const std::string& path, PayloadManifest& manifest);

// Opens the payload, a regular file, for reading. The descriptor is what is
// verified and then extracted, so a path that comes to name another file in
// between changes neither.
std::string openPayload(const std::string& path, tilanux::base::dbus::UnixFd& payload);

// Empty when the open payload `fd` is exactly manifest.bytes long and its
// SHA-256 is manifest.sha256; otherwise how it differs. Reads the whole file
// from its start in fixed-size pieces, so memory use does not grow with it.
// `progress` gets the fraction read, each time it reaches a further percent.
std::string verifyPayload(int fd, const PayloadManifest& manifest, const std::function<void(double)>& progress = {});
