// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "dialog.h"

#include <cmath>

#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/dialog_window.h"
#include "ui/keys.h"
#include "ui/icon.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/painter.h"
#include "ui/popup_glass.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/window.h"

using namespace tilanux::ui;

static constexpr double kWidth = 272;
static constexpr double kMargin = 20;
static constexpr double kRadius = 12;
static constexpr double kBadgeSize = 52;
// A drag this far from the press moves the window.
static constexpr double kDragDistance = 10;

class LockBadge final : public View
{
public:
    LockBadge()
    {
        m_icon = addChild<Icon>("lock", 22);
        m_icon->setColor(Color {255, 255, 255, 240});
    }

    SizeF sizeHint() const override { return {kBadgeSize, kBadgeSize}; }

protected:
    void layout() override
    {
        const RectF rect = localRect();
        m_icon->setGeometry({(rect.width - 22) / 2, (rect.height - 22) / 2, 22, 22});
    }

    void paint(Painter &painter) override
    {
        const bool dark = Theme::current().darkMode;
        const Color disc = dark ? Color::rgb(0x636366) : Color::rgb(0x8E8E93);
        painter.fillRoundedRect(localRect(), kBadgeSize / 2, disc);
    }

private:
    Icon *m_icon;
};

// The rounded card the window shows, and the layout on it; any empty part of
// it drags the window, as there is no title bar.
class Dialog::Content final : public ColumnLayout
{
public:
    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        ColumnLayout::layout();
        if (window() && window()->backgroundGlassAvailable())
            window()->setBackgroundBlur(localRect(), kRadius);
    }

    void paint(Painter &painter) override
    {
        const Theme &theme = Theme::current();
        if (window() && window()->backgroundGlassAvailable()) {
            if (m_darkMode != theme.darkMode) {
                m_darkMode = theme.darkMode;
                GlassMaterial glass = popupGlass(theme.darkMode);
                glass.tintAlpha = theme.darkMode ? 0.80 : 0.78;
                window()->setBackgroundGlass(glass);
            }
            painter.drawRoundedRect(localRect(), {kRadius, 0, themeCorners()},
                                    Color {0, 0, 0, 0}, 1.0 / painter.scale(), color(ColorId::PopupBorder));
            return;
        }
        const Color fill = theme.darkMode ? Color::rgb(0x28282A) : Color::rgb(0xF2F2F2);
        const Color border = theme.darkMode ? Color {255, 255, 255, 32} : Color {0, 0, 0, 26};
        painter.drawRoundedRect(localRect(), {kRadius, 0, themeCorners()}, fill, 1.0 / painter.scale(), border);
    }

    void pointerPress(const PointerEvent &event) override
    {
        m_pressed = event.button == MouseButton::Left;
        m_pressPosition = event.position;
    }

    void pointerMove(const PointerEvent &event) override
    {
        if (!m_pressed || !window())
            return;
        if (std::abs(event.position.x - m_pressPosition.x) > kDragDistance
            || std::abs(event.position.y - m_pressPosition.y) > kDragDistance) {
            m_pressed = false;
            window()->startMove();
        }
    }

    void pointerRelease(const PointerEvent &) override { m_pressed = false; }

private:
    bool m_pressed = false;
    PointF m_pressPosition;
    std::optional<bool> m_darkMode;
};

Dialog::Dialog(const std::string &message, const std::string &identity)
    : m_message(message)
    , m_identity(identity)
{
}

Dialog::~Dialog() = default;

void Dialog::show()
{
    m_window = std::make_unique<Window>();
    m_window->setTitle("Authentication Required");
    m_window->setSkipTaskbar(true);
    // Text lays out unhinted at every scale, so lines wrap where they always did.
    m_window->setHintedTextLayout(false);
    m_window->setAlwaysOnTop(true);
    PopupGlass::prepare(*m_window);
    m_window->onCloseRequested = [this] {
        if (onCancel)
            onCancel();
    };

    auto content = std::make_unique<Content>();
    content->setPadding(Margins::all(kMargin));
    content->setSpacing(10);

    auto *badge = content->addChild<LockBadge>();
    badge->setLayoutHints({.preferredWidth = kBadgeSize, .preferredHeight = kBadgeSize,
                           .horizontalAlignment = Alignment::Center});

    auto *texts = content->addChild<Column>();
    texts->setSpacing(4);
    texts->setLayoutHints({.fillWidth = true});
    auto *title = texts->addChild<Label>("Authentication Required");
    title->setLayoutHints({.fillWidth = true});
    title->setTextAlignment(Label::TextAlignment::Center);
    title->setFontSize(13.5);
    title->setWeight(700);
    auto *message = texts->addChild<Label>(m_message);
    message->setLayoutHints({.fillWidth = true});
    message->setTextAlignment(Label::TextAlignment::Center);
    message->setFontSize(11.5);
    message->setWrap(true);
    message->setFixedLineHeight(16);
    message->setColor(ColorId::DisabledText);

    auto *identity = content->addChild<TextField>(m_identity);
    identity->setEnabled(false);
    identity->setLayoutHints({.fillWidth = true});

    m_passwordInput = content->addChild<TextField>();
    m_passwordInput->setLayoutHints({.fillWidth = true});
    m_passwordInput->setPlaceholder(m_prompt.empty() ? std::string("Password") : m_prompt);
    m_passwordInput->setEchoMode(m_echo ? TextField::EchoMode::Normal : TextField::EchoMode::Password);
    m_passwordInput->onAccepted = [this] {
        submit();
    };

    m_noticeLabel = content->addChild<Label>();
    m_noticeLabel->setLayoutHints({.fillWidth = true, .minimumHeight = 16});
    m_noticeLabel->setTextAlignment(Label::TextAlignment::Center);
    m_noticeLabel->setFontSize(11.5);
    m_noticeLabel->setWrap(true);
    m_noticeLabel->setFixedLineHeight(16);

    auto *buttons = content->addChild<RowLayout>();
    buttons->setSpacing(8);
    buttons->setLayoutHints({.fillWidth = true});
    auto *cancel = buttons->addChild<DialogButton>("Cancel");
    cancel->setLayoutHints({.fillWidth = true});
    cancel->onClicked = [this] {
        if (onCancel)
            onCancel();
    };
    m_doneButton = buttons->addChild<DialogButton>("Authenticate", true);
    m_doneButton->setLayoutHints({.fillWidth = true});
    m_doneButton->onClicked = [this] {
        submit();
    };

    m_window->addShortcut(NoModifier, key::Escape, [this] {
        if (onCancel)
            onCancel();
    });

    updateNotice();
    m_window->setContentView(std::move(content));
    m_window->resize({kWidth, 0});
    m_window->setFitsContentHeight(true);
    m_passwordInput->setFocus();
    m_window->show();
    m_window->activate();
}

void Dialog::hide()
{
    if (m_window)
        m_window->hide();
}

void Dialog::submit()
{
    if (!m_passwordInput || m_passwordInput->text().empty())
        return;

    m_doneButton->setEnabled(false);
    m_passwordInput->setEnabled(false);
    m_password = m_passwordInput->text();

    if (onAccepted)
        onAccepted();
}

void Dialog::ready()
{
    m_doneButton->setEnabled(true);
    m_passwordInput->setEnabled(true);
    m_passwordInput->setFocus();
}

void Dialog::authenticationFailure()
{
    if (!m_passwordInput)
        return;
    // Enter would otherwise send the rejected password again.
    m_passwordInput->setText({});
    ready();
}

void Dialog::setRequest(const std::string &prompt, bool echo)
{
    m_prompt = prompt;
    m_echo = echo;

    if (!m_passwordInput)
        return;
    m_passwordInput->setPlaceholder(m_prompt.empty() ? std::string("Password") : m_prompt);
    m_passwordInput->setEchoMode(m_echo ? TextField::EchoMode::Normal : TextField::EchoMode::Password);

    // Each further PAM question starts empty; a field still being typed in is
    // left alone.
    if (!m_passwordInput->isEnabled())
        m_passwordInput->setText({});
    ready();
}

void Dialog::setNotice(const std::string &text, bool error)
{
    if (m_notice == text && m_noticeIsError == error)
        return;

    m_notice = text;
    m_noticeIsError = error;
    updateNotice();
}

void Dialog::updateNotice()
{
    if (!m_noticeLabel)
        return;
    // The row's height is reserved: the notice comes and goes without the
    // window growing and shrinking around it, which read as the dialog
    // flickering through an authentication's failed attempts.
    m_noticeLabel->setText(m_notice);
    m_noticeLabel->setColor(m_noticeIsError ? ColorRecipe(accent::red) : ColorRecipe(ColorId::DisabledText));
}
