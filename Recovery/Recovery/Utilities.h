// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.
#pragma once

#include <memory>
#include "ui/View.h"

namespace tilanux::input {
class Seat;
}
namespace tilanux::recovery {
std::unique_ptr<ui::View> utilities(input::Seat &seat);
}
