// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <concepts>
#include <cstdint>
#include <type_traits>

namespace tilanux::ui {

// A colour named by what it is for; ColorProvider gives its value in the
// current theme. An application names its own colours in an enumeration of
// its own, on uint16_t, numbered from ApplicationFirst, and adds a mixer
// with their recipes (ColorProvider::addMixer).
enum class ColorId : uint16_t {
    // The appearance's colours, as Theme holds them.
    Background,
    SecondBackground,
    AlternateBackground,
    Text,
    DisabledText,
    Highlight,
    HighlightedText,
    // The accent as each role shows it. Every role derives from Highlight,
    // so the user's accent choice and the appearance mode reach all of them.
    // An active control's fill: a checked box, a filled slider, an enabled
    // Control Center module.
    AccentControlActive,
    // An enabled switch's track, a little brighter than the base accent.
    AccentSwitchOn,
    // A default (primary) action button's fill, and its pressed state.
    AccentPrimaryAction,
    AccentPrimaryActionPressed,
    // A selected menu row: the accent deepened, as it reads under vibrant
    // menu glass.
    AccentMenuSelection,
    // A selected sidebar or list row in a key window, and in one that is not.
    AccentListSelection,
    AccentListSelectionInactive,
    // The keyboard focus ring around fields and controls.
    AccentFocusRing,
    // A tinted fill marking a chosen chip, scope or range.
    AccentSelectionFill,
    // Selected text's background.
    AccentTextSelection,
    AccentLink,
    // A control in the accent that cannot be used.
    AccentDisabled,
    // The theme's borders and separators, as Theme holds them.
    Border,

    // A destructive action, such as deleting.
    DestructiveAction,
    // The hairline edge of a resting control (a pop-up button, a secondary
    // push button) and of an opaque menu or popover body.
    ControlBorder,
    PopupBorder,
    // A hairline between rows or parts of a panel.
    Separator,
    // Under a header, and between a list's header and its rows.
    HeaderSeparator,
    // A pressed row or item of a list or a sidebar.
    ItemPressed,
    // An application window over the compositor's blur.
    TranslucentWindowBackground,
    TranslucentWindowBackgroundInactive,

    ButtonBackground,
    ButtonBackgroundHovered,
    ButtonBackgroundPressed,
    ButtonFocusRing,

    ComboBoxBackground,
    ComboBoxBackgroundPressed,
    ComboBoxFocusBorder,
    // A list row's choice.
    RowComboBoxHovered,
    RowComboBoxOpen,

    // Check box and radio button indicators.
    ToggleBackground,
    ToggleBackgroundChecked,
    ToggleBorder,
    ToggleBorderChecked,
    ToggleFocusRing,
    CheckBoxInnerEdge,
    CheckBoxInnerEdgeChecked,
    // The check, or the radio button's dot.
    ToggleMark,

    SwitchTrack,
    SwitchTrackOn,
    SwitchHandle,
    // The handle over the accent track: the accent's readable ink.
    SwitchHandleOn,

    SliderTrack,
    SliderTrackFilled,
    SliderTickMark,
    SliderHandle,
    SliderHandlePressed,
    SliderHandleBorder,
    SliderHandleShadow,
    SliderHandleShadowPressed,

    SegmentedControlTrack,
    SegmentedControlPlate,
    SegmentedControlPlateShadow,
    SegmentedControlTextPressed,
    // The tab style.
    SegmentedTabBackground,
    SegmentedTabPlateShadow,

    ScrollBarThumb,
    ScrollBarThumbDragging,

    TextFieldPlaceholder,
    TextFieldFocusRing,

    RoundButtonHovered,
    RoundButtonPressed,

    HeaderButtonTint,

    // An alert's window and its text.
    AlertBackground,
    AlertText,

    DialogButtonBackground,
    DialogButtonBackgroundPressed,
    DialogButtonProminentText,
    DialogButtonDestructiveBackground,
    DialogButtonDestructiveText,
    DialogButtonFocusRing,

    MenuHighlight,
    MenuSeparator,
    MenuDisabledText,
    MenuShortcutText,
    MenuArrow,
    MenuArrowDisabled,
    MenuScrollIndicator,

    WindowTabBarTrack,
    WindowTabBarSelected,
    WindowTabBarSelectedEdge,

    ToolTipBackground,
    ToolTipShadow,
    ToastShadow,

    FormButtonBackground,
    ToolkitEnd,

    ApplicationFirst = 1024,
};

// ColorId, or an application's enumeration of colours.
template<typename Id>
concept ColorIdType = std::is_enum_v<Id> && std::same_as<std::underlying_type_t<Id>, uint16_t>;

} // namespace tilanux::ui
