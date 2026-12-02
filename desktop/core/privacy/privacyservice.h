// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "captureswitches.h"
#include "usbcameras.h"

#include "base/dbus.h"
#include "base/timer.h"

#include <chrono>
#include <functional>
#include <memory>
#include <string>

// The system's camera and microphone switches, for every user and process.
// A device turned off leaves a file in the state directory, which the udev
// rules test to keep it off at boot and when plugged in.
class PrivacyService
{
public:
    explicit PrivacyService(const std::string &stateDirectory,
                            std::chrono::milliseconds idleTimeout = std::chrono::seconds(60));

    bool cameraEnabled() const;
    bool microphoneEnabled() const;

    // Without a D-Bus call to answer, as for a call from this process.
    void setCameraEnabled(bool enabled);
    void setMicrophoneEnabled(bool enabled);

    // Exports org.tilanux.Privacy at /org/tilanux/Privacy on the bus; false
    // when the object cannot be added.
    bool exportTo(tilanux::base::dbus::Connection *bus);

    // Nothing called for a while and no lock needs this process alive.
    std::function<void()> onIdle;

private:
    // Applies after polkit allowed the caller, and answers the call.
    void authorize(tilanux::base::dbus::MethodCall &call, std::function<void()> apply);
    void applyCamera(bool enabled);
    void applyMicrophone(bool enabled);
    std::string flagPath(const char *device) const;
    void setFlag(const char *device, bool off);

    std::string m_stateDirectory;
    UsbCameras m_cameras;
    CaptureSwitches m_captureSwitches;
    tilanux::base::Timer m_idleTimer;
    int m_pendingAuthorizations = 0;
    tilanux::base::dbus::Connection *m_bus = nullptr;
    std::unique_ptr<tilanux::base::dbus::Object> m_object;
};
