// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

namespace tilanux::base::installation_shell {

// The Installation shell's interface on the installation session's bus,
// published only by a compositor started with --role installation. It
// launches an installation utility into the utility stack above the
// installer's window, through an activation token the compositor issues for
// that stack and gives to no one else.
//
//   launchUtility(s id) -> (b started)
//
// `id` is kDiskUtility or kTerminal. The reply tells whether the session
// runtime started it. Only the verified installer is answered: the owner of
// org.tilanux.InstallerWindow whose process runs /usr/bin/tilanux-installer.
// Any other caller gets kAccessDenied, an unknown `id` kInvalidArgs. A caller
// that is refused has no other way into the stack: an ordinary activation
// token never places a window there.
inline constexpr char kService[] = "org.tilanux.InstallationShell";
inline constexpr char kPath[] = "/InstallationShell";
inline constexpr char kInterface[] = "org.tilanux.InstallationShell";
inline constexpr char kLaunchUtility[] = "launchUtility";

inline constexpr char kDiskUtility[] = "tilanux-disk-utility";
inline constexpr char kTerminal[] = "tilanux-terminal";

inline constexpr char kAccessDenied[] = "org.freedesktop.DBus.Error.AccessDenied";
inline constexpr char kInvalidArgs[] = "org.freedesktop.DBus.Error.InvalidArgs";

} // namespace tilanux::base::installation_shell
