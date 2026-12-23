// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_ACCELERATORS_ACCELERATOR_DELEGATE_H_
#define TILANUX_ACCELERATORS_ACCELERATOR_DELEGATE_H_

#include <functional>

namespace tilanux::accelerators {

class AcceleratorDelegate
{
public:
    virtual ~AcceleratorDelegate() = default;

    virtual bool desktopAvailable() const = 0;
    virtual void toggleAppList() = 0;

    // org.tilanux.Screenshot.
    virtual void takeScreenshot(bool toClipboard) = 0;
    virtual void takePartialScreenshot(bool toClipboard) = 0;
    virtual void startCaptureMode() = 0;
    virtual void stopScreenRecording() = 0;

    virtual void toggleClipboardHistory() = 0;

    // org.tilanux.MenuBar: control the current MPRIS player.
    virtual void mediaPlayPause() = 0;
    virtual void mediaPause() = 0;
    virtual void mediaPrevious() = 0;
    virtual void mediaNext() = 0;
    virtual void mediaStop() = 0;

    // org.tilanux.Osd: changes the level and shows it.
    virtual void volumeDown() = 0;
    virtual void volumeUp() = 0;
    virtual void toggleMute() = 0;
    virtual void toggleMicrophoneMute() = 0;
    virtual void brightnessDown() = 0;
    virtual void brightnessUp() = 0;
    virtual void keyboardBrightnessDown() = 0;
    virtual void keyboardBrightnessUp() = 0;
};

class DBusAcceleratorDelegate : public AcceleratorDelegate
{
public:
    // The shell reports whether the desktop's targets are shown when a key
    // arrives; null for none.
    bool desktopAvailable() const override { return desktopShown && desktopShown(); }
    std::function<bool()> desktopShown;
    std::function<void()> launchpadToggle;
    std::function<void()> clipboardToggle;

    void toggleAppList() override;
    void takeScreenshot(bool toClipboard) override;
    void takePartialScreenshot(bool toClipboard) override;
    void startCaptureMode() override;
    void stopScreenRecording() override;
    void toggleClipboardHistory() override;
    void mediaPlayPause() override;
    void mediaPause() override;
    void mediaPrevious() override;
    void mediaNext() override;
    void mediaStop() override;
    void volumeDown() override;
    void volumeUp() override;
    void toggleMute() override;
    void toggleMicrophoneMute() override;
    void brightnessDown() override;
    void brightnessUp() override;
    void keyboardBrightnessDown() override;
    void keyboardBrightnessUp() override;
};

} // namespace tilanux::accelerators

#endif // TILANUX_ACCELERATORS_ACCELERATOR_DELEGATE_H_
