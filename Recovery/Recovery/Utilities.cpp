// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Utilities.h"
#include "Installation.h"
#include "ui/CheckBox.h"
#include <optional>
#include <set>

#include <algorithm>
#include <curl/curl.h>
#include <fstream>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include "Session.h"
#include "TerminalView.h"
#include "base/I18n.h"
#include "base/ThreadPool.h"
#include "input/Seat.h"
#include "tilanux/networkmanager/Client.h"
#include "tilanux/networkmanager/Handler.h"
#include "tilanux/networkmanager/NetworkModel.h"
#include "tilanux/networkmanager/Variants.h"
#include "tilanux/networkmanager/WifiUtils.h"
#include "tilanux/udisks/Bus.h"
#include "tilanux/udisks/Model.h"
#include "tilanux/udisks/Operations.h"
#include "tilanux/upower/BatteryStatus.h"
#include "ui/Button.h"
#include "ui/ImageView.h"
#include "ui/Icon.h"
#include "ui/Label.h"
#include "ui/Painter.h"
#include "ui/ScrollView.h"
#include "ui/TextField.h"
#include "ui/Theme.h"
#include "ui/Window.h"

namespace tilanux::recovery {
namespace {
using namespace std::chrono_literals;
using namespace ui;
using i18n::tr;
namespace nm = networkmanager;

enum class Page { Home, Installation, About, Disks, Volume, Console, Diagnostics, Network, Join, Input, Restart, Shutdown };

std::string progressText(const std::string &message)
{
    // The backend includes real package names and measured byte counts.
    // Only translate the fixed operation, never data supplied by a disk.
    if (message == "Revalidating signed payload and target")
        return tr("Revalidating signed payload and target");
    if (message == "Writing confirmed GPT and creating Recovery")
        return tr("Writing confirmed GPT and creating Recovery");
    if (message == "Storage authorized")
        return tr("Storage authorized");
    if (message == "Replacing System")
        return tr("Replacing System");
    if (message == "Extracting System")
        return tr("Extracting System");
    if (message == "System verified")
        return tr("System verified");
    if (message == "Transferring Recovery package before Data erasure")
        return tr("Transferring Recovery package before Data erasure");
    if (message == "Data erasure authorized")
        return tr("Data erasure authorized");
    if (message == "Reusing reformatted Data")
        return tr("Reusing reformatted Data");
    if (message == "Data formatted")
        return tr("Data formatted");
    if (message == "Configuring System")
        return tr("Configuring System");
    if (message == "Deploying Recovery")
        return tr("Deploying Recovery");
    if (message == "Publishing boot files")
        return tr("Publishing boot files");
    if (message == "Verifying associations")
        return tr("Verifying associations");
    if (message == "complete")
        return tr("complete");
    if (message == "Checking authorized package repositories")
        return tr("Checking authorized package repositories");
    if (message == "Package indexes unavailable")
        return tr("Package indexes unavailable");
    if (message.starts_with("Installing additional package "))
        return tr("Installing additional package ") + message.substr(30);
    if (message.starts_with("Package not available "))
        return tr("Package not available ") + message.substr(22);
    if (message.starts_with("Downloading "))
        return tr("Downloading ") + message.substr(12);
    if (message == "Verifying signed installation files")
        return tr("Verifying signed installation files");
    if (message == "Checking System archive paths and metadata")
        return tr("Checking System archive paths and metadata");
    if (message == "Preparing dedicated EFI and Recovery entries")
        return tr("Preparing dedicated EFI and Recovery entries");
    if (message.starts_with("Installing "))
        return tr("Installing ") + message.substr(11);
    return message;
}

class Wordmark final : public ImageView
{
public:
    Wordmark() : ImageView("/usr/share/tilanux/wordmark.png")
    {
        setFillMode(FillMode::PreserveAspectFit);
        setAccessibleName("Tilanux");
    }
    double heightForWidth(double) const override { return 40; }
};

class ListButton final : public Button
{
public:
    ListButton(std::string text, const char *icon) : Button(std::move(text))
    {
        if (icon)
            m_icon = addChild<ThemeIcon>(icon, 24);
    }
    void layout() override
    {
        Button::layout();
        if (m_icon)
            m_icon->setGeometry({Theme::current().largeSpacing, (geometry().height - 24) / 2, 24, 24});
    }
    void focusIn(FocusReason reason) override
    {
        Button::focusIn(reason);
        if (reason == FocusReason::Keyboard && parent()) {
            if (auto *scroll = dynamic_cast<ScrollView *>(parent()->parent()))
                scroll->ensureVisible(geometry());
        }
    }
private:
    ThemeIcon *m_icon = nullptr;
};

class List final : public View
{
public:
    explicit List(bool popup = false) : m_popup(popup) {}
    AccessibleRole accessibleRole() const override { return AccessibleRole::List; }
    void paint(Painter &painter) override
    {
        if (m_popup) {
            const auto &theme = Theme::current();
            painter.fillRoundedRect(localRect(), theme.menuRadius, theme.background);
            painter.strokeRoundedRect(localRect(), theme.menuRadius, theme.border);
        }
    }
    bool keyPress(const KeyEvent &event) override
    {
        if (event.key != XKB_KEY_Up && event.key != XKB_KEY_Down && (!m_popup || event.key != XKB_KEY_Tab))
            return false;
        const auto &items = children();
        auto it = std::find_if(items.begin(), items.end(), [](const auto &item) { return item->hasFocus(); });
        if (it == items.end())
            return false;
        for (size_t i = 0; i < items.size(); ++i) {
            if (event.key == XKB_KEY_Down || (event.key == XKB_KEY_Tab && !(event.modifiers & ShiftModifier))) {
                if (++it == items.end())
                    it = items.begin();
            } else {
                if (it == items.begin())
                    it = items.end();
                --it;
            }
            if ((*it)->acceptsFocus() && (*it)->isEnabled()) {
                (*it)->setFocus(FocusReason::Keyboard);
                break;
            }
        }
        return true;
    }
    double heightForWidth(double width) const override { return position(width, false); }
    void layout() override { position(geometry().width, true); }
    Label *label(std::string text)
    {
        auto *value = addChild<Label>(std::move(text));
        value->setWrap(true);
        return value;
    }
    Button *action(std::string text, std::function<void()> clicked, const char *icon = nullptr)
    {
        auto *button = addChild<ListButton>(std::move(text), m_popup ? nullptr : icon);
        button->onClicked = std::move(clicked);
        return button;
    }
private:
    bool m_popup;
    double position(double width, bool apply) const
    {
        const double gap = Theme::current().mediumSpacing;
        double y = gap;
        for (auto &child : children()) {
            const double h = std::max(child->acceptsFocus() ? 36. : 20., child->heightForWidth(width - 2 * gap));
            if (apply)
                child->setGeometry({gap, y, width - 2 * gap, h});
            y += h + gap;
        }
        return y;
    }
};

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

class Utilities final : public View
{
public:
    explicit Utilities(input::Seat &seat) : m_seat(seat)
    {
        m_app = bar(tr("Recovery"), [this] { menu(true); });
        m_tools = bar(tr("Utilities"), [this] { menu(false); });
        m_network = bar(tr("Network"), [this] { show(Page::Network); });
        m_input = bar(tr("Input"), [this] { show(Page::Input); });
        m_charge = addChild<Label>();
        m_title = addChild<Label>();
        m_title->setWeight(650);
        m_title->setFontSize(21);
        m_close = addChild<Button>(tr("Done"), Button::Style::Inline);
        m_close->onClicked = [this] { back(); };
        m_scroll = addChild<ScrollView>();
        m_terminal = addChild<term::TerminalView>();
        m_terminal->setAccessibleName(tr("Restricted Terminal"));
        m_terminal->setColorScheme("TokyoNight");
        m_terminal->setTerminalFont("monospace", 11);
        m_menu = addChild<List>(true);
        m_menu->setVisible(false);
        m_refresh.setSingleShot(true);
        m_refresh.onTimeout = [this] { build(); };
        m_timeout.setSingleShot(true);
        m_timeout.onTimeout = [this] {
            if (!m_connecting.empty()) {
                m_handler.deactivateConnection({}, m_connecting);
                finishJoin(tr("Connection timed out. Check the password and DHCP server."));
            }
        };
        m_connections.push_back(m_disks.changed.connect([this] {
            if (m_page == Page::Disks || m_page == Page::Volume)
                schedule();
        }));
        m_connections.push_back(m_networks.changed.connect([this] { networkChanged(); }));
        m_connections.push_back(m_client->changed.connect([this] { networkChanged(); }));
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
        m_connections.push_back(m_battery.chargePercentChanged.connect([this] { battery(); }));
        m_connections.push_back(m_battery.availableChanged.connect([this] { battery(); }));
        m_install.connect(base::dbus::Connection::system(), [this] {
            if (!m_inspected && m_install.stage() == "idle" && m_install.failure.empty()) {
                m_inspected = true;
                m_install.send("Inspect");
            }
            if (m_page == Page::Installation || m_page == Page::Home)
                schedule();
        });
        battery();
        networkChanged();
        build();
    }

    ~Utilities() override { m_terminal->setSession(nullptr); }

private:
    Button *bar(const char *text, std::function<void()> action)
    {
        auto *button = addChild<Button>(text, Button::Style::Inline);
        button->onClicked = std::move(action);
        return button;
    }
    void battery()
    {
        m_charge->setText(m_battery.isAvailable() ? std::to_string(m_battery.chargePercent()) + "%" : "");
        requestLayout();
    }
    void schedule() { m_refresh.start(0ms); }
    void show(Page page)
    {
        dismissMenu();
        if (page == Page::Disks)
            m_health.clear();
        if (page == Page::Restart || page == Page::Shutdown)
            m_previous = m_page;
        m_page = page;
        m_scroll->setScrollPosition({});
        schedule();
    }
    void dismissMenu()
    {
        m_menu->setVisible(false);
        m_scroll->setEnabled(true);
        m_terminal->setEnabled(true);
        m_close->setEnabled(true);
    }
    bool acceptsPointer() const override { return true; }
    void pointerPress(const PointerEvent &) override
    {
        if (m_menu->isVisible())
            back();
    }
    void back()
    {
        if (m_menu->isVisible()) {
            dismissMenu();
            (m_application ? m_app : m_tools)->setFocus(FocusReason::Keyboard);
            requestPaint();
        } else if (m_page == Page::Restart || m_page == Page::Shutdown)
            show(m_previous);
        else if (m_page == Page::Installation) {
            if (m_install.active()) {
                if (m_install.stage() != "writing" && m_install.stage() != "cancelling")
                    m_install.send("Cancel", m_install.id());
                m_selectedTarget.reset();
                return;
            }
            m_selectedTarget.reset();
            show(Page::Home);
        } else if (m_page == Page::Volume)
            show(Page::Disks);
        else if (m_page == Page::Join)
            show(Page::Network);
        else
            show(Page::Home);
    }

    void tools(List &list)
    {
        list.action(tr("Disk Utility"), [this] { show(Page::Disks); }, "gnome-disks");
        list.action(tr("Terminal"), [this] { show(Page::Console); }, "utilities-terminal");
        list.action(tr("System Information"), [this] { show(Page::Diagnostics); }, "dialog-information");
    }

    void menu(bool application)
    {
        if (m_menu->isVisible() && m_application == application) {
            back();
            return;
        }
        m_application = application;
        m_scroll->setEnabled(false);
        m_terminal->setEnabled(false);
        m_close->setEnabled(false);
        takeChild(m_menu);
        m_menu = addChild<List>(true);
        if (application) {
            m_menu->action(tr("About Recovery"), [this] { show(Page::About); });
            m_menu->action(tr("Restart…"), [this] { show(Page::Restart); });
            m_menu->action(tr("Shut Down…"), [this] { show(Page::Shutdown); });
        } else
            tools(*m_menu);
        m_menu->children().front()->setFocus(FocusReason::Keyboard);
        requestLayout();
        requestPaint();
    }

    void volumes(List &list)
    {
        if (!m_disks.isReady()) {
            list.label(tr("Waiting for UDisks…"));
            return;
        }
        if (m_page == Page::Volume) {
            const auto *item = m_disks.object(m_volume);
            if (!item || !item->block || item->block->deviceNumber != m_device) {
                list.label(tr("The selected volume is no longer available."));
                return;
            }
            const auto &b = *item->block;
            list.label(b.device + "   " + std::to_string(b.size) + tr(" bytes"));
            list.label(b.idType + "   " + b.idLabel + "   " + b.idUuid);
            if (item->partition)
                list.label("PARTUUID   " + item->partition->uuid);
            if (item->partitionTable)
                list.label(item->partitionTable->type);
            if (item->encrypted)
                list.label(tr("Encrypted volume. Contents remain locked."));
            if (const auto *drive = m_disks.object(b.drive); drive && drive->drive) {
                list.label(drive->drive->vendor + " " + drive->drive->model + "  " + drive->drive->connectionBus);
                if (drive->ata && drive->ata->smartUpdated)
                    list.label(drive->ata->smartFailing ? tr("SMART failure") : tr("SMART passed"));
                else if (drive->nvme && drive->nvme->smartUpdated)
                    list.label(drive->nvme->smartCriticalWarning.empty() ? tr("No NVMe critical warnings") : tr("NVMe critical warning"));
                else
                    list.label(tr("Health information unavailable"));
                if ((drive->ata && drive->ata->smartEnabled) || drive->nvme) {
                    list.action(tr("Refresh drive health"), [this, path = b.drive] {
                        m_storage.smartUpdate(path, [this, path](const udisks::Result &result) {
                            const auto *current = m_disks.object(m_volume);
                            if (m_page != Page::Volume || !current || !current->block || current->block->drive != path)
                                return;
                            m_health = result.ok() ? tr("Health data refreshed.") : tr("Could not read drive health.");
                            schedule();
                        });
                    });
                    if (!m_health.empty())
                        list.label(m_health);
                }
            }
            return;
        }
        list.label(tr("Select a disk or partition for read-only inspection."));
        for (const auto &[path, item] : m_disks.objects()) {
            if (!item.block || !item.block->size)
                continue;
            const auto &b = *item.block;
            list.action(b.device + "    " + b.idType + "    " + std::to_string(b.size >> 20) + " MiB",
                [this, path, device = b.deviceNumber] {
                    m_volume = path;
                    m_device = device;
                    show(Page::Volume);
                });
        }
        if (list.children().size() == 1)
            list.label(tr("No disks detected."));
    }

    void console()
    {
        m_terminal->setEnabled(true);
        m_session = std::make_unique<term::Session>();
        m_terminal->setSession(m_session.get());
        m_session->setScrollbackLines(2000);
        // A bare executable fails closed if unavailable. No host bus, seat,
        // machine configuration, device nodes, network or other process tree.
        m_session->setCommand({"bwrap", "--die-with-parent", "--unshare-all", "--unshare-user", "--disable-userns",
            "--clearenv", "--setenv", "PATH", "/usr/bin:/usr/sbin", "--setenv", "TERM", "xterm-256color",
            "--setenv", "LANG", "C.UTF-8", "--setenv", "HOME", "/tmp", "--ro-bind", "/usr", "/usr",
            "--symlink", "usr/bin", "/bin", "--symlink", "usr/lib", "/lib", "--symlink", "usr/lib64", "/lib64",
            "--dev", "/dev", "--size", "16777216", "--tmpfs", "/tmp",
            "--chdir", "/tmp", "--", "/bin/sh", "-i"});
        m_finished = m_session->finished.connect([this] {
            // Keep the PTY's last output visible, including sandbox errors.
            m_title->setText(tr("Terminal closed"));
            m_terminal->setEnabled(false);
            m_close->setFocus(FocusReason::Keyboard);
        });
        m_session->start();
        if (!m_session->isRunning()) {
            m_error = tr("The restricted terminal could not start.");
            show(Page::Diagnostics);
            return;
        }
        m_terminal->setFocus();
    }

    void beginJoin(const std::string &device)
    {
        m_connecting = device;
        m_timeout.start(50s);
        m_status = tr("Connecting…");
    }

    void finishJoin(const char *message)
    {
        m_timeout.stop();
        m_connecting.clear();
        m_status = message;
        if (m_page == Page::Network)
            schedule();
    }

    void networkChanged()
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
        m_network->setText(m_links.empty() ? tr("Network") : tr("Connected"));
        if (m_page == Page::Network || m_page == Page::Diagnostics)
            schedule();
    }

    void join(const nm::NetworkItem &item, const std::string &password)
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
                show(Page::Network);
                return;
            }
            beginJoin(item.devicePath);
            m_handler.addAndActivateConnection(item.devicePath, item.specificPath, password);
        }
        show(Page::Network);
    }

    void wireless(List &list)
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
        list.action(tr("Cancel"), [this] { back(); });
        password->setFocus();
    }

    void connectivity(List &list)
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
                    if (m_page == Page::Network)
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
                    show(Page::Join);
                } else {
                    m_status = tr("Enterprise and legacy security are unsupported. Choose another network.");
                    schedule();
                }
            });
        }
    }

    void installationPage(List &list)
    {
        const auto &state = m_install.state;
        const auto stage = m_install.stage();
        m_title->setText(tr("Installation"));
        const auto size = [](uint64_t bytes) { return std::to_string(bytes >> 20) + " MiB"; };
        const auto drive = [&](const auto &item) {
            return item.value("model", "") + " " + item.value("drive", "") + " " + item.value("identifier", "")
                + " · " + size(item.at("bytes"));
        };
        if (!m_install.failure.empty())
            list.label(m_install.failure);
        if (stage == "complete") {
            list.label(tr("Installation verified. Remove external media before restarting."));
            if (state.contains("remaining") && !state.at("remaining").empty()) {
                list.label(tr("These packages still need installation. The complete list is saved in /var/lib/tilanux/previous-packages.json."));
                std::string names;
                for (const auto &item : state.at("remaining")) {
                    if (names.size() >= 512) {
                        names += "…";
                        break;
                    }
                    names += item.get<std::string>() + " ";
                }
                list.label(names);
            }
            list.action(tr("Restart"), [this] { show(Page::Restart); });
            return;
        }
        if (stage == "failed" || stage == "idle" || stage == "targets") {
            if (state.value("incomplete", false))
                list.label(tr("Installation may be incomplete. Inspect the recorded stage before retrying."));
            if (stage == "targets") {
                const auto &targets = state.at("targets");
                if (m_selectedTarget && *m_selectedTarget < targets.size()) {
                    const auto &item = targets.at(*m_selectedTarget);
                    list.label(drive(item));
                    const auto retry = item.value("retry", "");
                    const bool reinstall = item.at("existing") && retry != "Fresh";
                    m_title->setText(reinstall ? tr("Reinstall Tilanux") : tr("Install Tilanux"));
                    if (!retry.empty()) {
                        const auto policy = retry == "CleanInstallation" ? tr("Clean installation")
                            : retry == "Fresh" ? tr("Install Tilanux") : tr("Preserve user data");
                        list.label(std::string(tr("Interrupted operation  ")) + policy + " · " + progressText(item.value("stage", "")));
                    }
                    if (reinstall) {
                        list.label(item.at("installation"));
                        auto *check = list.addChild<CheckBox>(tr("Preserve user data"));
                        check->setChecked(m_preserve);
                        check->setEnabled(!item.at("dataFormatted").get<bool>());
                        check->onToggled = [this](bool enabled) {
                            m_preserve = enabled;
                            schedule();
                        };
                        if (!retry.empty() && retry != (m_preserve ? "PreserveUserData" : "CleanInstallation")) {
                            list.label(tr("Select the recorded policy to retry. Erased data cannot be restored."));
                            return;
                        }
                        if (item.at("dataFormatted").get<bool>())
                            list.label(tr("Data has already been formatted. The previous accounts and files cannot be restored. Retry will reuse the new Data volume."));
                        else if (m_preserve)
                            list.label(tr("Keep personal files and supported accounts and preferences. System software is replaced. Some applications and drivers may need reinstallation."));
                        else
                            list.label(tr("Clean installation removes all accounts, personal files, applications and settings on this Tilanux installation."));
                    } else {
                        list.label(tr("Create dedicated EFI, System, Data and Recovery volumes in the selected free space."));
                    }
                    list.action(tr("Review plan"), [this, reinstall] {
                        m_install.send("Plan", m_install.id(), *m_selectedTarget,
                            std::string(!reinstall ? "Fresh" : m_preserve ? "PreserveUserData" : "CleanInstallation"));
                    });
                    return;
                }
                for (uint32_t i = 0; i < targets.size(); ++i) {
                    const auto &item = targets.at(i);
                    const auto scope = item.at("existing").get<bool>() ? item.value("installation", "")
                        : size(item.at("available")) + " @ " + size(item.at("start"));
                    list.label(drive(item) + " · " + scope);
                    list.action(item.at("existing").get<bool>() ? tr("Reinstall Tilanux") : tr("Install Tilanux"), [this, i] {
                        m_software.clear();
                        m_selectedTarget = i;
                        m_preserve = !m_install.state.at("targets").at(i).at("dataFormatted").get<bool>();
                        show(Page::Installation);
                    });
                }
                if (targets.empty())
                    list.label(tr("No verified installation or eligible free space found."));
            }
            if (!state.value("detail", "").empty())
                list.label(state.value("detail", ""));
            list.action(tr("Inspect disks"), [this] {
                m_selectedTarget.reset();
                m_install.send("Inspect");
            });
            return;
        }
        const bool critical = stage == "writing" || stage == "cancelling";
        if (stage == "planned" || stage == "review" || stage == "erase") {
            const auto &plan = state.at("plan");
            const auto &roles = plan.at("roles");
            const bool erased = plan.at("dataFormatted").get<bool>();
            const bool clean = plan.at("policy") == "CleanInstallation";
            const bool fresh = plan.at("policy") == "Fresh";
            const bool online = plan.at("online").get<bool>();
            m_title->setText(clean ? tr("Erase and Install") : fresh ? tr("Install Tilanux") : tr("Reinstall Tilanux"));
            list.label(drive(plan) + " " + plan.value("installation", ""));
            if (stage == "erase") {
                list.label(erased ? tr("Data was already formatted. Back up important files. System will be formatted again. Setup will start again.")
                                  : tr("Back up important files. System and Data will be formatted. Their contents will not be retained. Setup will start again."));
                list.label("System  " + roles[1].value("id", "") + "\nData  " + roles[2].value("id", ""));
                list.label(tr("The dedicated EFI and Recovery volumes are reused. Other operating systems remain untouched."));
            } else {
                list.label(plan.value("release", "") + " · " + size(plan.at("payload"))
                           + (online ? tr(" online staging on Data") : tr(" offline media")));
                std::string layout;
                const char *labels[] = {"EFI", "System", "Data", "Recovery"};
                for (size_t i = 0; i < 4; ++i) {
                    const auto &role = roles[i];
                    layout += std::string(labels[i]) + " " + size(role.at("bytes")) + " @ " + size(role.at("start"))
                        + (fresh || i == 1 || (clean && !erased && i == 2) ? tr(" format") : tr(" reuse")) + "\n";
                }
                list.label(layout);
                if (plan.contains("free"))
                    list.label(std::string(tr("Available EFI, Data and Recovery space  ")) + size(plan["free"][0])
                               + " · " + size(plan["free"][1]) + " · " + size(plan["free"][2]));
                if (erased)
                    list.label(tr("Data has already been formatted. The previous accounts and files cannot be restored. Retry will reuse the new Data volume."));
                else if (clean)
                    list.label(tr("All existing accounts, applications, settings and personal files will be removed."));
                if (stage == "review" && !clean && !fresh) {
                    list.label(plan.value("restored", false) ? tr("Validated accounts will be restored.")
                        : tr("Keep existing files and numeric owners. Identity reconciliation will be required."));
                    const auto extras = plan.at("additions").get<size_t>();
                    if (extras) {
                        list.label(std::to_string(extras) + tr(" additional packages will be listed for reinstallation."));
                        if (online && !plan.at("offers").empty()) {
                            list.label(tr("Select optional software to reinstall with APT from trusted repositories."));
                            for (const auto &item : plan.at("offers")) {
                                const auto package = item.get<std::string>();
                                auto *choice = list.addChild<CheckBox>(package);
                                choice->setChecked(m_software.contains(package));
                                choice->onToggled = [this, package](bool checked) {
                                    if (checked)
                                        m_software.insert(package);
                                    else
                                        m_software.erase(package);
                                };
                            }
                        }
                    }
                }
            }
            auto *cancel = list.action(tr("Cancel"), [this] { back(); });
            cancel->setFocus(FocusReason::Keyboard);
            if (stage == "planned")
                list.action(online ? tr("Download and verify") : tr("Verify offline files"),
                            [this] { m_install.send("Acquire", m_install.id()); });
            else
                list.action(clean ? tr("Erase and Install") : fresh ? tr("Install") : tr("Reinstall"), [this, stage] {
                    const auto consent = m_install.state.value("consent", "");
                    if (stage == "review" && !m_software.empty()) {
                        std::string selection;
                        for (const auto &package : m_software)
                            selection += package + "\n";
                        m_install.send("CommitPackages", m_install.id(), consent, selection);
                    } else
                        m_install.send(stage == "erase" ? "Erase" : "Commit", m_install.id(), consent);
                });
            return;
        }
        list.label(critical ? tr("Keep this computer connected to power.") : tr("Checking installation requirements…"));
        const auto message = state.value("detail", "");
        if (!message.empty())
            list.label(progressText(message));
        if (state.contains("seconds"))
            list.label(std::to_string(state.at("seconds").get<uint64_t>()) + tr(" seconds elapsed"));
        if (!critical)
            list.action(tr("Cancel"), [this] { back(); });
    }

    void power(bool restart)
    {
        if (!m_connecting.empty() || m_check.isPending()) {
            m_check.cancel();
            if (!m_connecting.empty()) {
                m_handler.deactivateConnection({}, m_connecting);
                finishJoin(tr("Cancelled"));
            }
        }
        auto *bus = base::dbus::Connection::system();
        if (!bus) {
            m_error = tr("Power action refused. Check activity and system policy.");
            show(Page::Diagnostics);
            return;
        }
        auto request = bus->newMethodCall("org.freedesktop.login1", "/org/freedesktop/login1",
                                          "org.freedesktop.login1.Manager", restart ? "Reboot" : "PowerOff");
        m_power = bus->callAsync(request.append(false), [this](const base::dbus::Reply &reply) {
            if (reply.isError()) {
                m_error = tr("Power action refused. Check activity and system policy.");
                show(Page::Diagnostics);
            }
        });
    }

    void build()
    {
        const bool terminal = m_page == Page::Console;
        m_scroll->setVisible(!terminal);
        m_terminal->setVisible(terminal);
        const bool powerDialog = m_page == Page::Shutdown || m_page == Page::Restart;
        const bool installing = m_page == Page::Installation && m_install.active();
        m_close->setVisible(!installing && m_page != Page::Home && !powerDialog && m_page != Page::Join);
        for (auto *item : {m_app, m_tools, m_input, m_network})
            item->setEnabled(!powerDialog && !installing);
        if (m_page != Page::Console && !powerDialog && m_session) {
            m_finished.reset();
            m_terminal->setSession(nullptr);
            m_session.reset();
        }
        auto *list = m_scroll->setContent<List>();
        switch (m_page) {
        case Page::Home:
            m_title->setText(tr("Tilanux Recovery"));
            list->addChild<Wordmark>();
            {
                const auto &state = m_install.state;
                const bool ready = state.contains("targets") && !state.at("targets").empty();
                const bool reinstall = ready && std::any_of(state.at("targets").begin(), state.at("targets").end(),
                    [](const auto &item) { return item.value("existing", false); });
                list->action(reinstall ? tr("Reinstall Tilanux") : ready ? tr("Install Tilanux") : tr("Installation options"),
                             [this] { show(Page::Installation); }, "drive-harddisk");
            }
            tools(*list);
            break;
        case Page::Installation:
            installationPage(*list);
            break;
        case Page::About:
        case Page::Diagnostics: {
            m_title->setText(m_page == Page::About ? tr("About Recovery") : tr("System Information"));
            if (!m_error.empty())
                list->label(m_error);
            struct utsname kernel{};
            if (uname(&kernel) == 0)
                list->label(std::string(kernel.sysname) + "  " + kernel.release + "  " + kernel.machine);
            struct sysinfo info{};
            if (sysinfo(&info) == 0)
                list->label(std::to_string((uint64_t(info.totalram) * info.mem_unit) >> 20) + tr(" MiB memory"));
            std::ifstream release("/usr/lib/os-release");
            for (std::string line; std::getline(release, line);)
                if (line.starts_with("PRETTY_NAME=") || line.starts_with("IMAGE_VERSION=") || line.starts_with("BUILD_ID="))
                    list->label(line);
            list->action(tr("Network status"), [this] { show(Page::Network); });
            list->action(tr("Disk health and volumes"), [this] { show(Page::Disks); }, "gnome-disks");
            break;
        }
        case Page::Disks:
        case Page::Volume:
            m_title->setText(tr("Disk Utility"));
            volumes(*list);
            break;
        case Page::Console:
            m_title->setText(tr("Restricted Terminal"));
            if (!m_session)
                console();
            else
                m_terminal->setFocus();
            break;
        case Page::Network:
            m_title->setText(tr("Network"));
            connectivity(*list);
            break;
        case Page::Join:
            m_title->setText(tr("Join Wi-Fi"));
            wireless(*list);
            break;
        case Page::Input:
            m_title->setText(tr("Input and accessibility"));
            for (const auto &layout : {"us", "gb", "de", "fr", "es", "it", "in", "jp"})
                list->action(std::string(tr("Keyboard  ")) + layout, [this, layout] {
                    if (m_seat.setKeyboardLayout(layout))
                        m_input->setText(layout);
                    show(Page::Home);
                });
            list->action(tr("Toggle dark appearance"), [] {
                Theme::setApplicationDarkMode(!Theme::current().darkMode);
            });
            list->action(tr("Toggle larger text"), [this] {
                auto theme = Theme::current();
                theme.fontPointSize = theme.fontPointSize < 12 ? 13 : 9.75;
                Theme::setCurrent(theme);
                requestLayout();
            });
            break;
        case Page::Restart:
        case Page::Shutdown: {
            const bool restart = m_page == Page::Restart;
            if (m_session && m_session->isRunning())
                list->label(tr("The restricted terminal and its running commands will close."));
            m_title->setText(restart ? tr("Restart this computer?") : tr("Shut down this computer?"));
            if (!m_connecting.empty() || m_check.isPending())
                list->label(tr("The network operation will be cancelled."));
            auto *cancel = list->action(tr("Cancel"), [this] { back(); });
            if (m_install.active())
                list->label(tr("Finish or cancel installation before restarting or shutting down."));
            else
                list->action(restart ? tr("Restart") : tr("Shut Down"), [this, restart] { power(restart); });
            cancel->setFocus(FocusReason::Keyboard);
            break;
        }
        }
        if (window() && !window()->focusView() && !m_menu->isVisible() && !terminal)
            (m_page == Page::Home ? m_app : m_close)->setFocus();
        requestLayout();
        requestPaint();
    }

    void layout() override
    {
        const auto bounds = localRect();
        const auto &theme = Theme::current();
        const double pad = theme.largeSpacing;
        double x = pad;
        for (auto *item : {m_app, m_tools}) {
            double width = item->sizeHint().width + pad;
            item->setGeometry({x, 3, width, 30});
            x += width;
        }
        x = bounds.width - pad;
        for (auto *item : {m_network, m_input}) {
            double width = item->sizeHint().width + pad;
            x -= width;
            item->setGeometry({x, 3, width, 30});
        }
        m_charge->setGeometry({x - 60, 3, 58, 30});
        const bool large = m_page == Page::Console;
        const double width = std::min(large ? 800. : 500., bounds.width - 2 * pad);
        const double height = std::min(large ? 530. : m_page == Page::Home ? 320. : m_page == Page::Installation ? 560. : 410.,
                                       bounds.height - 36 - 2 * pad);
        m_card = {(bounds.width - width) / 2, 36 + (bounds.height - 36 - height) / 2, width, height};
        m_title->setGeometry({m_card.x + 24, m_card.y + 14, width - (m_close->isVisible() ? 122 : 48), 38});
        m_close->setGeometry({m_card.x + width - 88, m_card.y + 18, 76, 30});
        const RectF content{m_card.x + 16, m_card.y + 56, width - 32, height - 72};
        m_scroll->setGeometry(content);
        m_terminal->setGeometry(content);
        m_menu->setGeometry({m_application ? pad : m_tools->geometry().x, 38, 225, m_menu->heightForWidth(225)});
    }

    void paint(Painter &painter) override
    {
        const auto &theme = Theme::current();
        painter.fillRect({0, 0, geometry().width, 36}, theme.background.withAlpha(0.96));
        painter.drawShadow(m_card, theme.windowRadius, 20, Color::rgb(0).withAlpha(0.35), {0, 8});
        painter.fillRoundedRect(m_card, theme.windowRadius, theme.secondBackground);
        painter.strokeRoundedRect(m_card, theme.windowRadius, theme.border);

    }

    bool keyPress(const KeyEvent &event) override
    {
        if (event.key == XKB_KEY_Escape) {
            back();
            return true;
        }
        return false;
    }

    Installation m_install;
    std::set<std::string> m_software;
    bool m_inspected = false, m_preserve = true;
    std::optional<uint32_t> m_selectedTarget;
    input::Seat &m_seat;
    Page m_page = Page::Home, m_previous = Page::Home;
    bool m_application = false;
    Button *m_app, *m_tools, *m_input, *m_network, *m_close;
    Label *m_title, *m_charge;
    List *m_menu;
    ScrollView *m_scroll;
    term::TerminalView *m_terminal;
    RectF m_card;
    std::unique_ptr<term::Session> m_session;
    base::Subscription m_finished;
    upower::BatteryStatus m_battery{nullptr};
    udisks::Model m_disks;
    udisks::BusClient m_bus{m_disks, base::dbus::Connection::system()};
    udisks::Operations m_storage{m_disks, m_bus};
    std::vector<std::string> m_links;
    std::string m_testResult, m_joined;
    std::string m_health, m_volume, m_connecting, m_status, m_error;
    uint64_t m_device = 0;
    nm::Client *m_client = nm::Client::instance();
    nm::NetworkModel m_networks;
    nm::Handler m_handler;
    nm::NetworkItem m_selected;
    base::dbus::Match m_deviceState;
    base::dbus::PendingCall m_power;
    base::Job m_check;
    base::Timer m_refresh, m_timeout;
    std::vector<base::Subscription> m_connections;
};
} // namespace

std::unique_ptr<ui::View> utilities(input::Seat &seat)
{
    return std::make_unique<Utilities>(seat);
}
} // namespace tilanux::recovery
