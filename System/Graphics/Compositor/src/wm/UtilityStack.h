// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_WM_UTILITY_STACK_H_
#define TILANUX_WM_UTILITY_STACK_H_

#include <cstdint>
#include <vector>

#include "base/Geometry.h"

namespace tilanux::wm {

class Window;
class WindowManager;

// Centered over `anchor` (the work area when empty), cascaded by `depth`, no
// larger than `workArea` and inside it. An empty work area constrains nothing.
base::Rect placeUtility(const base::Rect &workArea, const base::Rect &anchor,
                        const base::Size &size, uint32_t depth);

// Windows kept over one anchor window. A window joins only by presenting an
// activation token the compositor issued for the stack, never by its app id,
// title or process; transient children follow their parent in and out.
// Members cannot be moved interactively or minimized, keep their bounds inside
// the work area, and stack above ordinary windows and below every
// always-on-top and system window.
class UtilityStack
{
public:
    explicit UtilityStack(WindowManager *manager);
    UtilityStack(const UtilityStack &) = delete;
    UtilityStack &operator=(const UtilityStack &) = delete;

    // Null clears it. Members are placed over it, take its presentation scope
    // when they join, and hand it the focus when the last of them closes.
    void setAnchor(Window *anchor);

    Window *anchor() const { return m_anchor; }

    // False for a popup, a shell window, a transient child, the anchor or a
    // member. Joins with the anchor's scope, else the active one.
    bool add(Window *window);

    // Top-level members, bottom to top.
    std::vector<Window *> members() const;

    // Members become ordinary Desktop windows in the normal layer. Apply in
    // the same turn as the scope that shows them.
    void release();

    // Called by WindowManager once `closing` is out of the stacking order.
    Window *focusAfterClosing() const;
    void windowDestroying(const Window *window);

private:
    void restack(Window *window);

    WindowManager *m_manager = nullptr;
    // Cleared by windowDestroying() before the window goes.
    Window *m_anchor = nullptr;
};

} // namespace tilanux::wm

#endif // TILANUX_WM_UTILITY_STACK_H_
