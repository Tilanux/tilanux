// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/DBus.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

class PipeWireCore;
class ScreenCastSession;
class StartRequest;
class WaylandCapture;

struct CaptureOutput;
struct CaptureToplevel;

// The permission dialog consumes arrays of dictionaries (aa{sv}), not av.
tilanux::base::dbus::VariantMap screenCastSourceOptions(
        uint32_t types, const std::vector<CaptureOutput> &outputs,
        const std::vector<CaptureToplevel> &toplevels);
uint32_t screenCastCursorMode(const tilanux::base::dbus::VariantMap &options);
bool screenCastPaintsCursor(uint32_t cursorMode);

class ScreenCastPortal
{
public:
    explicit ScreenCastPortal(tilanux::base::dbus::Connection *bus);
    ~ScreenCastPortal();

    bool publish();

    uint32_t version() const { return 4; }
    // Monitors and windows; the compositor exposes no virtual sources.
    uint32_t availableSourceTypes() const { return 1 | 2; }
    // Hidden or embedded; cursor metadata is not produced.
    uint32_t availableCursorModes() const { return 1 | 2; }

private:
    friend class ScreenCastSession;
    friend class StartRequest;

    void createSession(tilanux::base::dbus::MethodCall &call);
    void selectSources(tilanux::base::dbus::MethodCall &call);
    void start(tilanux::base::dbus::MethodCall &call);
    ScreenCastSession *session(const std::string &path, const std::string &sender) const;
    // Destroys the session on the next loop turn.
    void deleteLater(ScreenCastSession *session);

    tilanux::base::dbus::Connection *m_bus;
    tilanux::base::dbus::Object m_object;
    std::unique_ptr<WaylandCapture> m_wayland;
    std::unique_ptr<PipeWireCore> m_pipewire;
    // After the connections they use, so they go first.
    std::map<std::string, std::unique_ptr<ScreenCastSession>> m_sessions;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};
