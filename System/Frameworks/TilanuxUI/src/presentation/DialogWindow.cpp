// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/ColorProvider.h"
#include "ui/DialogWindow.h"

#include <algorithm>
#include <cmath>

#include "base/EventLoop.h"
#include "ui/Application.h"
#include "ui/HeaderButton.h"
#include "ui/Icon.h"
#include "ui/Keys.h"
#include "ui/Label.h"
#include "ui/Painter.h"
#include "ui/PopupGlass.h"
#include "ui/Theme.h"
#include "ui/Translation.h"
#include "ui/Window.h"
#include "ui/WindowControls.h"
#include "ui/WindowHeader.h"

namespace tilanux::ui {

// The dialog's metrics.
static constexpr double kHeaderHeight = 40;
static constexpr double kButtonMargin = 8;
static constexpr double kButton = 28;
static constexpr double kControlsHeaderHeight = window_controls::kDialogHeaderHeight;
static constexpr double kControlsEnd = window_controls::kDialogCloseInset + window_controls::kButton;
static constexpr double kContentPadding = 16;
static constexpr double kTitleSize = 13;
static constexpr double kButtonTextSize = 13;

// Sequoia alert metrics: horizontal compact rhythm matching the reference
// shutdown dialog.
static constexpr double kAlertInset = 20;
static constexpr double kAlertTop = 20;
static constexpr double kAlertIconSize = 52;
static constexpr double kAlertIconGap = 16;
static constexpr double kAlertTitleSize = 14;
static constexpr double kAlertTitleLineHeight = 18;
static constexpr double kAlertTextSize = 12;
static constexpr double kAlertLineHeight = 16;
static constexpr double kAlertLabelSlack = 2;
static constexpr double kAlertTextGap = 6;
static constexpr double kAlertButtonsGap = 16;
static constexpr double kAlertButtonHeight = 26;
static constexpr double kAlertButtonMinWidth = 76;
static constexpr double kAlertButtonSpacing = 8;
static constexpr double kAlertButtonPadding = 14;
// The vertical layout: a narrower column, a larger icon over the title, and
// the reference's smaller type.
static constexpr double kVerticalInset = 16;
static constexpr double kVerticalTop = 18;
static constexpr double kVerticalIconSize = 64;
static constexpr double kVerticalIconGap = 10;
static constexpr double kVerticalTitleSize = 13;
static constexpr double kVerticalTitleLineHeight = 16;
static constexpr double kVerticalTextSize = 11;
static constexpr double kVerticalLineHeight = 14;
static constexpr double kVerticalTextGap = 6;
static constexpr double kVerticalButtonsGap = 14;
static constexpr double kVerticalButtonHeight = 28;
static constexpr int kBold = 700;
static constexpr int kMedium = 500;
// The keyboard focus ring outside a dialog button.
static constexpr double kFocusRing = 3;

// Destroys the window from the event loop, after the event being handled.
static void release(std::unique_ptr<Window>& window)
{
    if (!window)
        return;
    std::shared_ptr<Window> doomed(std::move(window));
    Application::instance()->loop().post([doomed] {});
}

static std::unique_ptr<Window> makeDialogWindow(Window* parent, const std::string& title, bool modal)
{
    auto window = std::make_unique<Window>();
    window->setTitle(title);
    window->setTransientParent(parent, modal);
    window->setUserResizable(false);
    return window;
}

std::string DialogButton::accessibleName() const
{
    return m_label->text();
}

DialogButton::DialogButton(std::string text, bool primary)
    : m_label(addChild<Label>(std::move(text)))
    , m_primary(primary)
{
    m_label->setTextAlignment(Label::TextAlignment::Center);
    m_label->setVerticallyCentered(true);
    m_label->setFontSize(kButtonTextSize);
    m_label->setWeight(kMedium);
    updateTextColor();
}

void DialogButton::setText(std::string text)
{
    m_label->setText(std::move(text));
}

void DialogButton::setPrimary(bool primary)
{
    m_primary = primary;
    updateTextColor();
    requestPaint();
}

void DialogButton::setDestructive(bool destructive)
{
    m_destructive = destructive;
    updateTextColor();
    requestPaint();
}

void DialogButton::updateTextColor()
{
    if (m_destructive)
        m_label->setColor(ColorId::DialogButtonDestructiveText);
    else if (m_primary)
        m_label->setColor(ColorId::DialogButtonProminentText);
    else
        m_label->setColor(ColorId::AlertText);
}

RectF DialogButton::visualRect() const
{
    return localRect().adjusted(-kFocusRing, -kFocusRing, kFocusRing, kFocusRing);
}

SizeF DialogButton::sizeHint() const
{
    const SizeF text = m_label->sizeHint();
    return {std::max(kAlertButtonMinWidth, text.width + 2 * kAlertButtonPadding),
            std::max(kAlertButtonHeight, text.height)};
}

double DialogButton::textWidth() const
{
    return m_label->sizeHint().width;
}

void DialogButton::layout()
{
    m_label->setGeometry(localRect());
}

// Pressing lightens the accent a tenth towards white in dark mode and
// darkens it a tenth towards black in light.
static Color pressedAccent(Color accent)
{
    const double target = Theme::current().darkMode ? 255 : 0;
    const auto mix = [target](uint8_t channel) { return uint8_t(std::lround(channel + (target - channel) * 0.1)); };
    return {mix(accent.r), mix(accent.g), mix(accent.b), accent.a};
}

void DialogButton::paint(Painter& painter)
{
    const Theme& theme = Theme::current();
    const RectF bounds = localRect();
    // Compact Sequoia button: 6px radius, crisp hairline and soft shadow on
    // light secondary plates, vibrant accent fill on primary/destructive.
    const double radius = theme.mediumRadius;
    const bool pressed = isEnabled() && m_pressed;
    if (m_destructive) {
        const Color red = color(ColorId::DialogButtonDestructiveBackground);
        painter.drawRoundedRect(bounds, {radius}, pressed ? pressedAccent(red) : red);
    } else if (m_primary) {
        painter.drawRoundedRect(bounds, {radius}, color(pressed ? ColorId::AccentPrimaryActionPressed
                                                                : ColorId::AccentPrimaryAction));
    } else {
        if (!theme.darkMode && isEnabled() && !pressed) {
            painter.drawOuterShadow(bounds, radius, Corners::Circular, 1.0,
                                    Color::rgb(0x000000).withAlpha(0.08), {0, 0.5});
        }
        painter.drawRoundedRect(
            bounds, {radius},
            color(pressed ? ColorId::DialogButtonBackgroundPressed : ColorId::DialogButtonBackground),
            1 / painter.scale(), color(ColorId::ControlBorder));
    }
    if (hasVisibleFocus()) {
        const Color ring = color(ColorId::DialogButtonFocusRing);
        painter.drawRoundedRect(bounds.adjusted(-kFocusRing, -kFocusRing, kFocusRing, kFocusRing),
                                {radius, -kFocusRing}, Color{0, 0, 0, 0}, 2, ring);
    }
}

// A dialog button fades as a whole when disabled.
void DialogButton::enabledChanged()
{
    setOpacity(isEnabled() ? 1 : 0.5);
}

void DialogButton::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    m_pressed = true;
    requestPaint();
}

void DialogButton::pointerRelease(const PointerEvent& event)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    requestPaint();
    if (localRect().contains(event.position) && onClicked)
        onClicked();
}

// Space presses it and the release clicks; Return is left to the dialog.
bool DialogButton::keyPress(const KeyEvent& event)
{
    if (event.key != key::Space || event.modifiers != NoModifier)
        return false;
    m_pressed = true;
    requestPaint();
    return true;
}

bool DialogButton::keyRelease(const KeyEvent& event)
{
    if (event.key != key::Space || !m_pressed)
        return false;
    m_pressed = false;
    requestPaint();
    if (onClicked)
        onClicked();
    return true;
}

// The dialog's view: the header line with the title and buttons, the
// content below with the dialog's padding.
class DialogWindow::Root : public View
{
public:
    explicit Root(DialogWindow* dialog, std::string title)
        : m_dialog(dialog)
        , m_header(addChild<WindowHeader>(kHeaderHeight))
        , m_back(addChild<HeaderButton>(std::string(), kButton))
        , m_title(addChild<Label>(std::move(title)))
    {
        m_header->setCloseOnly(true);
        m_title->setFontSize(kTitleSize);
        m_title->setTextAlignment(Label::TextAlignment::Center);
        m_title->setVerticallyCentered(true);
        m_back->setGlyph("chevron-left");
        m_back->setVisible(false);
        m_back->onClicked = [this] {
            if (m_dialog->onBack)
                m_dialog->onBack();
        };
    }

    Label* title() const { return m_title; }
    HeaderButton* back() const { return m_back; }
    void setControlsVisible(bool visible)
    {
        m_header->setCloseVisible(visible);
        m_controlsVisible = visible;
        requestLayout();
    }
    View* content() const { return m_content; }
    void setHeight(double height)
    {
        m_height = height;
        requestLayout();
    }
    void setEdgeToEdge(bool edgeToEdge)
    {
        m_edgeToEdge = edgeToEdge;
        requestLayout();
    }

    void setContent(std::unique_ptr<View> view)
    {
        if (m_content)
            takeChild(m_content);
        m_content = view.get();
        addChild(std::move(view));
    }

    double heightForWidth(double width) const override
    {
        if (m_height > 0)
            return m_height;
        const double padding = contentPadding();
        const double content = m_content ? m_content->heightForWidth(width - 2 * padding) : 0;
        return contentTop() + content + padding;
    }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        const double width = geometry().width;
        const double header = headerHeight();
        const double line = (header - kButton) / 2;
        double x = kButtonMargin;
        double left = kContentPadding;
        m_header->setGeometry({0, 0, width, header});
        if (m_controlsVisible) {
            x = kControlsEnd + Theme::current().smallSpacing;
            left = x;
        }
        if (m_back->isVisible()) {
            m_back->setGeometry({x, line, kButton, kButton});
            x += kButton + Theme::current().smallSpacing;
            left = x;
        }
        // Centred on the window: as far from the end as the buttons take at the start.
        m_title->setGeometry({left, line, std::max(0.0, width - 2 * left), kButton});
        if (m_content) {
            const double top = contentTop();
            const double padding = contentPadding();
            m_content->setGeometry({padding, top, width - 2 * padding,
                                    std::max(0.0, geometry().height - top - padding)});
        }
    }

    // The empty parts of the window move it.
    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left && window())
            window()->startMove();
    }

private:
    double headerHeight() const { return m_controlsVisible ? kControlsHeaderHeight : kHeaderHeight; }
    double contentTop() const { return headerHeight(); }
    double contentPadding() const { return m_edgeToEdge ? 0 : kContentPadding; }

    DialogWindow* m_dialog;
    WindowHeader* m_header;
    HeaderButton* m_back;
    Label* m_title;
    View* m_content = nullptr;
    bool m_controlsVisible = true;
    double m_height = 0;
    bool m_edgeToEdge = false;
};

DialogWindow::DialogWindow(Window* parent, std::string title, double width)
    : m_parent(parent)
    , m_width(width)
    , m_window(makeDialogWindow(parent, title, true))
{
    auto root = std::make_unique<Root>(this, std::move(title));
    m_root = root.get();
    m_window->setContentView(std::move(root));
    m_window->onCloseRequested = [this] { close(); };
}

DialogWindow::~DialogWindow() = default;

void DialogWindow::setTitle(std::string title)
{
    m_root->title()->setText(title);
    if (m_window)
        m_window->setTitle(title);
}

void DialogWindow::setContentView(std::unique_ptr<View> view)
{
    m_root->setContent(std::move(view));
}

void DialogWindow::setBackVisible(bool visible)
{
    m_root->back()->setVisible(visible);
}

void DialogWindow::setCloseVisible(bool visible)
{
    m_root->setControlsVisible(visible);
}

void DialogWindow::setHeight(double height)
{
    m_root->setHeight(height);
}

void DialogWindow::setEdgeToEdge(bool edgeToEdge)
{
    m_root->setEdgeToEdge(edgeToEdge);
}

void DialogWindow::show()
{
    if (!m_window)
        return;
    m_window->setTitle(m_root->title()->text());
    m_window->resize({m_width, 0});
    m_window->setFitsContentHeight(true);
    m_window->show();
}

void DialogWindow::close()
{
    release(m_window);
    if (onClosed)
        onClosed();
}

AlertView::AlertView()
    : m_title(addChild<Label>())
    , m_text(addChild<Label>())
    , m_cancel(addChild<DialogButton>())
    , m_confirm(addChild<DialogButton>(std::string(), true))
    , m_topInset(kAlertTop)
{
    m_title->setFontSize(kAlertTitleSize);
    m_title->setFixedLineHeight(kAlertTitleLineHeight);
    m_title->setColor(ColorId::AlertText);
    m_title->setWrap(true);
    m_title->setWeight(kBold);

    m_text->setFontSize(kAlertTextSize);
    m_text->setFixedLineHeight(kAlertLineHeight);
    m_text->setColor(ColorId::AlertText);
    m_text->setWrap(true);
    m_text->setVisible(false);
}

void AlertView::setText(std::string text)
{
    m_text->setVisible(!text.empty());
    m_text->setText(std::move(text));
    requestLayout();
}

void AlertView::setCancelVisible(bool visible)
{
    m_cancel->setVisible(visible);
    requestLayout();
}

void AlertView::setLeadingView(std::unique_ptr<View> view)
{
    if (m_leading) {
        takeChild(m_leading);
        m_leading = nullptr;
    }
    if (view) {
        m_leading = view.get();
        addChild(std::move(view));
    }
    requestLayout();
}

void AlertView::setIconName(std::string iconName)
{
    if (iconName.empty()) {
        setLeadingView(nullptr);
        return;
    }
    setLeadingView(std::make_unique<ThemeIcon>(std::move(iconName), iconSize()));
}

double AlertView::iconSize() const
{
    return m_layout == AlertLayout::Vertical ? kVerticalIconSize : kAlertIconSize;
}

void AlertView::setLayout(AlertLayout layout)
{
    if (m_layout == layout)
        return;
    m_layout = layout;
    const bool vertical = layout == AlertLayout::Vertical;
    const auto alignment = vertical ? Label::TextAlignment::Center : Label::TextAlignment::Left;
    m_title->setTextAlignment(alignment);
    m_title->setFontSize(vertical ? kVerticalTitleSize : kAlertTitleSize);
    m_title->setFixedLineHeight(vertical ? kVerticalTitleLineHeight : kAlertTitleLineHeight);
    m_text->setTextAlignment(alignment);
    m_text->setFontSize(vertical ? kVerticalTextSize : kAlertTextSize);
    m_text->setFixedLineHeight(vertical ? kVerticalLineHeight : kAlertLineHeight);
    if (m_topInset == (vertical ? kAlertTop : kVerticalTop))
        m_topInset = vertical ? kVerticalTop : kAlertTop;
    if (auto* icon = dynamic_cast<ThemeIcon*>(m_leading))
        setIconName(std::string(icon->iconName()));
    requestLayout();
}

void AlertView::setTopInset(double inset)
{
    m_topInset = inset;
    requestLayout();
}

double AlertView::textColumnLeft() const
{
    return m_leading ? kAlertInset + kAlertIconSize + kAlertIconGap : kAlertInset;
}

double AlertView::buttonWidthFor(const DialogButton* button) const
{
    return std::max(kAlertButtonMinWidth, std::ceil(button->textWidth() + 2 * kAlertButtonPadding));
}

double AlertView::preferredWidth() const
{
    if (m_layout != AlertLayout::Vertical)
        return hasLeadingIcon() ? kWidthWithIcon : kWidth;

    // Stacking cannot help once a single translated action exceeds the column.
    double action = buttonWidthFor(m_confirm);
    if (m_cancel->isVisible())
        action = std::max(action, buttonWidthFor(m_cancel));
    return std::clamp(action + 2 * kVerticalInset, kVerticalWidth, kWidthWithIcon);
}

// Two equal halves, each wide enough for its own label.
bool AlertView::verticalButtonsShareRow(double rowWidth) const
{
    if (!m_cancel->isVisible())
        return false;
    const double half = (rowWidth - kAlertButtonSpacing) / 2;
    return buttonWidthFor(m_cancel) <= half && buttonWidthFor(m_confirm) <= half;
}

bool AlertView::buttonsSideBySide(double rowWidth) const
{
    if (!m_cancel->isVisible())
        return false;
    return buttonWidthFor(m_cancel) + kAlertButtonSpacing + buttonWidthFor(m_confirm) <= rowWidth;
}

SizeF AlertView::sizeHint() const
{
    const double width = preferredWidth();
    return {width, heightForWidth(width)};
}

double AlertView::heightForWidth(double width) const
{
    if (m_layout == AlertLayout::Vertical) {
        const double textWidth = std::max(1.0, width - 2 * kVerticalInset);
        double y = m_topInset;
        if (m_leading)
            y += kVerticalIconSize + kVerticalIconGap;
        y += m_title->heightForWidth(textWidth) + kAlertLabelSlack;
        if (m_text->isVisible())
            y += kVerticalTextGap + m_text->heightForWidth(textWidth) + kAlertLabelSlack;
        y += kVerticalButtonsGap;
        const int rows = m_cancel->isVisible() && !verticalButtonsShareRow(textWidth) ? 2 : 1;
        y += rows * kVerticalButtonHeight + (rows - 1) * kAlertButtonSpacing + kVerticalInset;
        return std::ceil(y);
    }
    const double left = textColumnLeft();
    const double textWidth = std::max(1.0, width - left - kAlertInset);
    double bodyHeight = m_title->heightForWidth(textWidth) + kAlertLabelSlack;
    if (m_text->isVisible())
        bodyHeight += kAlertTextGap + m_text->heightForWidth(textWidth) + kAlertLabelSlack;
    if (m_leading)
        bodyHeight = std::max(bodyHeight, kAlertIconSize);
    const double rowWidth = std::max(1.0, width - left - kAlertInset);
    const int rows = buttonsSideBySide(rowWidth) || !m_cancel->isVisible() ? 1 : 2;
    const double height = m_topInset + bodyHeight + kAlertButtonsGap
        + rows * kAlertButtonHeight + (rows - 1) * kAlertButtonSpacing + kAlertInset;
    return std::ceil(height);
}

void AlertView::layout()
{
    const double width = geometry().width;
    if (m_layout == AlertLayout::Vertical) {
        const double textWidth = std::max(1.0, width - 2 * kVerticalInset);
        double y = m_topInset;
        if (m_leading) {
            m_leading->setGeometry({std::round((width - kVerticalIconSize) / 2), y, kVerticalIconSize,
                                    kVerticalIconSize});
            y += kVerticalIconSize + kVerticalIconGap;
        }
        const double titleHeight = m_title->heightForWidth(textWidth);
        m_title->setGeometry({kVerticalInset, y, textWidth, titleHeight});
        y += titleHeight + kAlertLabelSlack;
        if (m_text->isVisible()) {
            y += kVerticalTextGap;
            const double textHeight = m_text->heightForWidth(textWidth);
            m_text->setGeometry({kVerticalInset, y, textWidth, textHeight});
            y += textHeight + kAlertLabelSlack;
        }
        y += kVerticalButtonsGap;
        if (!m_cancel->isVisible()) {
            m_confirm->setGeometry({kVerticalInset, y, textWidth, kVerticalButtonHeight});
            return;
        }
        if (verticalButtonsShareRow(textWidth)) {
            // Cancel first, the default action at the end.
            const double half = std::floor((textWidth - kAlertButtonSpacing) / 2);
            m_cancel->setGeometry({kVerticalInset, y, half, kVerticalButtonHeight});
            m_confirm->setGeometry({width - kVerticalInset - half, y, half, kVerticalButtonHeight});
            return;
        }
        // Stacked, the default action on top.
        m_confirm->setGeometry({kVerticalInset, y, textWidth, kVerticalButtonHeight});
        m_cancel->setGeometry({kVerticalInset, y + kVerticalButtonHeight + kAlertButtonSpacing, textWidth,
                               kVerticalButtonHeight});
        return;
    }
    const double left = textColumnLeft();
    const double textWidth = std::max(1.0, width - left - kAlertInset);
    if (m_leading)
        m_leading->setGeometry({kAlertInset, m_topInset, kAlertIconSize, kAlertIconSize});
    double y = m_topInset;
    const double titleHeight = m_title->heightForWidth(textWidth);
    m_title->setGeometry({left, y, textWidth, titleHeight});
    y += titleHeight + kAlertLabelSlack;
    if (m_text->isVisible()) {
        y += kAlertTextGap;
        const double textHeight = m_text->heightForWidth(textWidth);
        m_text->setGeometry({left, y, textWidth, textHeight});
        y += textHeight + kAlertLabelSlack;
    }
    if (m_leading)
        y = std::max(y, m_topInset + kAlertIconSize);
    y += kAlertButtonsGap;
    const double right = width - kAlertInset;
    const double rowWidth = std::max(1.0, right - left);
    if (!m_cancel->isVisible()) {
        const double confirmW = std::min(rowWidth, buttonWidthFor(m_confirm));
        m_confirm->setGeometry({right - confirmW, y, confirmW, kAlertButtonHeight});
        return;
    }
    if (buttonsSideBySide(rowWidth)) {
        const double confirmW = buttonWidthFor(m_confirm);
        const double cancelW = buttonWidthFor(m_cancel);
        m_confirm->setGeometry({right - confirmW, y, confirmW, kAlertButtonHeight});
        m_cancel->setGeometry({right - confirmW - kAlertButtonSpacing - cancelW, y, cancelW, kAlertButtonHeight});
        return;
    }
    m_confirm->setGeometry({left, y, rowWidth, kAlertButtonHeight});
    m_cancel->setGeometry({left, y + kAlertButtonHeight + kAlertButtonSpacing, rowWidth, kAlertButtonHeight});
}

AlertDialog::AlertDialog(Window* parent, std::string title, std::string text, Purpose purpose)
    : m_parent(parent)
    , m_title(std::move(title))
    , m_text(std::move(text))
    , m_purpose(purpose)
    , m_confirm(purpose == Purpose::Confirmation ? tr("Confirm") : tr("OK"))
    , m_cancel(tr("Cancel"))
    , m_cancelVisible(purpose == Purpose::Confirmation)
{
    m_languageChanged = Application::instance()->languageChanged.connect([this] {
        setButtonTexts(m_defaultConfirm ? (m_purpose == Purpose::Confirmation ? tr("Confirm") : tr("OK")) : m_confirm, m_defaultCancel ? tr("Cancel") : m_cancel);
    });
}

AlertDialog::~AlertDialog() = default;

void AlertDialog::setConfirmText(std::string text)
{
    m_defaultConfirm = false;
    setButtonTexts(std::move(text), m_cancel);
}

void AlertDialog::setCancelText(std::string text)
{
    m_defaultCancel = false;
    setButtonTexts(m_confirm, std::move(text));
}

void AlertDialog::setButtonTexts(std::string confirm, std::string cancel)
{
    m_confirm = std::move(confirm);
    m_cancel = std::move(cancel);
    if (!m_window)
        return;
    m_alert->confirm()->setText(m_confirm);
    m_alert->cancel()->setText(m_cancel);
    m_window->resize({m_alert->preferredWidth(), 0});
}

void AlertDialog::setIconName(std::string iconName)
{
    m_iconName = std::move(iconName);
    if (m_window)
        m_alert->setIconName(m_iconName);
}

void AlertDialog::setDestructive(bool destructive)
{
    m_destructive = destructive;
}

void AlertDialog::setCancelVisible(bool visible)
{
    m_cancelVisible = visible;
}

void AlertDialog::setTitle(std::string title)
{
    m_title = std::move(title);
    if (m_window) {
        m_window->setTitle(m_title);
        m_alert->title()->setText(m_title);
    }
}

void AlertDialog::setText(std::string text)
{
    m_text = std::move(text);
    if (m_window)
        m_alert->setText(m_text);
}

// The dialog's content, with the window controls over its corner when
// there is no Cancel button to do their work.
class ConfirmContent final : public View
{
public:
    ConfirmContent(std::unique_ptr<View> content, bool controls)
        : m_content(content.get())
    {
        addChild(std::move(content));
        if (controls) {
            m_header = addChild<WindowHeader>(kControlsHeaderHeight);
            m_header->setCloseOnly(true);
        }
    }

    SizeF sizeHint() const override { return m_content->sizeHint(); }
    double heightForWidth(double width) const override { return m_content->heightForWidth(width); }
    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        const RectF bounds = localRect();
        m_content->setGeometry(bounds);
        if (m_header)
            m_header->setGeometry({0, 0, bounds.width, kControlsHeaderHeight});
        if (window() && window()->backgroundGlassAvailable())
            window()->setBackgroundBlur(bounds, Theme::current().windowRadius);
    }

    void paint(Painter&) override
    {
        Window* window = this->window();
        if (!window || !window->backgroundGlassAvailable())
            return;
        const bool darkMode = Theme::current().darkMode;
        if (m_darkMode == darkMode)
            return;
        m_darkMode = darkMode;
        // The menus' glass, its tint thicker: a dialog sits over the
        // middle of the screen, where the backdrop greys a thin one.
        window->setBackgroundGlass(popupGlass(darkMode, SurfaceRole::Dialog));
    }

    // The empty parts of the window move it.
    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left && window())
            window()->startMove();
    }

private:
    View* m_content;
    WindowHeader* m_header = nullptr;
    std::optional<bool> m_darkMode;
};

void AlertDialog::show()
{
    m_window = makeDialogWindow(m_parent, m_title, true);
    // The menus' glass where the compositor draws it, else an opaque body.
    if (m_window->backgroundGlassAvailable())
        PopupGlass::prepare(*m_window);
    else
        m_window->setBackgroundColor(ColorId::AlertBackground);
    m_window->onCloseRequested = [this] { finish(false); };

    auto alert = std::make_unique<AlertView>();
    m_alert = alert.get();
    alert->setLayout(m_purpose == Purpose::Confirmation ? AlertLayout::Vertical : AlertLayout::Horizontal);
    alert->setIconName(m_iconName);
    // Under the window controls' line when they show.
    if (!m_cancelVisible)
        alert->setTopInset(kControlsHeaderHeight);
    alert->title()->setText(m_title);
    alert->setText(m_text);
    alert->setCancelVisible(m_cancelVisible);
    DialogButton* cancel = alert->cancel();
    DialogButton* confirm = alert->confirm();
    cancel->setText(m_cancel);
    cancel->onClicked = [this] { finish(false); };
    confirm->setText(m_confirm);
    confirm->setDestructive(m_destructive);
    confirm->onClicked = [this] { finish(true); };

    m_window->addShortcut(NoModifier, key::Escape, [this] { finish(false); });
    const auto activate = [this, cancel, confirm] {
        if (!m_window)
            return;
        auto* focused = m_window->focusView();
        if (focused == cancel)
            finish(false);
        else if (confirm->isEnabled() && (focused == confirm || (!focused && !m_destructive)))
            finish(true);
    };
    m_window->addShortcut(NoModifier, key::Return, activate);
    m_window->addShortcut(NoModifier, key::KeypadEnter, activate);
    m_window->setContentView(std::make_unique<ConfirmContent>(std::move(alert), !m_cancelVisible));
    // Measure with the parent output's text scale, including fractional hinting.
    m_window->resize({m_alert->preferredWidth(), 0});
    m_window->setFitsContentHeight(true);
    // A destructive action waits for a deliberate choice.
    (m_destructive && m_cancelVisible ? cancel : confirm)->setFocus();
    m_window->show();
}

void AlertDialog::finish(bool accepted)
{
    if (!m_window)
        return;
    release(m_window);
    if (accepted && onAccepted)
        onAccepted();
    else if (!accepted && onRejected)
        onRejected();
}

// The title's line.
static constexpr double kSlot = 32;

class Panel::Root : public View
{
public:
    explicit Root(bool closeButton)
    {
        if (closeButton) {
            m_controls = addChild<WindowHeader>();
            m_controls->setCloseOnly(true);
        }
    }

    void setHeaderTitle(const std::string& text)
    {
        if (!m_title) {
            m_title = addChild<Label>();
            m_title->setFontSize(14);
            m_title->setVerticallyCentered(true);
        }
        m_title->setText(text);
        m_title->setColor(ColorId::Text);
        requestLayout();
    }

    void setContent(std::unique_ptr<View> content, double width, double padding)
    {
        if (m_content) {
            std::shared_ptr<View> old = takeChild(m_content);
        }
        m_content = content.get();
        addChild(std::move(content));
        if (m_controls)
            raiseChild(m_controls);
        m_width = width;
        m_horizontal = m_top = m_bottom = padding;
    }

    void setGeometryRules(double horizontal, double top, double bottom, double header, double buttonMargin)
    {
        m_horizontal = horizontal;
        m_top = top;
        m_bottom = bottom;
        m_header = header;
        m_buttonMargin = buttonMargin;
        if (m_controls)
            m_controls->setButtonMargin(buttonMargin);
    }

    double fittedHeight() const
    {
        return m_content ? std::ceil(m_content->heightForWidth(m_width - m_horizontal * 2)) + m_header + m_top + m_bottom
                         : 0;
    }

    double width() const { return m_width; }
    void fitWidth()
    {
        if (m_content)
            m_width = std::ceil(m_content->sizeHint().width) + m_horizontal * 2;
    }
    void setContentWidth(double width) { m_width = width; }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        const double width = geometry().width - m_horizontal * 2;
        if (m_content)
            m_content->setGeometry({m_horizontal, m_header + m_top, width, m_content->heightForWidth(width)});
        if (m_controls)
            m_controls->setGeometry({0, 0, geometry().width, std::max(m_header, m_buttonMargin * 2 + kSlot)});
        if (m_title) {
            const double inset = window_controls::kDialogCloseInset;
            const double controls = inset + window_controls::kButton;
            const double left = m_controls ? controls + Theme::current().smallSpacing : 16;
            if (m_controls)
                m_title->setGeometry({left, inset, std::max(0.0, geometry().width - 2 * left), window_controls::kButton});
            else
                m_title->setGeometry({left, m_buttonMargin, std::max(0.0, geometry().width - left - m_buttonMargin), kSlot});
        }
    }

    // Dragging anywhere moves the window.
    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left && window())
            window()->startMove();
    }

private:
    View* m_content = nullptr;
    WindowHeader* m_controls = nullptr;
    Label* m_title = nullptr;
    double m_width = 480;
    double m_horizontal = 16;
    double m_top = 16;
    double m_bottom = 16;
    double m_header = 0;
    double m_buttonMargin = 8;
};

Panel::Panel(std::string title, bool closeButton)
    : m_title(std::move(title))
    , m_closeButton(closeButton)
{
}

Panel::~Panel() = default;

void Panel::setContentFactory(std::function<std::unique_ptr<View>()> factory, double width,
                                        double padding)
{
    m_factory = std::move(factory);
    m_width = width;
    m_padding = padding;
}

void Panel::setWidth(double width)
{
    m_width = width;
    fit();
}

void Panel::setHeader(double height, double buttonMargin)
{
    m_header = height;
    m_buttonMargin = buttonMargin;
}

void Panel::setHeaderTitle(std::string title)
{
    m_headerTitle = std::move(title);
    if (m_root)
        m_root->setHeaderTitle(m_headerTitle);
    if (m_window)
        m_window->setTitle(m_headerTitle);
}

void Panel::setPadding(double horizontal, double top, double bottom)
{
    m_horizontal = horizontal;
    m_top = top;
    m_bottom = bottom;
}

void Panel::fit()
{
    if (!m_window)
        return;
    if (m_width > 0)
        m_root->setContentWidth(m_width);
    const SizeF size {m_root->width(), m_root->fittedHeight()};
    m_window->setMinimumSize(size);
    m_window->setMaximumSize(size);
    m_window->resize(size);
    m_root->requestLayout();
}

void Panel::show()
{
    if (m_window) {
        fit();
        m_window->activate();
        return;
    }
    m_window = makeDialogWindow(m_parent, m_title, m_modal);
    if (!m_parent)
        m_window->setSkipTaskbar(true);
    auto root = std::make_unique<Root>(m_closeButton);
    m_root = root.get();
    m_window->setContentView(std::move(root));
    m_window->setBackgroundColor(ColorId::SecondBackground);
    m_window->onCloseRequested = [this] {
        if (onCloseRequested)
            onCloseRequested();
    };
    m_window->addShortcut(NoModifier, key::Escape, [this] {
        if (onCloseRequested)
            onCloseRequested();
    });
    if (m_factory)
        m_root->setContent(m_factory(), m_width, m_padding);
    m_root->setGeometryRules(m_horizontal < 0 ? m_padding : m_horizontal, m_top < 0 ? m_padding : m_top,
                             m_bottom < 0 ? m_padding : m_bottom, m_header, m_buttonMargin);
    // No width given: the content's own implicit width.
    if (!m_headerTitle.empty())
        m_root->setHeaderTitle(m_headerTitle);
    if (m_width <= 0)
        m_root->fitWidth();
    fit();
    m_window->show();
}

void Panel::setTitle(std::string title)
{
    m_title = std::move(title);
    if (m_window)
        m_window->setTitle(m_title);
}

void Panel::rebuildContent()
{
    if (!m_window || !m_factory)
        return;
    m_root->setContent(m_factory(), m_width, m_padding);
    m_root->setGeometryRules(m_horizontal < 0 ? m_padding : m_horizontal, m_top < 0 ? m_padding : m_top,
                             m_bottom < 0 ? m_padding : m_bottom, m_header, m_buttonMargin);
    if (m_width <= 0)
        m_root->fitWidth();
    fit();
}

void Panel::hide()
{
    if (!m_window)
        return;
    m_root = nullptr;
    release(m_window);
}

} // namespace tilanux::ui
