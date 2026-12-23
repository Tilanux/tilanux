// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_CLIPBOARD_CLIPBOARD_PICKER_H_
#define TILANUX_SHELL_CLIPBOARD_CLIPBOARD_PICKER_H_

#include <memory>
#include <vector>

#include "base/Geometry.h"
#include "base/Signal.h"
#include "Shells/Hosting/Shell.h"

namespace tilanux::shell {

class ClipboardHistory;
class ClipboardPickerView;
class ShellWindow;

// As a Picker window it only borrows the keyboard: the application in front stays
// active and receives the paste. Losing the keyboard while shown closes it.
// `history` outlives it: the history is the session's, the picker the desktop's.
class ClipboardPicker : public Component
{
public:
    ClipboardPicker(Shell *shell, ClipboardHistory &history);
    ~ClipboardPicker() override;

    ClipboardHistory &history() const { return m_history; }
    ShellWindow *window() const { return m_window.get(); }
    ClipboardPickerView *view() const { return m_view; }

    bool isOpen() const;
    void open();
    void close();
    void toggle();

    base::Rect geometry() const;

private:
    void place();
    void applyGlass();

    Shell *m_shell;
    ClipboardHistory &m_history;
    std::unique_ptr<ShellWindow> m_window;
    ClipboardPickerView *m_view = nullptr;
    // The keyboard arrives after the window maps; only losing it counts.
    bool m_hadKeyboard = false;
    int m_glassDark = -1;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_CLIPBOARD_CLIPBOARD_PICKER_H_
