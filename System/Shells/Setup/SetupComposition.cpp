// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Setup/SetupComposition.h"

#include "scene/WindowAnimation.h"
#include "Shells/Hosting/Shell.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

namespace tilanux::shell {

SetupComposition::SetupComposition(Shell &shell)
{
    if (wm::WindowManager *manager = shell.windowManager()) {
        m_subscriptions.push_back(manager->windowAdded.connect([this](wm::Window *window) { windowAdded(window); }));
        // The assistant may already be mapped when the composition is built.
        for (wm::Window *window : manager->windows())
            windowAdded(window);
    }
}

SetupComposition::~SetupComposition()
{
    m_subscriptions.clear();
}

void SetupComposition::windowAdded(wm::Window *window)
{
    if (m_ready || !window || window->isShellWindow() || window->isPopup() || window->transientParent()
        || window->role() != wm::WindowRole::Normal || !window->targetVisibility())
        return;
    // The startup cover fades in the whole scene; skip the window's own open
    // animation so a transparent frame is not snapshotted into it.
    if (auto *animation = dynamic_cast<scene::WindowAnimation *>(window->node()))
        animation->skip(scene::WindowAnimation::Type::Open);
    m_ready = true;
    readinessChanged();
}

} // namespace tilanux::shell
