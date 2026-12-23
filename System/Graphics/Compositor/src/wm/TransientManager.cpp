// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "wm/TransientManager.h"

#include <algorithm>

#include "wm/Window.h"
#include "wm/WindowManager.h"
#include "wm/WindowObserver.h"

namespace tilanux::wm {

bool TransientManager::wouldCreateCycle(const Window *child, const Window *parent)
{
    for (const Window *ancestor = parent; ancestor; ancestor = ancestor->transientParent()) {
        if (ancestor == child)
            return true;
    }
    return false;
}

bool TransientManager::setTransientParent(Window *child, Window *parent)
{
    if (!child || child == parent)
        return false;
    if (parent && wouldCreateCycle(child, parent))
        return false;
    if (child->m_transientParent == parent)
        return true;

    Window *oldParent = child->m_transientParent;
    if (oldParent) {
        auto &siblings = oldParent->m_transientChildren;
        siblings.erase(std::remove(siblings.begin(), siblings.end(), child), siblings.end());
    }

    child->m_transientParent = parent;
    if (parent) {
        parent->m_transientChildren.push_back(child);
        // Before observers see the new parent: a child shows wherever its parent does.
        child->assignPresentationScope(parent->m_presentationScope);
        child->assignUtilityStack(parent->m_inUtilityStack);
    }

    for (WindowObserver *observer : std::vector<WindowObserver *>(child->m_observers)) {
        if (child->hasObserver(observer))
            observer->onWindowTransientParentChanged(child, oldParent);
    }
    if (child->manager()->hasWindow(child)) {
        child->manager()->updatePresentation(child);
        child->manager()->restackScene();
        child->manager()->onWindowModalityInputsChanged(child);
    }
    return true;
}

void TransientManager::windowDestroying(Window *window)
{
    if (!window)
        return;

    setTransientParent(window, nullptr);

    // Copy: each detach mutates the vector being walked.
    for (Window *child : std::vector<Window *>(window->m_transientChildren))
        setTransientParent(child, nullptr);
}

} // namespace tilanux::wm
