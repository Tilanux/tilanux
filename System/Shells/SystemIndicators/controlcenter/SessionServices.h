// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TILANUX_SHELL_CONTROLCENTER_SESSION_SERVICES_H_
#define TILANUX_SHELL_CONTROLCENTER_SESSION_SERVICES_H_

#include <memory>

#include "Shells/SystemIndicators/controlcenter/ControlCenterServices.h"

namespace tilanux::shell {

class NotificationSettings;
class Shell;
class MenuBar;

// `notifications` may be null.
std::unique_ptr<ControlCenterServices> createSessionServices(Shell *shell, MenuBar &menuBar,
                                                             NotificationSettings *notifications);

} // namespace tilanux::shell

#endif // TILANUX_SHELL_CONTROLCENTER_SESSION_SERVICES_H_
