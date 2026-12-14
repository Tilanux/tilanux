// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/color_provider.h"
#include "ui/dialog_window.h"

#include <algorithm>
#include <cmath>

#include "base/event_loop.h"
#include "ui/application.h"
#include "ui/header_button.h"
#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/popup_glass.h"
#include "ui/theme.h"
#include "ui/translation.h"
#include "ui/window.h"
#include "ui/window_controls.h"
#include "ui/window_header.h"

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
    , m_window(std::make_unique<Window>())
{
    auto root = std::make_unique<Root>(this, std::move(title));
    m_root = root.get();
    m_window->setContentView(std::move(root));
    m_window->setTransientParent(parent, true);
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

ConfirmDialog::ConfirmDialog(Window* parent, std::string title, std::string text)
    : m_parent(parent)
    , m_title(std::move(title))
    , m_text(std::move(text))
    , m_confirm(tr("Confirm"))
    , m_cancel(tr("Cancel"))
{
    m_languageChanged = Application::instance()->languageChanged.connect([this] {
        setButtonTexts(m_defaultConfirm ? tr("Confirm") : m_confirm, m_defaultCancel ? tr("Cancel") : m_cancel);
    });
}

ConfirmDialog::~ConfirmDialog() = default;

void ConfirmDialog::setConfirmText(std::string text)
{
    m_defaultConfirm = false;
    setButtonTexts(std::move(text), m_cancel);
}

void ConfirmDialog::setCancelText(std::string text)
{
    m_defaultCancel = false;
    setButtonTexts(m_confirm, std::move(text));
}

void ConfirmDialog::setButtonTexts(std::string confirm, std::string cancel)
{
    m_confirm = std::move(confirm);
    m_cancel = std::move(cancel);
    if (!m_window)
        return;
    m_alert->confirm()->setText(m_confirm);
    m_alert->cancel()->setText(m_cancel);
    m_window->resize({m_alert->preferredWidth(), 0});
}

void ConfirmDialog::setIconName(std::string iconName)
{
    m_iconName = std::move(iconName);
    if (m_window)
        m_alert->setIconName(m_iconName);
}

void ConfirmDialog::setDestructive(bool destructive)
{
    m_destructive = destructive;
}

void ConfirmDialog::setCancelVisible(bool visible)
{
    m_cancelVisible = visible;
}

void ConfirmDialog::setTitle(std::string title)
{
    m_title = std::move(title);
    if (m_window) {
        m_window->setTitle(m_title);
        m_alert->title()->setText(m_title);
    }
}

void ConfirmDialog::setText(std::string text)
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
        GlassMaterial glass = popupGlass(darkMode);
        glass.tintAlpha = 0.8;
        window->setBackgroundGlass(glass);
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

void ConfirmDialog::show()
{
    m_window = std::make_unique<Window>();
    // The menus' glass where the compositor draws it, else an opaque body.
    if (m_window->backgroundGlassAvailable())
        PopupGlass::prepare(*m_window);
    else
        m_window->setBackgroundColor(ColorId::AlertBackground);
    m_window->setTransientParent(m_parent, true);
    m_window->setTitle(m_title);
    m_window->onCloseRequested = [this] { finish(false); };

    auto alert = std::make_unique<AlertView>();
    m_alert = alert.get();
    alert->setLayout(AlertLayout::Vertical);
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

    // Escape cancels; Return confirms even while Cancel has the focus.
    m_window->addShortcut(NoModifier, key::Escape, [this] { finish(false); });
    m_window->addShortcut(NoModifier, key::Return, [this] { finish(true); });
    m_window->addShortcut(NoModifier, key::KeypadEnter, [this] { finish(true); });
    const double width = alert->preferredWidth();
    m_window->setContentView(std::make_unique<ConfirmContent>(std::move(alert), !m_cancelVisible));
    m_window->resize({width, 0});
    m_window->setFitsContentHeight(true);
    // A destructive action waits for a deliberate choice.
    (m_destructive && m_cancelVisible ? cancel : confirm)->setFocus();
    m_window->show();
}

void ConfirmDialog::finish(bool accepted)
{
    release(m_window);
    if (accepted && onAccepted)
        onAccepted();
    else if (!accepted && onRejected)
        onRejected();
}

} // namespace tilanux::ui
