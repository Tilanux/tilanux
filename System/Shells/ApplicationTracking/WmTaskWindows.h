// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_COMMON_WM_TASK_WINDOWS_H_
#define TILANUX_SHELL_COMMON_WM_TASK_WINDOWS_H_

#include <unordered_map>
#include <vector>

#include "compositor/SurfaceObserver.h"
#include "Shells/ApplicationTracking/TaskWindows.h"
#include "wm/WindowObserver.h"

namespace tilanux::wm {
class Window;
class WindowManager;
} // namespace tilanux::wm

namespace tilanux::shell {

// Shell windows, popups and windows outside the active presentation are left out.
class WmTaskWindows : public TaskWindows, private wm::WindowObserver, private compositor::SurfaceObserver
{
public:
    explicit WmTaskWindows(wm::WindowManager &manager);
    ~WmTaskWindows() override;

    WmTaskWindows(const WmTaskWindows &) = delete;
    WmTaskWindows &operator=(const WmTaskWindows &) = delete;

    std::vector<uint64_t> windows() const override { return m_order; }
    const TaskWindow *window(uint64_t id) const override;
    uint64_t activeWindow() const override { return m_activeWindow; }
    const ui::Bitmap *minimizedSnapshot(uint64_t id) const override;

    void activate(uint64_t id) override;
    void minimize(uint64_t id) override;
    void setHidden(uint64_t id, bool hidden) override;
    void close(uint64_t id) override;
    void quitApplication(uint64_t id) override;
    void hideApplication(uint64_t id) override;
    void hideOtherApplications(uint64_t keep) override;

private:
    void observe(wm::Window *window);
    void forget(wm::Window *window);
    void withdraw(uint64_t id);
    void refresh(wm::Window *window);
    void updateActiveWindow();
    wm::Window *resolve(uint64_t id) const;
    TaskWindow describe(wm::Window *window) const;

    void onWindowBoundsChanged(wm::Window *window, const base::Rect &oldBounds) override;
    void onWindowStateTypeChanged(wm::Window *window, wm::WindowStateType oldType) override;
    void onWindowActivationChanged(wm::Window *window, bool active) override;
    void onWindowTransientParentChanged(wm::Window *window, wm::Window *oldParent) override;
    void onWindowResponsiveChanged(wm::Window *window) override;
    void onWindowApplicationIdChanged(wm::Window *window) override;
    void onWindowTitleChanged(wm::Window *window) override;
    void onWindowHiddenChanged(wm::Window *window) override;
    void onWindowPresentationChanged(wm::Window *window) override;
    void onWindowMinimizedSnapshotChanged(wm::Window *window) override;
    void onWindowMinimizeLanded(wm::Window *window) override;
    void onWindowDestroying(wm::Window *window) override;

    void onSurfaceDestroying(compositor::Surface *surface) override;
    void onSurfaceMenuChanged(compositor::Surface *surface) override;
    void onSurfaceWindowHintsChanged(compositor::Surface *surface) override;

    wm::WindowManager &m_manager;
    // Includes unannounced windows: a change of app id can announce a shell
    // window.
    std::vector<wm::Window *> m_observed;
    std::unordered_map<wm::Window *, compositor::Surface *> m_surfaces;
    std::vector<uint64_t> m_order;
    std::unordered_map<uint64_t, TaskWindow> m_windows;
    // Announced windows, most recently active first.
    std::vector<uint64_t> m_history;
    uint64_t m_activeWindow = 0;
    base::Subscription m_windowAdded;
    base::Subscription m_windowRemoved;
    base::Subscription m_activeChanged;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_COMMON_WM_TASK_WINDOWS_H_
