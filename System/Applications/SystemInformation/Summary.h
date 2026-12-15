// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

namespace tilanux::system { struct SystemInfo; }
namespace tilanux::ui { class Window; }

// Without a snapshot, request hardware information on a worker.
void showSummary(tilanux::ui::Window& window, const tilanux::system::SystemInfo* info = nullptr);
