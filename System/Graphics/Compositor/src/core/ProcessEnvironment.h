// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TILANUX_CORE_PROCESS_ENVIRONMENT_H_
#define TILANUX_CORE_PROCESS_ENVIRONMENT_H_

#include <string>
#include <vector>

namespace tilanux {

std::vector<std::string> childEnvironment();

} // namespace tilanux

#endif // TILANUX_CORE_PROCESS_ENVIRONMENT_H_
