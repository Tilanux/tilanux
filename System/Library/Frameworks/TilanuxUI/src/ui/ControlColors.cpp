// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/ControlColors.h"

#include "ui/Theme.h"

namespace tilanux::ui {

static constexpr Color kWhite = Color::rgb(0xFFFFFF);
static constexpr Color kBlack = Color::rgb(0x000000);
static constexpr Color kTransparent = Color{0, 0, 0, 0};
// The grey the selection roles deepen towards.
static constexpr Color kNeutral = Color::rgb(0x333333);

void addControlColors(ColorMixer& mixer, const Theme& theme)
{
    const bool dark = theme.darkMode;

    mixer[ColorId::Background] = theme.background;
    mixer[ColorId::SecondBackground] = theme.secondBackground;
    mixer[ColorId::AlternateBackground] = theme.alternateBackground;
    mixer[ColorId::Text] = theme.text;
    mixer[ColorId::DisabledText] = theme.disabledText;
    mixer[ColorId::Highlight] = theme.highlight;
    mixer[ColorId::HighlightedText] = theme.highlightedText;
    // The roles keep the accent's hue and move its brightness the way the
    // reference renders them: switches lift towards white, menu and sidebar
    // selections deepen towards a neutral grey under the vibrant materials.
    mixer[ColorId::AccentControlActive] = ColorId::Highlight;
    mixer[ColorId::AccentSwitchOn] = mixed(ColorId::Highlight, kWhite, dark ? 0.04 : 0.08);
    mixer[ColorId::AccentPrimaryAction] = ColorId::Highlight;
    mixer[ColorId::AccentPrimaryActionPressed] = dark ? mixed(ColorId::Highlight, kWhite, 0.12)
                                                      : mixed(ColorId::Highlight, kBlack, 0.12);
    mixer[ColorId::AccentMenuSelection] = mixed(ColorId::Highlight, kNeutral, dark ? 0.12 : 0.18);
    mixer[ColorId::AccentListSelection] = mixed(ColorId::Highlight, kNeutral, dark ? 0.12 : 0.18);
    mixer[ColorId::AccentListSelectionInactive] = dark ? kWhite.withAlpha(0.1) : kBlack.withAlpha(0.08);
    mixer[ColorId::AccentFocusRing] = withAlpha(ColorId::Highlight, dark ? 0.55 : 0.5);
    mixer[ColorId::AccentSelectionFill] = withAlpha(ColorId::Highlight, dark ? 0.28 : 0.16);
    mixer[ColorId::AccentTextSelection] = ColorId::Highlight;
    mixer[ColorId::AccentLink] = ColorId::Highlight;
    mixer[ColorId::AccentDisabled] = withAlpha(ColorId::Highlight, 0.4);
    mixer[ColorId::Border] = theme.border;

    mixer[ColorId::DestructiveAction] = dark ? Color::rgb(0xFF453A) : Color::rgb(0xD92D20);
    mixer[ColorId::ControlBorder] = dark ? kWhite.withAlpha(0.12) : kBlack.withAlpha(0.14);
    mixer[ColorId::PopupBorder] = dark ? kWhite.withAlpha(0.14) : kBlack.withAlpha(0.12);
    mixer[ColorId::Separator] = ColorId::Border;
    mixer[ColorId::HeaderSeparator] = ColorId::Border;
    mixer[ColorId::ItemPressed] = withAlpha(ColorId::Text, dark ? 0.05 : 0.1);
    // Inactive windows keep the blur and halve the see-through instead of going opaque.
    mixer[ColorId::TranslucentWindowBackground] = withAlpha(ColorId::Background, dark ? 0.85 : 0.8);
    mixer[ColorId::TranslucentWindowBackgroundInactive] = withAlpha(ColorId::Background, dark ? 0.92 : 0.9);

    mixer[ColorId::FormButtonBackground] = dark ? Color::rgb(0x363636) : kWhite;
    mixer[ColorId::ButtonBackground] = dark ? ColorRecipe(Color::rgb(0x36363A))
                                            : ColorRecipe(ColorId::SecondBackground);
    mixer[ColorId::ButtonBackgroundHovered] = dark ? ColorRecipe(Color::rgb(0x404045))
                                                   : ColorRecipe(Color::rgb(0xF6F6F8));
    mixer[ColorId::ButtonBackgroundPressed] = dark ? ColorRecipe(Color::rgb(0x4A4A50))
                                                   : ColorRecipe(Color::rgb(0xEAEAEE));
    mixer[ColorId::ButtonFocusRing] = ColorId::AccentFocusRing;

    mixer[ColorId::ComboBoxBackground] = dark ? ColorRecipe(Color::rgb(0x343438))
                                              : ColorRecipe(ColorId::SecondBackground);
    mixer[ColorId::ComboBoxBackgroundPressed] = dark ? ColorRecipe(Color::rgb(0x424247))
                                                     : ColorRecipe(Color::rgb(0xEAEAEF));
    mixer[ColorId::ComboBoxFocusBorder] = ColorId::AccentFocusRing;
    mixer[ColorId::RowComboBoxHovered] = withAlpha(ColorId::Text, dark ? 0.08 : 0.06);
    mixer[ColorId::RowComboBoxOpen] = withAlpha(ColorId::Text, dark ? 0.12 : 0.1);

    mixer[ColorId::ToggleBackground] = ColorId::SecondBackground;
    mixer[ColorId::ToggleBackgroundChecked] = ColorId::AccentControlActive;
    mixer[ColorId::ToggleBorder] = withAlpha(ColorId::Text, dark ? 0.28 : 0.2);
    mixer[ColorId::ToggleBorderChecked] = darker(ColorId::AccentControlActive, 1.12);
    mixer[ColorId::ToggleFocusRing] = ColorId::AccentFocusRing;
    mixer[ColorId::CheckBoxInnerEdge] = kWhite.withAlpha(0.06);
    mixer[ColorId::CheckBoxInnerEdgeChecked] = kWhite.withAlpha(0.18);
    mixer[ColorId::ToggleMark] = ColorId::HighlightedText;

    mixer[ColorId::SwitchTrack] = withAlpha(ColorId::Text, 0.2);
    mixer[ColorId::SwitchTrackOn] = ColorId::AccentSwitchOn;
    mixer[ColorId::SwitchHandle] = kWhite;
    // The handle over the accent track takes the accent's readable ink; on
    // the light Silver accent of the dark appearance that ink is dark.
    mixer[ColorId::SwitchHandleOn] = ColorId::HighlightedText;

    mixer[ColorId::SliderTrack] = dark ? kWhite.withAlpha(0.3) : kBlack.withAlpha(0.1);
    mixer[ColorId::SliderTrackFilled] = ColorId::AccentControlActive;
    mixer[ColorId::SliderTickMark] = dark ? kWhite.withAlpha(0.55) : kBlack.withAlpha(0.35);
    mixer[ColorId::SliderHandle] = kWhite;
    mixer[ColorId::SliderHandlePressed] = Color::rgb(0xFAFAFA);
    mixer[ColorId::SliderHandleBorder] = kBlack.withAlpha(0.04);
    mixer[ColorId::SliderHandleShadow] = kBlack.withAlpha(0.1);
    mixer[ColorId::SliderHandleShadowPressed] = kBlack.withAlpha(0.15);

    mixer[ColorId::SegmentedControlTrack] = dark ? kWhite.withAlpha(0.06) : kBlack.withAlpha(0.04);
    mixer[ColorId::SegmentedControlPlate] = dark ? lighter(ColorId::SecondBackground, 2)
                                                 : ColorRecipe(ColorId::SecondBackground);
    mixer[ColorId::SegmentedControlPlateShadow] = kBlack.withAlpha(dark ? 0.18 : 0.12);
    mixer[ColorId::SegmentedControlTextPressed] = withAlpha(ColorId::Text, 0.5);
    mixer[ColorId::SegmentedTabBackground] = ColorId::AlternateBackground;
    mixer[ColorId::SegmentedTabPlateShadow] = dark ? kBlack.withAlpha(0.11) : kTransparent;

    mixer[ColorId::ScrollBarThumb] = dark ? kWhite.withAlpha(0.5) : kBlack.withAlpha(0.4);
    mixer[ColorId::ScrollBarThumbDragging] = dark ? kWhite.withAlpha(0.4) : kBlack.withAlpha(0.5);

    mixer[ColorId::TextFieldPlaceholder] = withAlpha(ColorId::Text, 0.4);
    mixer[ColorId::TextFieldFocusRing] = ColorId::AccentFocusRing;

    mixer[ColorId::RoundButtonHovered] = withAlpha(ColorId::Text, dark ? 0.12 : 0.11);
    mixer[ColorId::RoundButtonPressed] = withAlpha(ColorId::Text, dark ? 0.06 : 0.21);

    mixer[ColorId::HeaderButtonTint] = dark ? kWhite : Color::rgb(0x323238);

    mixer[ColorId::AlertBackground] = dark ? ColorRecipe(Color::rgb(0x28282A)) : ColorRecipe(Color::rgb(0xF2F2F2));
    mixer[ColorId::AlertText] = ColorId::Text;
    // Crisp Sequoia secondary button: white plate in light mode, elevated dark
    // plate in dark mode.
    mixer[ColorId::DialogButtonBackground] = dark ? ColorRecipe(Color::rgb(0x3A3A3E)) : ColorRecipe(kWhite);
    mixer[ColorId::DialogButtonBackgroundPressed] = dark ? ColorRecipe(Color::rgb(0x4A4A50))
                                                         : ColorRecipe(Color::rgb(0xEAEAEF));
    // The prominent button is filled with the accent, so its label takes
    // the accent's readable ink, not an assumed white.
    mixer[ColorId::DialogButtonProminentText] = ColorId::HighlightedText;
    mixer[ColorId::DialogButtonDestructiveText] = kWhite;
    mixer[ColorId::DialogButtonDestructiveBackground] = dark ? accent::redDark : accent::red;
    mixer[ColorId::DialogButtonFocusRing] = ColorId::AccentFocusRing;

    mixer[ColorId::MenuHighlight] = ColorId::AccentMenuSelection;
    mixer[ColorId::MenuSeparator] = ColorId::Border;
    mixer[ColorId::MenuDisabledText] = withAlpha(ColorId::Text, 0.4);
    mixer[ColorId::MenuShortcutText] = withAlpha(ColorId::Text, 0.5);
    // Dark glass over a bright backdrop washes out a grey chevron, so in
    // dark mode it takes the label's colour.
    mixer[ColorId::MenuArrow] = dark ? ColorId::Text : ColorId::DisabledText;
    mixer[ColorId::MenuArrowDisabled] = dark ? ColorId::MenuDisabledText : ColorId::DisabledText;
    mixer[ColorId::MenuScrollIndicator] = dark ? kWhite.withAlpha(0.35) : kBlack.withAlpha(0.25);

    mixer[ColorId::WindowTabBarTrack] = dark ? kWhite.withAlpha(0.06) : kBlack.withAlpha(0.045);
    // Light schemes are not always white; a translucent pill lifts off any of them.
    mixer[ColorId::WindowTabBarSelected] = kWhite.withAlpha(dark ? 0.13 : 0.8);
    // Light mode raises a white pill on a pale track; a hairline keeps its edge.
    mixer[ColorId::WindowTabBarSelectedEdge] = dark ? kTransparent : Color::fromArgb(0x0F000000);

    mixer[ColorId::ToolTipBackground] = withAlpha(ColorId::SecondBackground, 0.95);
    mixer[ColorId::ToolTipShadow] = kBlack.withAlpha(0.15);
    mixer[ColorId::ToastShadow] = kBlack.withAlpha(0.14);
}

} // namespace tilanux::ui
