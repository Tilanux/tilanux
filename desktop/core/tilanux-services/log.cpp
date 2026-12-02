// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "log.h"

namespace services {

const tilanux::base::LogCategory &log()
{
    static const tilanux::base::LogCategory category("tilanux.services");
    return category;
}

} // namespace services
