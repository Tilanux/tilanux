#include "settingsportal.h"

#include "base/logging.h"
#include "base/settings.h"
#include "base/strings.h"

#include <systemd/sd-bus.h>

#include <algorithm>
#include <chrono>
#include <map>
#include <vector>

using namespace titanium;
using base::dbus::MethodCall;
using base::dbus::Variant;
using base::dbus::VariantMap;

static const std::string AppearanceService = "org.titanium.Services";
static const std::string AppearancePath = "/org/titanium/Services/Appearance";
static const std::string AppearanceInterface = "org.titanium.Services.Appearance";
static const std::string AppearanceNamespace = "org.freedesktop.appearance";
static const std::string ColorSchemeKey = "color-scheme";
static const std::string AccentColorKey = "accent-color";

// The accents, in the Appearance setting's index order, mirroring the
// toolkit's ui::accent::entries. Titanium Silver, index 7, lightens in the
// dark appearance; every other accent keeps its colour in both.
struct AccentColor
{
    uint8_t light[3];
    uint8_t dark[3];
};

static constexpr AccentColor kAccents[] = {
    {{0x33, 0x85, 0xFF}, {0x33, 0x85, 0xFF}}, // Blue
    {{0xFF, 0x5C, 0x6D}, {0xFF, 0x5C, 0x6D}}, // Red
    {{0x35, 0xBF, 0x56}, {0x35, 0xBF, 0x56}}, // Green
    {{0x82, 0x66, 0xFF}, {0x82, 0x66, 0xFF}}, // Purple
    {{0xCA, 0x64, 0xAC}, {0xCA, 0x64, 0xAC}}, // Pink
    {{0xFE, 0xA0, 0x42}, {0xFE, 0xA0, 0x42}}, // Orange
    {{0x4F, 0x59, 0x6B}, {0x4F, 0x59, 0x6B}}, // Grey
    {{0x50, 0x56, 0x5E}, {0xB8, 0xBE, 0xC7}}, // Titanium Silver
};
static constexpr int kDefaultAccent = 7;
static constexpr int kAccentCount = int(std::size(kAccents));

static bool matchesNamespace(const std::string &pattern)
{
    return pattern.empty() || pattern == "*" || pattern == AppearanceNamespace
            || (base::strings::endsWith(pattern, ".*")
                && base::strings::startsWith(AppearanceNamespace, pattern.substr(0, pattern.size() - 1)));
}

SettingsPortal::SettingsPortal(base::dbus::Connection *bus, const std::string &servicesConfig)
    : m_bus(bus)
    , m_object(bus, "/org/freedesktop/portal/desktop", "org.freedesktop.impl.portal.Settings")
    , m_appearance(bus, AppearanceService, AppearancePath, AppearanceInterface)
{
    {
        const base::Settings settings(servicesConfig);
        m_colorScheme = settings.boolValue("Appearance/DarkMode", false) ? 1u : 2u;
        m_accentColor = int(settings.intValue("Appearance/AccentColor", kDefaultAccent));
    }

    m_object.addProperty("version", [this] { return version(); });
    m_object.addMethod("ReadAll", "as", "a{sa{sv}}", [this](MethodCall &call) { readAll(call); },
                       {{"namespaces"}, {"value"}});
    m_object.addMethod("Read", "ss", "v", [this](MethodCall &call) { read(call); }, {{"nameSpace", "key"}, {"value"}});
    m_object.addSignal("SettingChanged", "ssv", {"nameSpace", "key", "value"});

    m_darkModeChanged = m_appearance.onSignal("darkModeChanged", [this](const base::dbus::Message &message) {
        bool darkMode = false;
        if (message.read(darkMode))
            setDarkMode(darkMode);
    });

    m_accentColorChanged = m_appearance.onSignal("accentColorChanged", [this](const base::dbus::Message &message) {
        int32_t accentColor = 0;
        if (message.read(accentColor))
            setAccentColor(int(accentColor));
    });

    // Called back at once with the current owner, then on every change.
    m_appearanceOwner = m_bus->watchName(AppearanceService, [this](const std::string &owner) {
        if (!owner.empty())
            refreshAppearance();
    });
}

bool SettingsPortal::publish()
{
    return m_object.publish();
}

void SettingsPortal::readAll(MethodCall &call) const
{
    std::vector<std::string> namespaces;
    call.read(namespaces);

    std::map<std::string, VariantMap> result;
    if (namespaces.empty() || std::any_of(namespaces.cbegin(), namespaces.cend(), matchesNamespace)) {
        result[AppearanceNamespace] = {{ColorSchemeKey, Variant(m_colorScheme)},
                                       {AccentColorKey, Variant(accentColorString())}};
    }
    call.reply(result);
}

void SettingsPortal::read(MethodCall &call) const
{
    std::string nameSpace;
    std::string key;
    call.read(nameSpace, key);

    if (nameSpace != AppearanceNamespace || (key != ColorSchemeKey && key != AccentColorKey)) {
        call.replyError("org.freedesktop.portal.Error.NotFound", "Unknown setting: " + nameSpace + "/" + key);
        return;
    }
    if (key == AccentColorKey)
        call.reply(Variant(accentColorString()));
    else
        call.reply(Variant(m_colorScheme));
}

void SettingsPortal::setDarkMode(bool darkMode)
{
    const uint32_t colorScheme = darkMode ? 1u : 2u;
    if (m_colorScheme == colorScheme)
        return;

    m_colorScheme = colorScheme;
    m_object.emitSignal("SettingChanged", AppearanceNamespace, ColorSchemeKey, Variant(m_colorScheme));
    // Titanium Silver's colour follows the mode.
    m_object.emitSignal("SettingChanged", AppearanceNamespace, AccentColorKey, Variant(accentColorString()));
}

void SettingsPortal::setAccentColor(int accentColor)
{
    if (m_accentColor == accentColor)
        return;

    m_accentColor = accentColor;
    m_object.emitSignal("SettingChanged", AppearanceNamespace, AccentColorKey, Variant(accentColorString()));
}

std::string SettingsPortal::accentColorString() const
{
    int index = m_accentColor;
    if (index < 0 || index >= kAccentCount)
        index = kDefaultAccent;
    const AccentColor &accent = kAccents[index];
    const uint8_t *rgb = m_colorScheme == 1u ? accent.dark : accent.light;
    return "srgb(" + std::to_string(rgb[0]) + "," + std::to_string(rgb[1]) + "," + std::to_string(rgb[2]) + ")";
}

void SettingsPortal::refreshAppearance()
{
    {
        base::dbus::Message message =
                m_bus->newMethodCall(AppearanceService, AppearancePath, "org.freedesktop.DBus.Properties", "Get");
        message.append(AppearanceInterface, std::string("isDarkMode"));
        sd_bus_message_set_auto_start(message.get(), 0);

        // The live property can be newer than the settings file when a change is pending on disk.
        m_refresh = m_bus->callAsync(
                message,
                [this](const base::dbus::Reply &reply) {
                    const std::optional<Variant> value = reply.value<Variant>();
                    if (value && value->signature() == "b")
                        setDarkMode(value->value<bool>());
                },
                std::chrono::milliseconds(1000));
    }
    {
        base::dbus::Message message =
                m_bus->newMethodCall(AppearanceService, AppearancePath, "org.freedesktop.DBus.Properties", "Get");
        message.append(AppearanceInterface, std::string("accentColor"));
        sd_bus_message_set_auto_start(message.get(), 0);

        m_refreshAccent = m_bus->callAsync(
                message,
                [this](const base::dbus::Reply &reply) {
                    const std::optional<Variant> value = reply.value<Variant>();
                    if (value && value->signature() == "i")
                        setAccentColor(value->value<int32_t>());
                },
                std::chrono::milliseconds(1000));
    }
}
