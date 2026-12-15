// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/DBusTypes.h"

#include <cstdint>
#include <string>
#include <tuple>

// (ii): stream position and size in the compositor coordinate space.
using IntPair = std::tuple<int32_t, int32_t>;

// (ua{sv}): a PipeWire node id and its stream properties.
using StreamInfo = std::tuple<uint32_t, tilanux::base::dbus::VariantMap>;

// (suv): vendor, format version and private data of a restorable selection.
using RestoreData = std::tuple<std::string, uint32_t, tilanux::base::dbus::Variant>;
