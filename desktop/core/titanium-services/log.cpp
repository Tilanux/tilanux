// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "log.h"

namespace services {

const titanium::base::LogCategory &log()
{
    static const titanium::base::LogCategory category("titanium.services");
    return category;
}

} // namespace services
