// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "ui/CellLayout.h"
#include "ui/ProgressBar.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

using namespace tilanux::ui;
using tilanux::i18n::tr;

static constexpr double kWordmarkWidth = 240;
static constexpr double kWordmarkHeight = 33;
static constexpr double kProgressWidth = 320;
static constexpr double kProgressHeight = 6;
static constexpr double kProgressGap = 12;
ProgressPage::ProgressPage()
    : Page(Kind::Hero)
{
    setIcon(std::make_unique<Picture>(wordmarkPath()), kWordmarkWidth, kWordmarkHeight);
    setTitle(tr("Installing…"));
    m_bar = content()->addChild<ProgressBar>();
    m_stageText = addLabel(content(), {}, 13);
    m_stageText->setTextAlignment(Label::TextAlignment::Center);
    m_hint = addLabel(this, tr("Keep the computer on until the installation is complete."), 12);
    m_hint->setTextAlignment(Label::TextAlignment::Center);
    setProgress(installer::kStagePrepare, 0);
}

void ProgressPage::setProgress(const std::string& stage, double fraction)
{
    m_stage = stage;
    m_fraction = fraction;
    std::string text = tr("Preparing the disk…");
    if (stage == installer::kStageCopy)
        text = tr("Copying the system…");
    else if (stage == installer::kStageConfigure)
        text = tr("Setting up your account and settings…");
    else if (stage == installer::kStageBootloader)
        text = tr("Installing the boot loader…");
    else if (stage == installer::kStageFinish)
        text = tr("Finishing…");
    m_stageText->setText(text);
    m_bar->setValue(std::clamp(fraction, 0.0, 1.0));
}

void ProgressPage::takeStateFrom(const ProgressPage& other)
{
    setProgress(other.m_stage, other.m_fraction);
}

double ProgressPage::contentHeight(double) const
{
    return kProgressHeight + kProgressGap + m_stageText->sizeHint().height;
}

void ProgressPage::layout()
{
    Page::layout();
    const RectF bounds = localRect();
    const double hintHeight = m_hint->sizeHint().height;
    m_hint->setColor(Theme::current().disabledText);
    m_hint->setGeometry({kWindowMargin,
                         bounds.height - kWindowMargin - kButtonHeight
                                 + rounding::centeredStart(kButtonHeight, hintHeight),
                         std::max(0.0, bounds.width - 2 * kWindowMargin), hintHeight});
}

void ProgressPage::layoutContent()
{
    const double width = content()->geometry().width;
    const double barWidth = std::min(kProgressWidth, width);
    m_bar->setGeometry({rounding::centeredStart(width, barWidth), 0, barWidth, kProgressHeight});
    m_stageText->setColor(Theme::current().disabledText);
    m_stageText->setGeometry({0, kProgressHeight + kProgressGap, width, m_stageText->sizeHint().height});
}
