// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "base/Signal.h"
#include "ui/View.h"

namespace tilanux::ui {

class Label;
class Window;

// A dialog button: a flat pill with no edge, in the accent colour when
// primary, red tinted when it confirms something that cannot be undone.
class DialogButton : public View
{
public:
    AccessibleRole accessibleRole() const override { return AccessibleRole::Button; }
    std::string accessibleName() const override;
    explicit DialogButton(std::string text = {}, bool primary = false);

    void setText(std::string text);
    void setPrimary(bool primary);
    void setDestructive(bool destructive);

    SizeF sizeHint() const override;
    // The width of its text alone.
    double textWidth() const;
    RectF visualRect() const override;
    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

    std::function<void()> onClicked;

protected:
    void layout() override;
    void paint(Painter& painter) override;
    void enabledChanged() override;
    void pointerPress(const PointerEvent& event) override;
    void pointerRelease(const PointerEvent& event) override;
    bool keyPress(const KeyEvent& event) override;
    bool keyRelease(const KeyEvent& event) override;

private:
    void updateTextColor();

    Label* m_label;
    bool m_primary;
    bool m_destructive = false;
    bool m_pressed = false;
};

// How an alert arranges its parts.
enum class AlertLayout {
    // A system decision (shut down, restart, log out): the icon at the
    // start, the title and text beside it, the buttons at the end of a row
    // below, stacking only when they do not fit.
    Horizontal,
    // An application's confirmation (deleting, emptying the Trash): a narrow
    // centred column of icon, title and text, the buttons sharing one row at
    // equal widths, or stacked default-first when their labels need more.
    Vertical,
};

// An alert's content in one of the layouts above.

class AlertView : public View
{
public:
    static constexpr double kWidth = 340;
    static constexpr double kWidthWithIcon = 420;
    static constexpr double kVerticalWidth = 260;

    AlertView();

    Label* title() const { return m_title; }
    // Hidden while empty.
    Label* text() const { return m_text; }
    DialogButton* cancel() const { return m_cancel; }
    DialogButton* confirm() const { return m_confirm; }

    void setText(std::string text);
    void setCancelVisible(bool visible);
    // Optional leading icon (e.g. system badge or app icon) shown beside the
    // title and body text.
    void setLeadingView(std::unique_ptr<View> view);
    void setIconName(std::string iconName);
    bool hasLeadingIcon() const { return m_leading != nullptr; }
    void setLayout(AlertLayout layout);
    AlertLayout layoutMode() const { return m_layout; }
    double preferredWidth() const
    {
        if (m_layout == AlertLayout::Vertical)
            return kVerticalWidth;
        return hasLeadingIcon() ? kWidthWithIcon : kWidth;
    }
    // Room left above the title, for window controls over it.
    void setTopInset(double inset);

    SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void layout() override;

private:
    bool buttonsSideBySide(double rowWidth) const;
    bool verticalButtonsShareRow(double rowWidth) const;
    double iconSize() const;
    double textColumnLeft() const;
    double buttonWidthFor(const DialogButton* button) const;

    View* m_leading = nullptr;
    Label* m_title;
    Label* m_text;
    DialogButton* m_cancel;
    DialogButton* m_confirm;
    double m_topInset;
    AlertLayout m_layout = AlertLayout::Horizontal;
};

// A dialog: a modal window over its parent, its title on the line of
// its window controls and its height that of its content.
class DialogWindow
{
public:
    DialogWindow(Window* parent, std::string title, double width = 400);
    virtual ~DialogWindow();

    DialogWindow(const DialogWindow&) = delete;
    DialogWindow& operator=(const DialogWindow&) = delete;

    void setTitle(std::string title);
    void setContentView(std::unique_ptr<View> view);
    template<typename T, typename... Args>
    T* setContent(Args&&... args)
    {
        auto view = std::make_unique<T>(std::forward<Args>(args)...);
        T* content = view.get();
        setContentView(std::move(view));
        return content;
    }
    // A back button, before the title, for pages that replace each other.
    void setBackVisible(bool visible);
    // The close control; hidden for dialogs whose own Cancel or Close
    // button closes them.
    void setCloseVisible(bool visible);
    // The whole window's height, the content taking what the header and the
    // padding leave; 0, the default, takes the content's own height.
    void setHeight(double height);
    // The content reaching the window's sides and bottom, for a scroll view
    // whose bar runs at the dialog's edge; the content then keeps its own
    // margins.
    void setEdgeToEdge(bool edgeToEdge);

    void show();
    // Goes once the event being handled is over.
    void close();
    Window* window() const { return m_window.get(); }

    std::function<void()> onBack;
    std::function<void()> onClosed;

private:
    class Root;

    Window* m_parent;
    double m_width;
    std::unique_ptr<Window> m_window;
    Root* m_root;
};

// A confirmation: a title, an explanation and two buttons, the
// confirming one in the accent colour or, when it destroys something, red.
class AlertDialog
{
public:
    enum class Purpose { Confirmation, Information, Warning, Error };
    AlertDialog(Window* parent, std::string title, std::string text = {},
                Purpose purpose = Purpose::Confirmation);
    ~AlertDialog();

    // Also while shown. Buttons left at "Confirm" and "Cancel" follow the
    // session language themselves.
    void setTitle(std::string title);
    void setText(std::string text);
    void setConfirmText(std::string text);
    void setCancelText(std::string text);
    void setDestructive(bool destructive);
    void setCancelVisible(bool visible);
    // A themed icon over the title, such as the application's or one naming
    // what the decision is about; none by default.
    void setIconName(std::string iconName);

    void show();
    Window* window() const { return m_window.get(); }

    std::function<void()> onAccepted;
    std::function<void()> onRejected;

private:
    void finish(bool accepted);
    void setButtonTexts(std::string confirm, std::string cancel);

    Window* m_parent;
    std::string m_title;
    std::string m_text;
    Purpose m_purpose;
    std::string m_confirm;
    std::string m_cancel;
    bool m_destructive = false;
    bool m_cancelVisible = true;
    std::string m_iconName;
    std::unique_ptr<Window> m_window;
    AlertView* m_alert = nullptr;
    bool m_defaultConfirm = true;
    bool m_defaultCancel = true;
    base::Subscription m_languageChanged;
};

// A reusable utility or progress panel. Closing releases its surface while
// the operation and its content factory can survive the parent window.
class Panel
{
public:
    // closeButton: the window controls, the close one alone enabled.
    Panel(std::string title, bool closeButton);
    virtual ~Panel();

    Panel(const Panel&) = delete;
    Panel& operator=(const Panel&) = delete;

    // Null while hidden: a hidden dialog has no window, since a Wayland
    // window cannot be unmapped and shown again.
    Window* window() const { return m_window.get(); }
    // Makes the content each time the dialog shows, laid out at the width
    // less the padding on every side.
    void setContentFactory(std::function<std::unique_ptr<View>()> factory, double width, double padding);
    void setWidth(double width);
    // The window it belongs to, from the next show; null for none.
    void setParentWindow(Window* parent, bool modal = false)
    {
        m_parent = parent;
        m_modal = modal;
    }
    Window* parentWindow() const { return m_parent; }
    void setHeader(double height, double buttonMargin);
    void setHeaderTitle(std::string title);
    // Paddings other than the one on every side: left/right and top/bottom.
    void setPadding(double horizontal, double top, double bottom);
    // After the content's size may have changed.
    void fit();
    void show();
    void hide();
    bool isShown() const { return m_window != nullptr; }
    void setTitle(std::string title);
    // Makes the content of a shown dialog again, in place.
    void rebuildContent();
    // After the session language changed, for a dialog to take its text again.
    virtual void retranslate() {}

    // Escape, the close button or the compositor's close.
    std::function<void()> onCloseRequested;

private:
    class Root;

    std::string m_title;
    bool m_closeButton;
    std::function<std::unique_ptr<View>()> m_factory;
    double m_width = 480;
    double m_padding = 16;
    double m_horizontal = -1;
    double m_top = -1;
    double m_bottom = -1;
    double m_header = 0;
    double m_buttonMargin = 8;
    std::string m_headerTitle;
    Window* m_parent = nullptr;
    bool m_modal = false;
    std::unique_ptr<Window> m_window;
    Root* m_root = nullptr;
};

} // namespace tilanux::ui
