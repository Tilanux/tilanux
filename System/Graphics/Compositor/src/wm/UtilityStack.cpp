// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "wm/UtilityStack.h"

#include <algorithm>
#include <limits>

#include "wm/Activation.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"
#include "wm/WindowState.h"

namespace tilanux::wm {

namespace {

// As far as a new window cascades from the one before it.
constexpr int64_t kCascadeStep = 32;
// Deeper windows start the cascade again instead of piling up in a corner.
constexpr uint32_t kCascadeLength = 8;

// The origin along one axis that centers `length` on the anchor span, then
// keeps it inside the area span. All in 64 bits: no sum can overflow.
int64_t placeAlong(int64_t anchorOrigin, int64_t anchorLength, int64_t areaOrigin,
                   int64_t areaLength, int64_t length, int64_t offset)
{
    int64_t origin = anchorOrigin + (anchorLength - length) / 2 + offset;
    if (areaLength > 0)
        origin = std::clamp(origin, areaOrigin, areaOrigin + areaLength - length);
    return std::clamp<int64_t>(origin, std::numeric_limits<int>::min(),
                               int64_t(std::numeric_limits<int>::max()) - length);
}

} // namespace

base::Rect placeUtility(const base::Rect &workArea, const base::Rect &anchor,
                        const base::Size &size, uint32_t depth)
{
    const bool bounded = !workArea.isEmpty();
    const int64_t width = std::clamp<int64_t>(size.width(), 1,
                                              bounded ? workArea.width()
                                                      : std::numeric_limits<int>::max());
    const int64_t height = std::clamp<int64_t>(size.height(), 1,
                                               bounded ? workArea.height()
                                                       : std::numeric_limits<int>::max());
    const base::Rect &over = anchor.isEmpty() ? workArea : anchor;
    const int64_t offset = kCascadeStep * int64_t(depth % kCascadeLength);
    const int64_t areaWidth = bounded ? workArea.width() : 0;
    const int64_t areaHeight = bounded ? workArea.height() : 0;
    const int64_t x = placeAlong(over.x(), over.width(), workArea.x(), areaWidth, width, offset);
    const int64_t y = placeAlong(over.y(), over.height(), workArea.y(), areaHeight, height, offset);
    return base::Rect(int(x), int(y), int(width), int(height));
}

UtilityStack::UtilityStack(WindowManager *manager)
    : m_manager(manager)
{
}

void UtilityStack::setAnchor(Window *anchor)
{
    m_anchor = m_manager->hasWindow(anchor) ? anchor : nullptr;
}

bool UtilityStack::add(Window *window)
{
    if (!m_manager->hasWindow(window) || window->isPopup() || window->isShellWindow()
        || window->transientParent() || window->isInUtilityStack() || window == m_anchor)
        return false;
    const auto depth = uint32_t(members().size());
    window->assignUtilityStack(true);
    window->setPresentationScope(m_anchor ? m_anchor->presentationScope()
                                          : m_manager->activePresentationScope());
    restack(window);
    if (m_manager->hasWindow(window) && window->state()->isNormal()) {
        const Window *reference = m_anchor ? m_anchor : window;
        window->requestBounds(placeUtility(m_manager->workAreaFor(reference),
                                           m_anchor ? m_anchor->bounds() : base::Rect(),
                                           window->bounds().size(), depth));
    }
    return true;
}

std::vector<Window *> UtilityStack::members() const
{
    std::vector<Window *> members;
    for (Window *window : m_manager->windows()) {
        if (window->isInUtilityStack() && !window->transientParent())
            members.push_back(window);
    }
    return members;
}

void UtilityStack::release()
{
    for (Window *window : members()) {
        if (!m_manager->hasWindow(window))
            continue;
        window->assignUtilityStack(false);
        window->setPresentationScope(PresentationScope::Desktop);
        restack(window);
    }
}

Window *UtilityStack::focusAfterClosing() const
{
    Activation *activation = m_manager->activation();
    const std::vector<Window *> &windows = m_manager->windows();
    for (auto it = windows.rbegin(); it != windows.rend(); ++it) {
        Window *window = *it;
        if (window->isInUtilityStack() && window->isVisible() && activation->canActivate(window))
            return window;
    }
    return m_anchor && m_anchor->isVisible() ? activation->activatableFor(m_anchor) : nullptr;
}

void UtilityStack::windowDestroying(const Window *window)
{
    if (window == m_anchor)
        m_anchor = nullptr;
}

void UtilityStack::restack(Window *window)
{
    // The layer follows membership; desks take or give up the window with it.
    m_manager->onWindowStackingChanged(window);
}

} // namespace tilanux::wm
