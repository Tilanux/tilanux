// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "tilanux/locale/Locale.h"

#include <chrono>
#include <cstdio>
#include <string_view>

using namespace tilanux::base;

namespace tilanux::locale {

static constexpr const char* kService = "org.freedesktop.locale1";
static constexpr const char* kPath = "/org/freedesktop/locale1";
static constexpr const char* kInterface = "org.freedesktop.locale1";
// Writes the system locale and keyboard; locale1 reads what it wrote.
static constexpr const char* kConfiguration = "org.tilanux.Locales";
static constexpr const char* kConfigurationPath = "/org/tilanux/Locales";

// A locale variable name, as /etc/locale.conf and the environment write it:
// upper-case letters and underscores, such as "LANG" or "LC_TIME".
static bool isValidVariableName(std::string_view name)
{
    if (name.empty())
        return false;
    for (const char c : name) {
        if (!((c >= 'A' && c <= 'Z') || c == '_'))
            return false;
    }
    return true;
}

// A control character or NUL would break the service's /etc/locale.conf and
// the keyboard configuration.
static bool hasControlCharacter(std::string_view text)
{
    for (const unsigned char c : text) {
        if (c < 0x20)
            return true;
    }
    return false;
}

Locale::Locale(dbus::Connection* bus)
    : m_service(bus, kService, kPath, kInterface)
    , m_configuration(bus, kConfiguration, kConfigurationPath, kConfiguration)
{
    if (!bus)
        return;
    // The service only asks the polkit agent when the message allows it, and
    // the reply then waits for the password.
    m_configuration.setInteractiveAuthorizationAllowed(true);
    m_configuration.setTimeout(std::chrono::seconds(120));
    m_propertiesMatch = m_service.onPropertiesChanged(
            [this](const dbus::VariantMap& changedValues, const std::vector<std::string>&) {
                for (const auto& [name, value] : changedValues)
                    m_values[name] = value;
                changed.emit();
            });
    // A change any process made, the Setup Assistant's in the compositor.
    m_configurationMatch = m_configuration.onSignal("systemConfigurationChanged",
                                                    [this](const dbus::Message&) { reload(); });
    if (const dbus::Reply reply = m_service.getAll(); !reply.isError()) {
        m_values = reply.value<dbus::VariantMap>().value_or(dbus::VariantMap());
        m_available = true;
    }
}

Locale::~Locale() = default;

// locale1 reads the files again when they changed since it last did.
void Locale::reload()
{
    m_reloadCall = m_service.getAllAsync([this](const dbus::Reply& reply) {
        if (reply.isError()) {
            fprintf(stderr, "Failed to read the system locale and keyboard: %s\n", reply.error().message.c_str());
            return;
        }
        m_values = reply.value<dbus::VariantMap>().value_or(dbus::VariantMap());
        m_available = true;
        changed.emit();
    });
}

template<typename T>
T Locale::value(const char* name, const T& fallback) const
{
    const auto it = m_values.find(name);
    return it == m_values.end() ? fallback : it->second.value<T>(fallback);
}

std::vector<std::string> Locale::locale() const
{
    return value<std::vector<std::string>>("Locale", {});
}

std::string Locale::localeVariable(const std::string& name) const
{
    const std::string prefix = name + '=';
    for (const std::string& assignment : locale()) {
        if (assignment.size() > prefix.size() && assignment.compare(0, prefix.size(), prefix) == 0)
            return assignment.substr(prefix.size());
    }
    return {};
}

std::string Locale::keyboardLayout() const
{
    return value<std::string>("X11Layout", {});
}

std::string Locale::keyboardVariant() const
{
    return value<std::string>("X11Variant", {});
}

std::string Locale::keyboardModel() const
{
    return value<std::string>("X11Model", {});
}

std::string Locale::keyboardOptions() const
{
    return value<std::string>("X11Options", {});
}

std::string Locale::consoleKeymap() const
{
    return value<std::string>("VConsoleKeymap", {});
}

void Locale::setLocale(const std::vector<std::string>& assignments,
                       std::function<void(const std::string& error)> done)
{
    for (const std::string& assignment : assignments) {
        const size_t equals = assignment.find('=');
        if (equals == std::string::npos || !isValidVariableName(std::string_view(assignment).substr(0, equals))
            || hasControlCharacter(assignment)) {
            if (done)
                done("Each locale setting must read \"VARIABLE=value\"");
            return;
        }
    }
    m_localeCall = m_configuration.callAsync("setSystemLocale", [this, assignments, done](const dbus::Reply& reply) {
        if (reply.isError()) {
            fprintf(stderr, "Failed to set the locale: %s\n", reply.error().message.c_str());
        } else {
            m_values["Locale"] = assignments;
            changed.emit();
        }
        if (done)
            done(reply.isError() ? reply.error().message : std::string());
    }, assignments);
}

void Locale::setLanguage(const std::string& locale, std::function<void(const std::string& error)> done)
{
    if (locale.empty() || hasControlCharacter(locale) || locale.find('=') != std::string::npos
        || locale.find(' ') != std::string::npos) {
        if (done)
            done("Invalid locale");
        return;
    }
    setLocale({"LANG=" + locale}, std::move(done));
}

void Locale::setKeyboardLayout(const std::string& layout, const std::string& variant,
                               std::function<void(const std::string& error)> done)
{
    if (layout.empty() || hasControlCharacter(layout) || hasControlCharacter(variant)
        || layout.find(' ') != std::string::npos || variant.find(' ') != std::string::npos) {
        if (done)
            done("Invalid keyboard layout");
        return;
    }
    m_keyboardCall = m_configuration.callAsync(
            "setSystemKeyboard",
            [this, layout, variant, done](const dbus::Reply& reply) {
                if (reply.isError()) {
                    fprintf(stderr, "Failed to set the keyboard layout: %s\n", reply.error().message.c_str());
                } else {
                    m_values["X11Layout"] = layout;
                    m_values["X11Variant"] = variant;
                    changed.emit();
                }
                if (done)
                    done(reply.isError() ? reply.error().message : std::string());
            },
            layout, variant);
}

} // namespace tilanux::locale
