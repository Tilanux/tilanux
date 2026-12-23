// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_NOTIFICATION_NOTIFICATIONS_H_
#define TILANUX_SHELL_NOTIFICATION_NOTIFICATIONS_H_

#include <memory>
#include <string>

#include "base/DBus.h"
#include "base/Signal.h"
#include "Shells/Notifications/NotificationModels.h"
#include "Shells/Notifications/NotificationServer.h"
#include "Shells/Notifications/NotificationSettings.h"

#include "base/AppLauncher.h"

namespace tilanux::shell {

class Applications;
class TaskManager;

// Exports org.tilanux.Notification at /Notification, which Settings and the
// session call.
class Notifications
{
public:
    struct Files {
        std::string settings;
        std::string history;
        std::string images;

        static Files defaults();
    };

    // `launcher` starts a sender that has quit for an action on its
    // notification; may be null.
    Notifications(base::dbus::Connection *bus, Applications &applications, TaskManager *tasks,
                  Files files = Files::defaults(), base::ApplicationLauncher *launcher = nullptr);
    ~Notifications();

    Notifications(const Notifications &) = delete;
    Notifications &operator=(const Notifications &) = delete;

    // org.freedesktop.Notifications, then org.tilanux.Notification.
    bool registerServices();

    NotificationSettings &settings() { return m_settings; }
    NotificationHistory &history() { return m_history; }
    NotificationBanners &banners() { return m_banners; }

private:
    base::dbus::Connection *m_bus;
    NotificationSettings m_settings;
    NotificationServer m_server;
    NotificationHistory m_history;
    NotificationBanners m_banners;
    std::unique_ptr<base::dbus::Object> m_object;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_NOTIFICATION_NOTIFICATIONS_H_
