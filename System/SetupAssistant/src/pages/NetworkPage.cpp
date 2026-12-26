// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "tilanux/networkmanager/Handler.h"
#include "tilanux/networkmanager/NetworkModel.h"
#include "ui/TextField.h"
#include "ui/Theme.h"

#include <algorithm>
#include <chrono>

using namespace tilanux::ui;
using tilanux::i18n::format;
using tilanux::i18n::tr;
namespace nm = tilanux::networkmanager;

namespace tilanux::setup {

static constexpr double kNetworkRowsShown = 6;
static constexpr double kFieldHeight = 30;
static constexpr double kGap = 12;
// Only detects a join that never ends: NetworkManager reports every outcome.
static constexpr std::chrono::seconds kJoinDeadline {90};

// What setup can join here: open and pre-shared-key networks. Enterprise
// networks need an identity setup does not ask for, so they are not offered.
static bool joinable(const nm::NetworkItem& item)
{
    if (item.type == nm::ConnectionType::Wired)
        return item.saved() || item.connectionState == nm::ConnectionStatus::Activated;
    switch (item.securityType) {
    case nm::SecurityType::None:
    case nm::SecurityType::StaticWep:
    case nm::SecurityType::WpaPsk:
    case nm::SecurityType::Wpa2Psk:
    case nm::SecurityType::Sae:
    case nm::SecurityType::Owe:
        return true;
    default:
        return false;
    }
}

NetworkPage::NetworkPage(nm::NetworkModel& model, nm::Handler& handler)
    : m_model(model)
    , m_handler(handler)
{
    setThemeIcon("network-wireless");
    m_card = content()->addChild<AssistantCard>();
    m_list = addChoiceList(m_card, ChoiceRow::kTallHeight);
    m_list->bindItem = [this](View* item, size_t row) {
        auto* choice = static_cast<ChoiceRow*>(item);
        const nm::NetworkItem& network = m_items[row];
        choice->setIconName(network.icon);
        choice->setTitle(network.uniqueName.empty() ? network.name : network.uniqueName);
        std::string detail;
        if (network.connectionState == nm::ConnectionStatus::Activated)
            detail = tr("Connected");
        else if (network.connectionState == nm::ConnectionStatus::Activating)
            detail = tr("Connecting…");
        else if (network.type == nm::ConnectionType::Wired)
            detail = tr("Wired");
        else
            detail = network.securityTypeString;
        choice->setDetail(detail);
        choice->setSelected(network.key == m_chosenKey);
        choice->setSeparatorVisible(row + 1 < m_items.size());
        choice->onClicked = [this, row] { select(row); };
    };
    m_list->selectedRow = [this]() -> std::optional<size_t> {
        for (size_t row = 0; row < m_items.size(); ++row) {
            if (m_items[row].key == m_chosenKey)
                return row;
        }
        return std::nullopt;
    };
    m_list->onSelect = [this](size_t row) { select(row); };

    m_empty = assistant::addLabel(content(), {}, 13);
    m_empty->setWrap(true);
    m_password = content()->addChild<TextField>();
    m_password->setEchoMode(TextField::EchoMode::Password);
    m_password->onTextChanged = [this] {
        if (onChanged)
            onChanged();
    };

    m_deadline.setSingleShot(true);
    m_deadline.onTimeout = [this] {
        if (!m_joined)
            return;
        AppliedCallback done = std::move(m_joined);
        m_joined = {};
        m_joining.clear();
        done(tr("The network did not connect in time."));
    };
    m_changed = m_model.changed.connect([this] { rebuild(); });
    retranslate();
    rebuild();
}

void NetworkPage::rebuild()
{
    m_items.clear();
    for (const nm::ConnectionType type : {nm::ConnectionType::Wired, nm::ConnectionType::Wireless}) {
        for (nm::NetworkItem& item : nm::listItems(m_model.items(), type)) {
            if (joinable(item))
                m_items.push_back(std::move(item));
        }
    }
    // The connected network is the one chosen until the user picks another.
    if (!chosen()) {
        m_chosenKey.clear();
        for (const nm::NetworkItem& item : m_items) {
            if (item.connectionState == nm::ConnectionStatus::Activated) {
                m_chosenKey = item.key;
                break;
            }
        }
    }
    m_list->setRowCount(m_items.size());
    m_list->reload();
    settle();
    requestLayout();
    if (onChanged)
        onChanged();
}

const nm::NetworkItem* NetworkPage::chosen() const
{
    const auto it = std::find_if(m_items.begin(), m_items.end(),
                                 [this](const nm::NetworkItem& item) { return item.key == m_chosenKey; });
    return it == m_items.end() ? nullptr : &*it;
}

bool NetworkPage::isConnected() const
{
    return std::any_of(m_items.begin(), m_items.end(), [](const nm::NetworkItem& item) {
        return item.connectionState == nm::ConnectionStatus::Activated;
    });
}

std::string NetworkPage::connectionName() const
{
    for (const nm::NetworkItem& item : m_items) {
        if (item.connectionState == nm::ConnectionStatus::Activated)
            return item.name;
    }
    return {};
}

bool NetworkPage::needsPassword() const
{
    const nm::NetworkItem* item = chosen();
    return item && item->type == nm::ConnectionType::Wireless && !item->saved()
            && item->connectionState != nm::ConnectionStatus::Activated
            && item->securityType != nm::SecurityType::None && item->securityType != nm::SecurityType::Owe;
}

bool NetworkPage::canContinue() const
{
    if (m_joined)
        return false;
    const nm::NetworkItem* item = chosen();
    if (!item)
        return isConnected();
    return !needsPassword() || !m_password->text().empty();
}

void NetworkPage::apply(AppliedCallback done)
{
    const nm::NetworkItem* item = chosen();
    if (!item) {
        if (isConnected())
            done({});
        else
            done(tr("Choose a network to join."));
        return;
    }
    if (item->connectionState == nm::ConnectionStatus::Activated) {
        done({});
        return;
    }
    m_joining = item->key;
    m_joinSeenActivating = false;
    m_joined = std::move(done);
    m_deadline.start(std::chrono::duration_cast<std::chrono::milliseconds>(kJoinDeadline));
    // A new Wi-Fi profile is a system connection, for every account: the
    // setup user may modify system connections, so the network handler
    // shares what it adds.
    if (item->saved())
        m_handler.activateConnection(item->connectionPath, item->devicePath, item->specificPath);
    else
        m_handler.addAndActivateConnection(item->devicePath, item->specificPath, m_password->text());
    if (onChanged)
        onChanged();
}

void NetworkPage::settle()
{
    if (!m_joined)
        return;
    const auto it = std::find_if(m_items.begin(), m_items.end(),
                                 [this](const nm::NetworkItem& item) { return item.key == m_joining; });
    const nm::ConnectionStatus state = it == m_items.end() ? nm::ConnectionStatus::Unknown : it->connectionState;
    if (state == nm::ConnectionStatus::Activating) {
        m_joinSeenActivating = true;
        return;
    }
    if (state != nm::ConnectionStatus::Activated
        && !(m_joinSeenActivating && (state == nm::ConnectionStatus::Deactivated || it == m_items.end())))
        return;
    const std::string name = it == m_items.end() ? std::string() : it->name;
    m_deadline.stop();
    AppliedCallback done = std::move(m_joined);
    m_joined = {};
    m_joining.clear();
    if (state == nm::ConnectionStatus::Activated)
        done({});
    else
        done(format(tr("Could not connect to {name}."), {{"name", name}}));
}

void NetworkPage::retranslate()
{
    setTitle(tr("Connect to a Network"));
    setSubtitle(tr("A connection keeps the time and software up to date. You can also continue without one."));
    m_list->setAccessibleName(tr("Networks"));
    m_empty->setText(tr("No network is in range."));
    m_password->setPlaceholder(tr("Password"));
    m_password->setAccessibleName(tr("Network password"));
    m_list->reload();
}

void NetworkPage::focusFirst()
{
    m_list->setFocus(FocusReason::Keyboard);
}

double NetworkPage::contentHeight(double) const
{
    return kNetworkRowsShown * ChoiceRow::kTallHeight + kGap + kFieldHeight;
}

void NetworkPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    const double listHeight = std::max(0.0, bounds.height - kGap - kFieldHeight);
    m_card->setVisible(!m_items.empty());
    m_card->setGeometry({0, 0, bounds.width, listHeight});
    m_list->setGeometry(m_card->localRect());
    m_empty->setVisible(m_items.empty());
    m_empty->setColor(Theme::current().disabledText);
    m_empty->setGeometry({0, 0, bounds.width, listHeight});
    m_password->setVisible(needsPassword());
    m_password->setGeometry({0, listHeight + kGap, bounds.width, kFieldHeight});
}

void NetworkPage::select(size_t row)
{
    m_list->setFocus();
    if (row >= m_items.size() || m_items[row].key == m_chosenKey || m_joined)
        return;
    m_chosenKey = m_items[row].key;
    m_password->setText({});
    m_list->reload();
    requestLayout();
    if (onChanged)
        onChanged();
    if (needsPassword())
        m_password->setFocus(FocusReason::Keyboard);
}

} // namespace tilanux::setup
