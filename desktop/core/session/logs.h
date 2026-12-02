// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/logging.h"

inline const titanium::base::LogCategory& sessionLog()
{
    static const titanium::base::LogCategory category("titanium.session");
    return category;
}
