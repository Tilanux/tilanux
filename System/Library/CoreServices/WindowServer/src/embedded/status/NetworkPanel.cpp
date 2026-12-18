// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "NetworkPanel.h"

#include <curl/curl.h>
#include "base/I18n.h"
#include "ui/TextField.h"

namespace tilanux::embedded {
using namespace std::chrono_literals;
using namespace ui;
using i18n::tr;
namespace nm = networkmanager;

namespace {
std::string checkInternet()
{
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    if (!curl)
        return tr("Could not start the connection test.");
    std::string body;
    auto receive = +[](char *data, size_t size, size_t count, void *context) -> size_t {
        auto &result = *static_cast<std::string *>(context);
        if (size != 1 || count > 1024 * 1024 - result.size())
            return 0;
        result.append(data, count);
        return count;
    };
    auto *handle = curl.get();
    if (curl_easy_setopt(handle, CURLOPT_URL, "https://deb.debian.org/debian/dists/trixie/InRelease")
        || curl_easy_setopt(handle, CURLOPT_TIMEOUT, 15L)
        || curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L)
        || curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, receive)
        || curl_easy_setopt(handle, CURLOPT_WRITEDATA, &body)
        || curl_easy_setopt(handle, CURLOPT_MAXFILESIZE, 1024L * 1024L))
        return tr("Could not configure HTTPS.");
    const auto result = curl_easy_perform(handle);
    long status = 0;
    if (result == CURLE_COULDNT_RESOLVE_HOST)
        return tr("DNS lookup failed. Check the network and DNS settings.");
    if (result == CURLE_PEER_FAILED_VERIFICATION || result == CURLE_SSL_CONNECT_ERROR)
        return tr("TLS verification failed. Check the firmware clock and network.");
    if (result != CURLE_OK)
        return tr("Download failed. Check the route and connection.");
    if (curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &status) || status != 200
        || !body.starts_with("-----BEGIN PGP SIGNED MESSAGE-----"))
        return tr("Unexpected response. Captive portals and proxies are unsupported.");
    return tr("DNS and HTTPS download succeeded from deb.debian.org.");
}

} // namespace

NetworkPanel::NetworkPanel()
{
    m_timeout.setSingleShot(true);
    m_timeout.onTimeout = [this] {
        if (!m_connecting.empty()) {
            m_handler.deactivateConnection({}, m_connecting);
            finishJoin(tr("Connection timed out. Check the password and DHCP server."));
        }
    };
    m_connections.push_back(m_networks.changed.connect([this] { refresh(); }));
    m_connections.push_back(m_client->changed.connect([this] { refresh(); }));
    // NM briefly enters NEED_AUTH even with a correct PSK. Observe
    // the device reason before its batched properties return to idle.
    if (auto *bus = m_client->bus()) {
        m_deviceState = bus->subscribe({nm::service, {}, nm::managerPath, nm::deviceInterface, "StateChanged", {}},
            [this](const base::dbus::Message &message) {
                uint32_t state = 0, previous = 0, reason = 0;
                if (m_connecting.empty() || message.path() != m_connecting || !message.read(state, previous, reason))
                    return;
                constexpr uint32_t needAuth = 60, noSecrets = 7, supplicantDisconnect = 8;
                if ((state == needAuth && reason == supplicantDisconnect)
                    || (state == nm::DeviceFailed && reason == noSecrets))
                    finishJoin(tr("Authentication failed. Check the Wi-Fi password."));
                else if (state == nm::DeviceFailed)
                    finishJoin(tr("Connection lost. Check the access point and IP configuration."));
            });
    }
}

void NetworkPanel::cancel()
{
    if (!m_connecting.empty() || m_check.isPending()) {
        m_check.cancel();
        if (!m_connecting.empty()) {
            m_handler.deactivateConnection({}, m_connecting);
            finishJoin(tr("Cancelled"));
        }
    }
}

void NetworkPanel::beginJoin(const std::string &device)
{
    m_connecting = device;
    m_timeout.start(50s);
    m_status = tr("Connecting…");
}

void NetworkPanel::finishJoin(const char *message)
{
    m_timeout.stop();
    m_connecting.clear();
    m_status = message;
    schedule();
}

void NetworkPanel::refresh()
{
    std::vector<std::string> active;
    for (const auto &device : m_client->devices()) {
        const auto type = m_client->deviceType(device);
        if (type != nm::DeviceWifi && type != nm::DeviceEthernet)
            continue;
        const auto state = m_client->deviceState(device);
        if (state == nm::DeviceActivated)
            active.push_back(m_client->activeConnection(device));
        if (device != m_connecting)
            continue;
        if (state == nm::DeviceActivated) {
            m_joined = device;
            finishJoin("");
        }
    }
    if (active != m_links) {
        m_links = std::move(active);
        m_check.cancel();
        m_testResult.clear();
        if (!m_joined.empty() && m_client->deviceState(m_joined) != nm::DeviceActivated)
            m_joined.clear();
    }
    schedule();
}

void NetworkPanel::join(const nm::NetworkItem &item, const std::string &password)
{
    m_joined.clear();
    if (item.connectionState == nm::ConnectionStatus::Activated) {
        m_handler.deactivateConnection(item.connectionPath, item.devicePath);
        m_status.clear();
    } else if (item.saved()) {
        beginJoin(item.devicePath);
        m_handler.activateConnection(item.connectionPath, item.devicePath, item.specificPath);
    } else {
        const auto ap = m_handler.wirelessNetwork(item.specificPath);
        if (!ap || ap->device != item.devicePath || ap->security != item.securityType || ap->name != item.name) {
            m_status = tr("Access point changed. Scan again.");
            joinPage(false);
            return;
        }
        beginJoin(item.devicePath);
        m_handler.addAndActivateConnection(item.devicePath, item.specificPath, password);
    }
    joinPage(false);
}

void NetworkPanel::wireless(List &list)
{
    list.label(m_selected.uniqueName);
    auto *password = list.addChild<TextField>();
    password->setEchoMode(TextField::EchoMode::Password);
    password->setMaximumLength(64);
    password->setAccessibleName(tr("Wi-Fi password"));
    auto *error = list.label(tr("Enter the Wi-Fi password."));
    password->onAccepted = [this, password, error] {
        if (!nm::wifi::pskValid(password->text())) {
            error->setText(tr("Use an 8–63 character password or a 64-digit hexadecimal key."));
            return;
        }
        join(m_selected, password->text());
        password->setText({});
    };
    list.action(tr("Join"), password->onAccepted);
    list.action(tr("Cancel"), [this] { joinPage(false); });
    password->setFocus();
}

void NetworkPanel::connectivity(List &list)
{
    if (!m_status.empty())
        list.label(m_status);
    else if (!m_joined.empty())
        list.label(tr("Connected. Test the Internet connection to check download access."));
    if (!m_testResult.empty())
        list.label(m_testResult);
    bool wired = false, wireless = false, connected = false;
    for (const auto &device : m_client->devices()) {
        const auto type = m_client->deviceType(device);
        if (type != nm::DeviceWifi && type != nm::DeviceEthernet)
            continue;
        const bool ethernet = type == nm::DeviceEthernet;
        const auto state = m_client->deviceState(device);
        wired |= ethernet;
        wireless |= !ethernet;
        connected |= state == nm::DeviceActivated;
        auto name = nm::variants::toString(m_client->property(device, nm::deviceInterface, "Interface"));
        list.label((ethernet ? tr("Ethernet  ") : tr("Wi-Fi  ")) + name + "  " +
            (state == nm::DeviceActivated ? tr("Connected") : state == nm::DeviceUnavailable
                ? tr("Unavailable") : state >= nm::DevicePrepare && state < nm::DeviceActivated
                ? tr("Connecting…") : tr("Disconnected")));
    }
    if (!wired && !wireless)
        list.label(m_client->ready() ? tr("Offline. No supported network adapter detected.") : tr("Waiting for NetworkManager…"));
    if (connected) {
        list.action(m_check.isPending() ? tr("Testing…") : tr("Test Internet connection"), [this] {
            m_status.clear();
            m_joined.clear();
            m_testResult.clear();
            m_check = base::ThreadPool::global().run(checkInternet, [this](std::string result) {
                m_testResult = std::move(result);
                schedule();
            });
            schedule();
        })->setEnabled(!m_check.isPending());
    }
    if (!m_connecting.empty()) {
        list.action(tr("Cancel connection"), [this] {
            m_handler.deactivateConnection({}, m_connecting);
            finishJoin(tr("Cancelled"));
        });
        return;
    }
    if (wired) {
        bool enabled = false;
        for (const auto &i : m_networks.items())
            enabled |= i.type == nm::ConnectionType::Wired && i.connectionState == nm::ConnectionStatus::Activated;
        list.action(enabled ? tr("Disconnect Ethernet") : tr("Connect Ethernet"),
                    [this, enabled] { m_handler.enableWired(!enabled); });
    }
    if (wireless) {
        const bool enabled = nm::variants::toBool(m_client->manager("WirelessEnabled"));
        list.action(enabled ? tr("Turn Wi-Fi off") : tr("Turn Wi-Fi on"),
                    [this, enabled] { m_handler.enableWireless(!enabled); });
        if (enabled)
            list.action(tr("Scan for networks"), [this] { m_handler.requestScan(); });
    }
    for (const auto &i : m_networks.items()) {
        if (i.connectionState == nm::ConnectionStatus::Activated)
            list.label(i.uniqueName + "   " + i.ipV4Address + "   " + i.ipV6Address +
                       tr("   Gateway  ") + i.gateway + tr("   DNS  ") + i.nameServer);
        if (i.type != nm::ConnectionType::Wireless)
            continue;
        const bool active = i.connectionState == nm::ConnectionStatus::Activated;
        list.action((active ? std::string(tr("Disconnect  ")) : "") + i.uniqueName + "    " +
                    i.securityTypeString + "    " + std::to_string(i.signal) + "%", [this, i, active] {
            if (active || i.saved() || i.securityType == nm::SecurityType::None || i.securityType == nm::SecurityType::Owe)
                join(i, {});
            else if (i.securityType == nm::SecurityType::WpaPsk || i.securityType == nm::SecurityType::Wpa2Psk
                     || i.securityType == nm::SecurityType::Sae) {
                m_selected = i;
                joinPage(true);
            } else {
                m_status = tr("Enterprise and legacy security are unsupported. Choose another network.");
                schedule();
            }
        });
    }
}

} // namespace tilanux::embedded
