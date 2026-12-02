// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TITANIUM_AUTH_STATUS_H
#define TITANIUM_AUTH_STATUS_H

#include <memory>
#include <vector>

#include "base/signal.h"
#include "shell/menubar/bar_item.h"

namespace titanium::powerprofiles {
class PowerProfiles;
} // namespace titanium::powerprofiles

namespace titanium::shell {
class Battery;
class StatusIcon;
class WirelessStatus;
} // namespace titanium::shell

namespace titanium::auth {

class AuthStatus final : public ui::View, public shell::BarContext
{
public:
    static constexpr double kHeight = 32;

    // At the login screen there is no session bus: the battery comes from
    // UPower directly.
    explicit AuthStatus(bool login);
    ~AuthStatus() override;

    void setLightContents(bool light);
    bool lightContents() const override { return m_lightContents; }

    // 0 when neither shows.
    double preferredWidth() const;

    shell::StatusIcon *networkIcon() const { return m_network; }
    shell::StatusIcon *batteryIcon() const { return m_battery; }

protected:
    void layout() override;

private:
    void updateBattery();
    void updateNetwork();
    // Right to left.
    std::vector<shell::StatusIcon *> shownIcons() const;

    std::unique_ptr<shell::Battery> m_batteryStatus;
    std::unique_ptr<powerprofiles::PowerProfiles> m_powerProfiles;
    std::unique_ptr<shell::WirelessStatus> m_wirelessStatus;
    shell::StatusIcon *m_network = nullptr;
    shell::StatusIcon *m_battery = nullptr;
    bool m_lightContents = false;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace titanium::auth

#endif // TITANIUM_AUTH_STATUS_H
