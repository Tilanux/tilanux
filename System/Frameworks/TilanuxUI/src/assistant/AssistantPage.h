// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "ui/AssistantComponents.h"

namespace tilanux::ui {

// A page of an assistant: an icon, a title and a line under it, then the
// page's content.
class AssistantPage : public View
{
public:
    enum class Kind {
        // The header at the top, where every such page has it, and the
        // content centred in the space left above the buttons.
        Task,
        // Header and content as one block, centred above the buttons.
        Hero,
    };

    explicit AssistantPage(Kind kind = Kind::Task);

    void setIcon(std::unique_ptr<View> icon, double width, double height);
    void setThemeIcon(const std::string& name);
    void setTitle(std::string title);
    void setSubtitle(std::string subtitle);

    // Under the header, contentWidth() wide.
    View* content() const { return m_content; }
    virtual double contentWidth() const { return assistant::kContentWidth; }
    virtual double minimumContentWidth() const { return contentWidth(); }
    virtual double contentHeight(double width) const = 0;

    double heightForWidth(double width) const override;

protected:
    void layout() override;
    virtual void layoutContent() {}

private:
    Kind m_kind;
    View* m_icon = nullptr;
    double m_iconWidth = 0;
    double m_iconHeight = 0;
    Label* m_title;
    Label* m_subtitle;
    View* m_content;
};

} // namespace tilanux::ui
