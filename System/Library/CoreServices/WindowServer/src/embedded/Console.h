// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <memory>
#include "ui/View.h"

namespace tilanux::input { class Seat; }
namespace tilanux::embedded {
using ContentFactory = std::unique_ptr<ui::View> (*)(input::Seat &);
// A single embedded surface on the active seat, without a client socket.
int console(const char *domain, const char *name, const char *wallpaper, ContentFactory content, void (*presented)());
}
