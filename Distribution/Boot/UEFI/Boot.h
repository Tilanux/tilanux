// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.
#pragma once

#include "Release.h"

namespace tilanux::installation {
inline constexpr auto quietBoot = "quiet splash vt.global_cursor_default=0 systemd.show_status=auto";
inline const Path bootSource = "usr/lib/tilanux/boot";
inline const Path registration = "var/lib/tilanux/installation-association.json";
inline const Path variables = "/sys/firmware/efi/efivars";
inline const std::string globalVendor = "-8be4df61-93ca-11d2-aa0d-00e098032b8c";

bool enrollmentRequired();
void requestEnrollment(std::string pin);
void verifyTrust();
void installLoader(const Path &root, const ResolvedLayout &layout);
void installKernel(const Path &root, const ResolvedLayout &layout, const std::string &abi);
void removeKernel(const Path &root, const ResolvedLayout &layout, const std::string &abi);
void registerLoader(const ResolvedLayout &layout, bool fresh);
std::string recoveryEntry(const std::string &id, const Partition &part, bool candidate = false);
} // namespace tilanux::installation
