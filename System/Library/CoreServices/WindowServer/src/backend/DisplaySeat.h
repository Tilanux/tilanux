// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <memory>
#include <string>

namespace tilanux::input {
class InputManager;
}

namespace tilanux::backend {
class DrmBackend;
class LibinputBackend;
class LibseatSession;

class DisplaySeat
{
public:
    DisplaySeat();
    ~DisplaySeat();
    DisplaySeat(const DisplaySeat &) = delete;
    DisplaySeat &operator=(const DisplaySeat &) = delete;

    bool open(const std::string &device);
    bool startInput(input::InputManager &manager);
    void stopInput();
    void setInputActive(bool active);
    DrmBackend *drm() const { return m_drm.get(); }
    LibseatSession *session() const { return m_session.get(); }

private:
    // Both device backends need a live session to close their descriptors.
    std::unique_ptr<LibseatSession> m_session;
    std::unique_ptr<DrmBackend> m_drm;
    std::unique_ptr<LibinputBackend> m_input;
};
} // namespace tilanux::backend
