// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "wayland/protocols/DmaBufScanoutPolicy.h"

#include "wayland/protocols/DmaBufFeedbackManager.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

namespace tilanux::wayland {

DmaBufScanoutPolicy::DmaBufScanoutPolicy(DmaBufFeedbackManager* manager,
                                         wm::WindowManager* windowManager)
    : m_manager(manager)
    , m_windowManager(windowManager)
{
    m_windowAdded = m_windowManager->windowAdded.connect([this](wm::Window* window) {
        onWindowAdded(window);
    });
    m_windowRemoved = m_windowManager->windowRemoved.connect([this](wm::Window* window) {
        onWindowRemoved(window);
    });
    for (wm::Window* window : m_windowManager->windows())
        onWindowAdded(window);
}

DmaBufScanoutPolicy::~DmaBufScanoutPolicy()
{
    for (wm::Window* window : m_windows)
        window->removeObserver(this);
}

void DmaBufScanoutPolicy::onWindowStateTypeChanged(wm::Window* window, wm::WindowStateType)
{
    apply(window, false);
}

void DmaBufScanoutPolicy::onWindowAdded(wm::Window* window)
{
    if (!window || !m_windows.insert(window).second)
        return;
    window->addObserver(this);
    apply(window, false);
}

void DmaBufScanoutPolicy::onWindowRemoved(wm::Window* window)
{
    if (m_windows.erase(window) == 0)
        return;
    window->removeObserver(this);
    apply(window, true);
}

void DmaBufScanoutPolicy::apply(wm::Window* window, bool removed)
{
    const bool candidate = !removed && window->stateType() == wm::WindowStateType::Fullscreen;
    m_manager->setScanoutCandidate(window->rootSurface(), candidate);
}

} // namespace tilanux::wayland
