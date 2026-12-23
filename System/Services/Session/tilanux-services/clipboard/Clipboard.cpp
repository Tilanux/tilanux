// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "Clipboard.h"

#include <algorithm>
#include <chrono>

#include "WaylandClipboard.h"

using namespace std::chrono_literals;

static const char kMarker[] = "application/x-tilanux-clipboard";
static const char kPasswordHint[] = "x-kde-passwordManagerHint";
// Wait briefly before taking ownership so an application writing a password
// and its hint in two steps is not interrupted by SelectionClear in between.
static constexpr auto kSettleDelay = 50ms;

static bool isOwnOrSecret(const ClipboardData &data)
{
    for (const auto &entry : data) {
        if (entry.first == kMarker && entry.second == "1")
            return true;
        if (entry.first == kPasswordHint)
            return true;
    }
    return false;
}

Clipboard::Clipboard()
    : m_waylandClipboard(std::make_unique<WaylandClipboard>())
{
    m_publishTimer.setSingleShot(true);
    m_publishTimer.onTimeout = [this] {
        publish();
    };
    m_subscriptions.push_back(m_waylandClipboard->dataChanged.connect([this] {
        onDataChanged();
    }));
    m_subscriptions.push_back(m_waylandClipboard->availabilityChanged.connect([this] {
        onDataChanged();
    }));
}

Clipboard::~Clipboard() = default;

void Clipboard::onDataChanged()
{
    m_publishTimer.stop();
    if (!m_waylandClipboard->isAvailable())
        return;
    const ClipboardData *data = m_waylandClipboard->data();
    if (!data || data->empty() || isOwnOrSecret(*data))
        return;

    m_publishTimer.start(kSettleDelay);
}

void Clipboard::publish()
{
    if (!m_waylandClipboard->isAvailable())
        return;
    const ClipboardData *data = m_waylandClipboard->data();
    if (!data || data->empty() || isOwnOrSecret(*data))
        return;

    ClipboardData copy;
    for (const auto &entry : *data) {
        if (entry.first != kMarker)
            copy.push_back(entry);
    }
    copy.emplace_back(kMarker, "1");

    m_waylandClipboard->setData(std::move(copy));
}
