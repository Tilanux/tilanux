// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "ui/geometry.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/painter.h"
#include "ui/cell_layout.h"
#include "ui/view.h"

#include <string>

// FishUI's point sizes in logical pixels.
inline double points(double size)
{
    return size * 4 / 3;
}

tilanux::ui::Label* addLabel(tilanux::ui::View* parent, std::string text, double pointSize = 0, int weight = 400);

class Plate : public tilanux::ui::View
{
public:
    explicit Plate(double radius = 0);

protected:
    void paint(tilanux::ui::Painter& painter) override;

private:
    double m_radius;
};

// One device pixel at any scale, across the bottom of its rect.
void paintSeparator(tilanux::ui::Painter& painter, double x, double bottom, double width);

// One read-only row of a ListCard: the label, then its value in secondary text.
class InfoRow : public tilanux::ui::View
{
public:
    InfoRow(std::string text = {}, std::string value = {});

    void setText(std::string text);
    void setValue(std::string value);
    void setValueElide(tilanux::ui::Label::Elide elide);
    // Drawn below every visible row but the card's last.
    void setSeparatorVisible(bool visible);

    tilanux::ui::SizeF sizeHint() const override { return {0, 26}; }

protected:
    void layout() override;
    void paint(tilanux::ui::Painter& painter) override;

private:
    tilanux::ui::RowLayout* m_row;
    tilanux::ui::Label* m_text;
    tilanux::ui::Label* m_value;
    bool m_separator = false;
};

// A card of InfoRows: no inner padding, the rows carry their own.
class ListCard : public Plate
{
public:
    ListCard();

    InfoRow* addRow(std::string text, std::string value = {});
    // After rows were shown or hidden.
    void updateSeparators();

    tilanux::ui::SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void layout() override;
};

// Names the card below it; padded to the card's text edge.
class SectionLabel : public tilanux::ui::View
{
public:
    explicit SectionLabel(std::string text = {});

    void setText(std::string text);
    void setElide(tilanux::ui::Label::Elide elide);

    tilanux::ui::SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void layout() override;

private:
    tilanux::ui::Label* m_label;
};
