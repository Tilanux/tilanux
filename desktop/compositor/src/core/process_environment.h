// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TITANIUM_CORE_PROCESS_ENVIRONMENT_H_
#define TITANIUM_CORE_PROCESS_ENVIRONMENT_H_

#include <string>
#include <vector>

namespace titanium {

std::vector<std::string> childEnvironment();

} // namespace titanium

#endif // TITANIUM_CORE_PROCESS_ENVIRONMENT_H_
