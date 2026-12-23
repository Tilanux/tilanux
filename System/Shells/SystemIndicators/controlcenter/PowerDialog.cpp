// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/SystemIndicators/controlcenter/PowerDialog.h"

#include <cmath>
#include <numbers>

#include "compositor/Surface.h"
#include "base/EventLoop.h"
#include "base/I18n.h"
#include "runtime/MainLoop.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Hosting/ShellData.h"
#include "Shells/Hosting/ShellWindow.h"
#include "ui/DialogWindow.h"
#include "platform/EmbeddedWindow.h"
#include "ui/Keys.h"
#include "ui/Label.h"
#include "ui/Painter.h"
#include "ui/Path.h"
#include "ui/Theme.h"
#include "wm/ShellSurface.h"

using tilanux::i18n::tr;
using tilanux::i18n::trNoop;

namespace tilanux::shell {

static constexpr double kDragDistance = 10;

static const char *const kText = trNoop("Every application is asked to quit first, so you can save your work.");

class PowerBadge final : public ui::View
{
public:
    void setAction(PowerDialog::Action action)
    {
        m_action = action;
        requestPaint();
    }

protected:
    void paint(ui::Painter &painter) override
    {
        const ui::RectF rect = localRect();
        const double d = std::min(rect.width, rect.height);
        const ui::RectF circle {rect.x + (rect.width - d) / 2, rect.y + (rect.height - d) / 2, d, d};
        const bool dark = ui::Theme::current().darkMode;
        const ui::Color disc = dark ? ui::Color::rgb(0x636366) : ui::Color::rgb(0x8E8E93);
        const ui::Color ink {255, 255, 255, 240};
        painter.fillRoundedRect(circle, d / 2, disc);

        const double cx = circle.x + d / 2;
        const double cy = circle.y + d / 2;
        const double r = d * 0.25;
        const double stroke = std::max(2.0, d * 0.048);
        ui::Path path;
        if (m_action == PowerDialog::Action::Logout) {
            path.moveTo({cx - r * 0.85, cy});
            path.lineTo({cx + r * 0.65, cy});
            path.moveTo({cx + r * 0.15, cy - r * 0.55});
            path.lineTo({cx + r * 0.72, cy});
            path.lineTo({cx + r * 0.15, cy + r * 0.55});
            path.moveTo({cx - r * 0.15, cy - r * 0.9});
            path.lineTo({cx - r * 0.95, cy - r * 0.9});
            path.lineTo({cx - r * 0.95, cy + r * 0.9});
            path.lineTo({cx - r * 0.15, cy + r * 0.9});
        } else if (m_action == PowerDialog::Action::Reboot) {
            constexpr int steps = 28;
            const double startDeg = -55.0;
            const double sweepDeg = 285.0;
            for (int i = 0; i <= steps; ++i) {
                const double rad = (startDeg + sweepDeg * i / steps) * std::numbers::pi / 180.0;
                const ui::PointF pt {cx + r * std::cos(rad), cy + r * std::sin(rad)};
                if (i == 0)
                    path.moveTo(pt);
                else
                    path.lineTo(pt);
            }
            const double tipRad = startDeg * std::numbers::pi / 180.0;
            const ui::PointF tip {cx + r * std::cos(tipRad), cy + r * std::sin(tipRad)};
            path.moveTo({tip.x - r * 0.42, tip.y - r * 0.08});
            path.lineTo(tip);
            path.lineTo({tip.x + r * 0.08, tip.y - r * 0.44});
        } else {
            // Standard Sequoia power symbol: open circle arc + top stem.
            constexpr int steps = 28;
            const double startDeg = -52.0;
            const double sweepDeg = 284.0;
            for (int i = 0; i <= steps; ++i) {
                const double rad = (startDeg + sweepDeg * i / steps) * std::numbers::pi / 180.0;
                const ui::PointF pt {cx + r * std::cos(rad), cy + r * std::sin(rad)};
                if (i == 0)
                    path.moveTo(pt);
                else
                    path.lineTo(pt);
            }
            path.moveTo({cx, cy - r * 1.15});
            path.lineTo({cx, cy - r * 0.15});
        }
        painter.strokePath(path, ink, stroke, ui::LineCap::Round, ui::LineJoin::Round);
    }

private:
    PowerDialog::Action m_action = PowerDialog::Action::Shutdown;
};

class PowerDialog::Content final : public ui::View
{
public:
    explicit Content(PowerDialog *dialog)
        : m_dialog(dialog)
    {
        m_alert = addChild<ui::AlertView>();
        auto badge = std::make_unique<PowerBadge>();
        m_badge = badge.get();
        m_alert->setLeadingView(std::move(badge));
        m_alert->setText(tr(kText));
        m_alert->cancel()->setText(tr("Cancel"));
        m_alert->cancel()->onClicked = [this] { m_dialog->finish(false); };
        m_alert->confirm()->onClicked = [this] { m_dialog->finish(true); };
    }

    ui::DialogButton *cancel() const { return m_alert->cancel(); }

    void retranslate()
    {
        m_alert->setText(tr(kText));
        m_alert->cancel()->setText(tr("Cancel"));
    }

    void setAction(Action action)
    {
        m_badge->setAction(action);
        m_alert->title()->setText(PowerDialog::title(action));
        m_alert->confirm()->setText(PowerDialog::confirmText(action));
        m_alert->requestLayout();
    }

    double width() const { return m_alert->preferredWidth(); }

    double height() const { return m_alert->heightForWidth(width()); }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override { m_alert->setGeometry(localRect()); }

    void paint(ui::Painter &) override
    {
        const uint64_t generation = ui::Theme::generation();
        if (generation == m_theme)
            return;
        m_theme = generation;
        m_dialog->updateGlass();
    }

    void pointerPress(const ui::PointerEvent &event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;
        m_pressed = true;
        m_pressPosition = event.position;
    }

    void pointerMove(const ui::PointerEvent &event) override
    {
        if (!m_pressed)
            return;
        const double dx = event.position.x - m_pressPosition.x;
        const double dy = event.position.y - m_pressPosition.y;
        if (std::hypot(dx, dy) < kDragDistance)
            return;
        m_pressed = false;
        if (ShellWindow *window = m_dialog->window(); window && window->shellSurface())
            window->shellSurface()->startMove();
    }

    void pointerRelease(const ui::PointerEvent &) override { m_pressed = false; }

private:
    PowerDialog *m_dialog;
    ui::AlertView *m_alert;
    PowerBadge *m_badge = nullptr;
    bool m_pressed = false;
    ui::PointF m_pressPosition;
    uint64_t m_theme = 0;
};

PowerDialog::PowerDialog(Shell *shell)
    : m_shell(shell)
{
}

PowerDialog::~PowerDialog() = default;

std::string PowerDialog::title(Action action)
{
    switch (action) {
    case Action::Reboot:
        return tr("Restart now?");
    case Action::Shutdown:
        return tr("Shut down now?");
    case Action::Logout:
        break;
    }
    return tr("Log out now?");
}

std::string PowerDialog::confirmText(Action action)
{
    switch (action) {
    case Action::Reboot:
        return tr("Restart");
    case Action::Shutdown:
        return tr("Shut Down");
    case Action::Logout:
        break;
    }
    return tr("Log Out");
}

bool PowerDialog::isOpen() const
{
    return m_window && m_window->isShown();
}

void PowerDialog::open(Action action)
{
    m_action = action;
    if (!m_window) {
        m_window = std::make_unique<ShellWindow>(m_shell, wm::WindowRole::Normal);
        m_window->setDialog(true);
        auto content = std::make_unique<Content>(this);
        m_content = content.get();
        m_window->setContentView(std::move(content));
        m_window->surface()->setAlwaysOnTop(true);
        m_window->onCloseRequested = [this] { finish(false); };
        ui::EmbeddedWindow *window = m_window->window();
        window->addShortcut(ui::NoModifier, ui::key::Escape, [this] { finish(false); });
        window->addShortcut(ui::NoModifier, ui::key::Return, [this] { finish(true); });
        window->addShortcut(ui::NoModifier, ui::key::KeypadEnter, [this] { finish(true); });
    }
    m_content->setAction(action);
    m_window->shellSurface()->setTitle(title(action));
    resize();
    if (m_window->isShown())
        return;
    m_window->show();
    m_window->activate();
    m_content->cancel()->setFocus();
}

void PowerDialog::retranslate()
{
    if (!m_window)
        return;
    m_content->retranslate();
    open(m_action);
}

void PowerDialog::resize()
{
    m_window->setSize(base::Size(int(m_content->width()), int(m_content->height())));
    updateGlass();
}

void PowerDialog::updateGlass()
{
    const base::Size size = m_window->size();
    const bool dark = ui::Theme::current().darkMode;
    // The panels' glass, its tint thicker: the dialog sits over the middle
    // of the screen, where the backdrop greys a thin one.
    m_window->setBackgroundBlur(base::Rect(0, 0, size.width(), size.height()),
                                int(std::lround(ui::Theme::current().windowRadius)),
                                surfaceGlass(dark, ui::SurfaceRole::Dialog));
}

void PowerDialog::close()
{
    if (!m_window)
        return;
    m_window->hide();
    // Not from inside its own event handling.
    std::shared_ptr<ShellWindow> doomed(std::move(m_window));
    m_content = nullptr;
    core::mainLoop()->post([doomed] {});
}

void PowerDialog::finish(bool accepted)
{
    if (!isOpen())
        return;
    close();
    if (accepted && onAccepted)
        onAccepted();
    else if (!accepted && onRejected)
        onRejected();
}

} // namespace tilanux::shell
