// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "InstallerResources.h"

#include "base/I18n.h"
#include "ui/CellLayout.h"
#include "ui/ProgressBar.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

using namespace tilanux::ui;
using namespace tilanux::ui::assistant;
using tilanux::i18n::tr;

static constexpr double kWordmarkWidth = 240;
static constexpr double kWordmarkHeight = 33;
static constexpr double kProgressWidth = 320;
static constexpr double kProgressHeight = 6;
static constexpr double kProgressGap = 12;
ProgressPage::ProgressPage()
    : AssistantPage(Kind::Hero)
{
    setIcon(std::make_unique<AssistantPicture>(wordmarkPath()), kWordmarkWidth, kWordmarkHeight);
    setTitle(tr("Installing Tilanux"));
    m_bar = content()->addChild<ProgressBar>();
    m_stageText = addLabel(content(), {}, 13);
    m_stageText->setTextAlignment(Label::TextAlignment::Center);
    m_stageText->setWrap(true);
    m_hint = addLabel(content(), tr("Keep the computer on until the installation is complete."), 12);
    m_hint->setWrap(true);
    m_hint->setTextAlignment(Label::TextAlignment::Center);
    setProgress(installer::kStagePrepare, 0);
}

void ProgressPage::setDestination(const std::string& destination)
{
    m_destination = destination;
    setSubtitle(destination);
}

void ProgressPage::setProgress(const std::string& stage, double fraction, bool uncertain)
{
    m_uncertain = uncertain;
    m_stage = stage;
    m_fraction = fraction;
    std::string text = tr("Preparing the disk…");
    if (uncertain)
        text = tr("Waiting for the installer service…");
    else if (stage.empty())
        text = tr("Waiting for authorization…");
    else if (stage == installer::kStageVerify)
        text = tr("Checking the installation medium…");
    else if (stage == installer::kStageCopy)
        text = tr("Copying the system…");
    else if (stage == installer::kStageConfigure)
        text = tr("Setting up your account and settings…");
    else if (stage == installer::kStageBootloader)
        text = tr("Installing the boot loader…");
    else if (stage == installer::kStageFinish)
        text = tr("Finishing…");
    m_stageText->setText(text);
    requestLayout();
    m_bar->setValue(std::clamp(fraction, 0.0, 1.0));
}

void ProgressPage::takeStateFrom(const ProgressPage& other)
{
    setDestination(other.m_destination);
    setProgress(other.m_stage, other.m_fraction, other.m_uncertain);
}

double ProgressPage::contentHeight(double width) const
{
    return kProgressHeight + 3 * kProgressGap + m_stageText->heightForWidth(width) + m_hint->heightForWidth(width);
}

void ProgressPage::layoutContent()
{
    const double width = content()->geometry().width;
    const double barWidth = std::min(kProgressWidth, width);
    m_bar->setGeometry({rounding::centeredStart(width, barWidth), 0, barWidth, kProgressHeight});
    const double height = m_stageText->heightForWidth(width);
    m_stageText->setGeometry({0, kProgressHeight + kProgressGap, width, height});
    m_hint->setColor(Theme::current().disabledText);
    m_hint->setGeometry({0, kProgressHeight + 3 * kProgressGap + height, width, m_hint->heightForWidth(width)});
}
