// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>

#include "base/EventLoop.h"
#include "base/Locale.h"
#include "ui/ColorProvider.h"
#include "ui/Application.h"
#include "ui/CheckBox.h"
#include "ui/FloatingCard.h"
#include "ui/FileChooser.h"
#include "ui/ComboBox.h"
#include "ui/HeaderButton.h"
#include "ui/Icon.h"
#include "ui/Image.h"
#include "ui/Keys.h"
#include "ui/Label.h"
#include "ui/Layout.h"
#include "ui/ListView.h"
#include "ui/Menu.h"
#include "ui/Painter.h"
#include "ui/SegmentedControl.h"
#include "ui/Slider.h"
#include "ui/Switch.h"
#include "ui/TestInput.h"
#include "ui/TextField.h"
#include "ui/SidebarDivider.h"
#include "ui/Theme.h"
#include "ui/Window.h"
#include "ui/WindowControls.h"

using namespace tilanux::ui;

template<typename T>
static T* host(Window& window, std::unique_ptr<T> view, SizeF size = {300, 120})
{
    T* raw = view.get();
    auto column = std::make_unique<Column>();
    column->addChild(std::move(view));
    window.resize(size);
    window.setContentView(std::move(column));
    window.show();
    window.grab();
    TestInput::setKeyboardFocus(window, true);
    return raw;
}

TEST(ControlsTest, SwitchTogglesByPointerAndSpace)
{
    Window window;
    Switch* control = host(window, std::make_unique<Switch>("Wi-Fi"));
    std::vector<bool> changes;
    control->onToggled = [&changes](bool on) { changes.push_back(on); };
    EXPECT_EQ(control->sizeHint().height, 20 + 2 * 8);
    TestInput::click(window, {20, 18});
    control->setFocus();
    TestInput::typeKey(window, key::Space);
    EXPECT_EQ(changes, (std::vector<bool>{true, false}));
    // From code, quietly.
    control->setChecked(true);
    EXPECT_EQ(changes.size(), 2u);
}

// Paddings: 4 on every side of a check box or radio button, the indicator at
// the left; a switch's 8 only across without text, and its indicator centred
// then.
TEST(ControlsTest, TogglesKeepTheirPadding)
{
    Window window;
    auto column = std::make_unique<Column>();
    CheckBox* check = column->addChild<CheckBox>();
    RadioButton* radio = column->addChild<RadioButton>("Radio");
    Switch* toggle = column->addChild<Switch>();
    window.resize({300, 200});
    window.setContentView(std::move(column));
    window.show();
    window.grab();
    EXPECT_EQ(check->sizeHint().width, 24);
    EXPECT_EQ(check->sizeHint().height, 24);
    EXPECT_EQ(toggle->sizeHint().width, 52);
    EXPECT_EQ(toggle->sizeHint().height, 20);
    const double width = radio->sizeHint().width;
    // As horizontalPadding: 0.
    radio->setPadding({0, 4, 0, 4});
    EXPECT_EQ(radio->sizeHint().width, width - 8);
}

TEST(ControlsTest, RadioButtonsTurnEachOtherOff)
{
    Window window;
    ButtonGroup group;
    auto column = std::make_unique<Column>();
    std::vector<RadioButton*> buttons;
    for (const char* text : {"One", "Two", "Three"}) {
        buttons.push_back(column->addChild<RadioButton>(text));
        buttons.back()->setGroup(&group);
    }
    int changed = -1;
    group.onChanged = [&changed](int index) { changed = index; };
    window.resize({200, 100});
    window.setContentView(std::move(column));
    window.show();
    window.grab();

    buttons[0]->setChecked(true);
    TestInput::click(window, {20, buttons[2]->geometry().y + 10});
    EXPECT_FALSE(buttons[0]->isChecked());
    EXPECT_TRUE(buttons[2]->isChecked());
    EXPECT_EQ(changed, 2);
    // Clicking the one that is on leaves it on.
    TestInput::click(window, {20, buttons[2]->geometry().y + 10});
    EXPECT_TRUE(buttons[2]->isChecked());
}

TEST(ControlsTest, SliderSnapsToSteps)
{
    Window window;
    auto slider = std::make_unique<Slider>();
    slider->setRange(0, 10);
    slider->setStepSize(1);
    slider->setLayoutHints({.preferredWidth = 222});
    Slider* control = host(window, std::move(slider));
    double moved = -1;
    control->onMoved = [&moved](double value) { moved = value; };
    // The handle's centre travels 204 pixels, from 9 to 213.
    TestInput::click(window, {9 + 204 * 0.36, 11});
    EXPECT_EQ(control->value(), 4);
    EXPECT_EQ(moved, 4);
    control->setFocus();
    TestInput::typeKey(window, key::Right);
    EXPECT_EQ(control->value(), 5);
    TestInput::typeKey(window, key::End);
    EXPECT_EQ(control->value(), 10);
}

// A new range moves the handle of an unchanged value on screen.
TEST(ControlsTest, SliderRepaintsForANewRange)
{
    Window window;
    auto slider = std::make_unique<Slider>();
    slider->setValue(0.5);
    slider->setLayoutHints({.preferredWidth = 222});
    Slider* control = host(window, std::move(slider));
    uint64_t now = 1000000000;
    for (int i = 0; i < 4; ++i)
        TestInput::presentFrame(window, now += 16666667);
    control->setRange(0, 100);
    EXPECT_EQ(control->value(), 0.5);
    Image shown;
    for (int i = 0; i < 4; ++i)
        shown = TestInput::presentFrame(window, now += 16666667);
    const Image painted = window.grab();
    ASSERT_EQ(shown.width(), painted.width());
    ASSERT_EQ(shown.height(), painted.height());
    int different = 0;
    for (int y = 0; y < painted.height(); ++y) {
        for (int x = 0; x < painted.width(); ++x)
            different += shown.pixel(x, y).argb() != painted.pixel(x, y).argb();
    }
    EXPECT_EQ(different, 0);
}

TEST(ControlsTest, SliderSnapModes)
{
    Window window;
    auto slider = std::make_unique<Slider>();
    slider->setRange(0, 10);
    slider->setStepSize(1);
    slider->setLayoutHints({.preferredWidth = 222});
    Slider* control = host(window, std::move(slider));
    std::vector<bool> pressed;
    control->onPressedChanged = [&pressed, control] { pressed.push_back(control->isPressed()); };
    // Unstepped: 22 tall, no marks, and the handle follows the pointer between
    // steps until it is let go.
    EXPECT_EQ(control->geometry().height, 22);
    TestInput::press(window, {9 + 204 * 0.36, 11});
    EXPECT_EQ(control->value(), 4);
    EXPECT_EQ(pressed, (std::vector<bool>{true}));
    TestInput::movePointer(window, {9 + 204 * 0.53, 11});
    EXPECT_EQ(control->value(), 5);
    const Image dragged = window.grab();
    TestInput::release(window, {9 + 204 * 0.53, 11});
    const Image landed = window.grab();
    EXPECT_EQ(pressed, (std::vector<bool>{true, false}));
    EXPECT_FALSE(std::equal(dragged.bits(), dragged.bits() + size_t(dragged.width()) * dragged.height(),
                            landed.bits()));

    control->setStepped(true);
    window.grab();
    EXPECT_EQ(control->geometry().height, 28);
}

// The value over the handle while it is held; below it with no room above.
TEST(ControlsTest, SliderShowsItsValueWhileHeld)
{
    Window window;
    auto slider = std::make_unique<Slider>();
    slider->setRange(0, 100);
    slider->setStepSize(1);
    slider->setLayoutHints({.preferredWidth = 222});
    Slider* control = host(window, std::move(slider));
    std::vector<std::string> texts;
    control->setValueToolTip([&texts](double value) {
        texts.push_back(std::to_string(int(value)));
        return texts.back();
    });
    const Image idle = window.grab();
    const auto below = [&window, &idle] {
        const Image image = window.grab();
        int changed = 0;
        // Below the handle's shadow.
        for (int y = 36; y < 80; ++y) {
            for (int x = 0; x < 300; ++x)
                changed += image.pixel(x, y).argb() != idle.pixel(x, y).argb();
        }
        return changed;
    };
    TestInput::press(window, {9 + 204 * 0.5, 11});
    EXPECT_GT(below(), 0);
    TestInput::movePointer(window, {9 + 204 * 0.75, 11});
    EXPECT_GT(below(), 0);
    EXPECT_EQ(texts.back(), "75");
    TestInput::release(window, {9 + 204 * 0.75, 11});
    EXPECT_EQ(below(), 0);
}

// Each button a Tab stop of its own, Space picking it on release.
TEST(ControlsTest, EqualSegmentsFitLongestLabelAndExposeIconSelection)
{
    Window window;
    auto* control = host(window, std::make_unique<SegmentedControl>());
    control->setItems({"A", "Very long translated label"});
    EXPECT_GE(control->sizeHint().width - 2 * control->padding(), 2 * control->implicitItemWidth(1));
    control->setIconItems({{"grid", "Icons"}, {"list", "List"}});
    ASSERT_EQ(control->children().size(), 2u);
    const auto& second = control->children()[1];
    EXPECT_EQ(second->accessibleName(), "List");
    EXPECT_FALSE(second->accessibleSelected());
    control->setCurrentIndex(1);
    EXPECT_TRUE(second->accessibleSelected());
    window.setAppearanceMode(true);
    EXPECT_TRUE(second->effectiveDarkMode());
    control->setAppearanceMode(false);
    EXPECT_FALSE(second->effectiveDarkMode());
    control->setAppearanceMode(std::nullopt);
    EXPECT_TRUE(second->effectiveDarkMode());
}

TEST(ControlsTest, SegmentedControlPicksByPointerAndSpace)
{
    Window window;
    SegmentedControl* control =
        host(window, std::make_unique<SegmentedControl>(std::vector<std::string>{"A", "B", "C"}));
    EXPECT_EQ(control->sizeHint().height, 30);
    int picked = -1;
    control->onCurrentChanged = [&picked](int index) { picked = index; };
    const RectF bounds = control->geometry();
    TestInput::click(window, {bounds.x + bounds.width / 6, bounds.y + 10});
    EXPECT_EQ(control->currentIndex(), 0);
    TestInput::click(window, {bounds.x + bounds.width * 5 / 6, bounds.y + 10});
    EXPECT_EQ(control->currentIndex(), 2);
    EXPECT_EQ(picked, 2);

    // The click focused the third button; Shift+Tab goes to the second.
    TestInput::typeKey(window, key::Tab, ShiftModifier);
    TestInput::pressKey(window, {.key = key::Space});
    EXPECT_EQ(control->currentIndex(), 2);
    TestInput::releaseKey(window, {.key = key::Space});
    EXPECT_EQ(control->currentIndex(), 1);
    EXPECT_EQ(picked, 1);
}

// A pick glides the plate to the button without passing it, wider on the way;
// a set index jumps unless asked to glide.
TEST(ControlsTest, SegmentedControlPlateGlides)
{
    Window window;
    SegmentedControl* control =
        host(window, std::make_unique<SegmentedControl>(std::vector<std::string>{"A", "B", "C"}));
    uint64_t time = 1000000000;
    const auto frames = [&](int count) {
        for (int i = 0; i < count; ++i) {
            time += 16666667;
            window.grab(time);
        }
    };
    std::vector<RectF> rest;
    for (int i : {0, 1, 2, 0}) {
        control->setCurrentIndex(i);
        EXPECT_FALSE(control->isGliding());
        if (rest.size() < 3)
            rest.push_back(control->plateRect());
    }
    frames(1);

    const RectF bounds = control->geometry();
    TestInput::click(window, {bounds.x + bounds.width * 5 / 6, bounds.y + 10});
    EXPECT_EQ(control->currentIndex(), 2);
    EXPECT_TRUE(control->isGliding());
    double widest = 0;
    double furthest = 0;
    for (int i = 0; i < 60 && control->isGliding(); ++i) {
        frames(1);
        widest = std::max(widest, control->plateRect().width);
        furthest = std::max(furthest, control->plateRect().x);
    }
    EXPECT_FALSE(control->isGliding());
    EXPECT_GT(widest, rest[0].width * 1.04);
    EXPECT_NEAR(furthest, rest[2].x, 1e-9);
    EXPECT_NEAR(control->plateRect().x, rest[2].x, 1e-9);
    EXPECT_NEAR(control->plateRect().width, rest[2].width, 1e-9);

    // From the last button to the middle one the plate stops at it.
    TestInput::click(window, {bounds.x + bounds.width / 2, bounds.y + 10});
    double nearest = rest[2].x;
    for (int i = 0; i < 60 && control->isGliding(); ++i) {
        frames(1);
        nearest = std::min(nearest, control->plateRect().x);
    }
    EXPECT_GE(nearest, rest[1].x - 1e-9);
    EXPECT_NEAR(control->plateRect().x, rest[1].x, 1e-9);

    // A pick during a glide carries on from where the plate is.
    control->setCurrentIndex(0, true);
    frames(5);
    const double midway = control->plateRect().x;
    EXPECT_LT(midway, rest[1].x);
    EXPECT_GT(midway, rest[0].x);
    control->setCurrentIndex(2, true);
    frames(1);
    EXPECT_LT(std::abs(control->plateRect().x - midway), (rest[1].x - rest[0].x) / 2);
    frames(60);
    EXPECT_NEAR(control->plateRect().x, rest[2].x, 1e-9);
}

// The plate keeps the set inset to its button's edges: none fills the button,
// leaving only the padding to the track.
TEST(ControlsTest, SegmentedControlPlateInset)
{
    Window window;
    SegmentedControl* control =
        host(window, std::make_unique<SegmentedControl>(std::vector<std::string>{"A", "B", "C"}));
    window.grab();
    const RectF track = control->localRect();
    const double padding = control->padding();
    const double button = (track.width - 2 * padding) / 3;
    for (const double inset : {2.0, 0.0, 3.5}) {
        SCOPED_TRACE(inset);
        control->setPlateInset(inset);
        for (int i = 0; i < 3; ++i) {
            control->setCurrentIndex(i);
            const RectF plate = control->plateRect();
            EXPECT_NEAR(plate.x, track.x + padding + button * i + inset, 1e-9);
            EXPECT_NEAR(plate.width, button - 2 * inset, 1e-9);
            EXPECT_DOUBLE_EQ(plate.y, track.y + padding + inset);
            EXPECT_DOUBLE_EQ(track.bottom() - plate.bottom(), padding + inset);
        }
    }
}

TEST(ControlsTest, ComboBoxMenuChecksTheCurrentItem)
{
    Window window;
    ComboBox* box =
        host(window, std::make_unique<ComboBox>(std::vector<std::string>{"Small", "Medium", "Large"}));
    box->setCurrentIndex(1);
    int activated = -1;
    box->onActivated = [&activated](int index) { activated = index; };
    TestInput::click(window, {20, 15});
    // The menu takes the keys and opens on the current item; one down is the last.
    TestInput::typeKey(window, key::Down);
    TestInput::typeKey(window, key::Return);
    EXPECT_EQ(box->currentText(), "Large");
    EXPECT_EQ(activated, 2);
}

// New items close an open list, whose rows would choose the old ones.
TEST(ControlsTest, ComboBoxClosesItsListForNewItems)
{
    Window window;
    ComboBox* box = host(window, std::make_unique<ComboBox>(std::vector<std::string>{"One", "Two", "Three"}));
    std::vector<int> activated;
    box->onActivated = [&activated](int index) { activated.push_back(index); };
    TestInput::click(window, {20, 15});
    ASSERT_TRUE(box->isMenuOpen());
    box->setItems({"One", "Two", "Three"});
    EXPECT_TRUE(box->isMenuOpen());
    box->setItems({"Only"});
    EXPECT_FALSE(box->isMenuOpen());
    TestInput::typeKey(window, key::End);
    TestInput::typeKey(window, key::Return);
    for (const int index : activated)
        EXPECT_LT(index, int(box->items().size()));
}

// At its size hint the box leaves its longest item the width it is drawn at,
// at whole and fractional scales, hinted or not.
TEST(ControlsTest, ComboBoxFitsItsLongestItem)
{
    const std::vector<std::string> items {"Capture Selected Window", "Record Selected Portion", "Wi-Fi"};
    for (const bool hinted : {true, false}) {
        for (const double scale : {1.0, 1.5}) {
            Window window;
            window.setScale(scale);
            window.setHintedTextLayout(hinted);
            ComboBox* box = host(window, std::make_unique<ComboBox>(items), {500, 120});
            const SizeF hint = box->sizeHint();
            box->setGeometry({0, 0, hint.width, hint.height});
            box->setLayoutHints({.preferredWidth = hint.width});
            window.grab();
            const auto* label = static_cast<const Label*>(box->children().front().get());
            double widest = 0;
            for (size_t i = 0; i < items.size(); ++i) {
                box->setCurrentIndex(int(i));
                widest = std::max(widest, label->sizeHint().width);
            }
            SCOPED_TRACE(std::to_string(scale) + (hinted ? " hinted" : " unhinted"));
            EXPECT_DOUBLE_EQ(widest, label->geometry().width);
        }
    }
}

// An editable box: typing completes from the items (the shortest, the first
// among equals), the typed part kept and the rest selected; Backspace does
// not complete; Return takes an item the text names, ignoring case.
TEST(ControlsTest, EditableComboBoxCompletesAndAccepts)
{
    Window window;
    ComboBox* box = host(window, std::make_unique<ComboBox>(std::vector<std::string>{
                                     "9:00 AM", "9:15 AM", "10:00 AM", "12:00 PM", "10:00 AM extra"}));
    box->setEditable(true);
    window.grab();
    ASSERT_TRUE(box->isEditable());
    EXPECT_FALSE(box->acceptsFocus());
    EXPECT_EQ(box->editText(), "9:00 AM");
    box->setCurrentIndex(-1);
    EXPECT_EQ(box->currentIndex(), -1);
    EXPECT_EQ(box->editText(), "");
    box->setCurrentIndex(0);
    int accepted = 0;
    int textChanges = 0;
    box->onAccepted = [&accepted] { ++accepted; };
    box->onEditTextChanged = [&textChanges] { ++textChanges; };

    TestInput::click(window, {20, 15});
    ASSERT_TRUE(box->field()->hasFocus());
    EXPECT_FALSE(box->isMenuOpen());
    TestInput::typeKey(window, key::letter('a'), ControlModifier);
    TestInput::typeText(window, "1");
    EXPECT_EQ(box->editText(), "10:00 AM");
    EXPECT_EQ(box->field()->selectedText(), "0:00 AM");
    EXPECT_EQ(box->field()->cursorPosition(), 1u);
    TestInput::typeText(window, "2");
    EXPECT_EQ(box->editText(), "12:00 PM");
    TestInput::typeKey(window, key::BackSpace);
    EXPECT_EQ(box->editText(), "12");
    TestInput::typeKey(window, key::Return);
    EXPECT_EQ(accepted, 1);
    EXPECT_EQ(box->currentIndex(), 0);
    EXPECT_FALSE(box->isMenuOpen());

    box->setEditText("10:00 am");
    TestInput::typeKey(window, key::Return);
    EXPECT_EQ(accepted, 2);
    EXPECT_EQ(box->currentIndex(), 2);
    EXPECT_EQ(box->editText(), "10:00 AM");
    EXPECT_GT(textChanges, 0);
}

// The arrow alone opens the list, as do Up, Down and F4 in the field;
// Space types; picking an item sets the text.
TEST(ControlsTest, EditableComboBoxOpensFromTheArrow)
{
    Window window;
    auto column = std::make_unique<Column>();
    ComboBox* box = column->addChild<ComboBox>(std::vector<std::string>{"One", "Two", "Three"});
    Switch* other = column->addChild<Switch>();
    box->setEditable(true);
    window.resize({300, 120});
    window.setContentView(std::move(column));
    window.show();
    window.grab();
    TestInput::setKeyboardFocus(window, true);
    const RectF bounds = box->geometry();
    int activated = -1;
    box->onActivated = [&activated](int index) { activated = index; };
    int focusLost = 0;
    box->onFocusLost = [&focusLost] { ++focusLost; };

    TestInput::click(window, {bounds.width - 20, 15});
    EXPECT_TRUE(box->isMenuOpen());
    EXPECT_TRUE(box->field()->hasFocus());
    TestInput::typeKey(window, key::Down);
    TestInput::typeKey(window, key::Return);
    EXPECT_FALSE(box->isMenuOpen());
    // The closed list's window goes on the next loop turn, as on Wayland
    // before the next key arrives.
    Application::instance()->loop().dispatch();
    EXPECT_EQ(activated, 1);
    EXPECT_EQ(box->editText(), "Two");

    TestInput::typeKey(window, key::End);
    TestInput::typeKey(window, key::Space, NoModifier, " ");
    EXPECT_EQ(box->editText(), "Two ");
    EXPECT_FALSE(box->isMenuOpen());
    TestInput::typeKey(window, key::F4);
    EXPECT_TRUE(box->isMenuOpen());
    TestInput::typeKey(window, key::Escape);
    EXPECT_FALSE(box->isMenuOpen());
    Application::instance()->loop().dispatch();
    TestInput::typeKey(window, key::Up);
    EXPECT_TRUE(box->isMenuOpen());
    TestInput::typeKey(window, key::Escape);
    Application::instance()->loop().dispatch();

    // A click left of the arrow is the field's.
    TestInput::click(window, {bounds.width - 50, 15});
    EXPECT_FALSE(box->isMenuOpen());
    EXPECT_TRUE(box->field()->hasFocus());
    other->setFocus();
    EXPECT_EQ(focusLost, 1);
}

// The field lies inside the box's paddings, under the arrow, its text 12
// from the left edge; the box keeps its colour while its field is pressed
// and rings it while focused.
TEST(ControlsTest, EditableComboBoxPlacesItsField)
{
    Window window;
    ComboBox* box = host(window, std::make_unique<ComboBox>(std::vector<std::string>{"12:00 AM"}));
    box->setGeometry({0, 0, 110, 28});
    box->setLayoutHints({.preferredWidth = 110});
    box->setEditable(true);
    window.grab();
    EXPECT_EQ(box->field()->geometry(), (RectF{12, 0, 86, 28}));
}

// FishUI's indicator, 16 high at a whole logical y (10 in a 35 high box),
// and no hover colour: only a press darkens the box.
TEST(ControlsTest, ComboBoxChevronAndHover)
{
    Window window;
    window.setBackgroundColor(Color::rgb(0xFFFFFF));
    ComboBox* box = host(window, std::make_unique<ComboBox>(std::vector<std::string>{"Never", "Every Day"}));
    window.grab();
    const RectF bounds = box->geometry();
    ASSERT_EQ(bounds.height, 28);
    const View* chevron = box->children()[1].get();
    EXPECT_EQ(chevron->geometry(), (RectF{bounds.width - 12 - 14, 7, 14, 14}));

    const auto fill = [&window, bounds] { return window.grab().pixel(int(bounds.x + 6), int(bounds.y + 14)); };
    const Color rest = fill();
    TestInput::movePointer(window, {bounds.x + 20, bounds.y + 14});
    EXPECT_EQ(fill(), rest);
    TestInput::press(window, {bounds.x + 20, bounds.y + 14});
    EXPECT_NE(fill(), rest);
}

// A disabled combo box: its text is the disabled text colour at 0.6.
TEST(ControlsTest, ComboBoxGreysItsTextWhenDisabled)
{
    Window window;
    ComboBox* box = host(window, std::make_unique<ComboBox>(std::vector<std::string>{"None"}));
    const auto darkest = [&window, box] {
        const Image image = window.grab();
        int value = 255;
        for (int y = 0; y < int(box->geometry().height); ++y) {
            for (int x = 0; x < int(box->geometry().width) / 2; ++x)
                value = std::min(value, int(image.pixel(x, y).g));
        }
        return value;
    };
    const Theme& theme = Theme::current();
    EXPECT_NEAR(darkest(), theme.text.g, 6);
    box->setEnabled(false);
    // The disabled label fades over the pop-up button's own fill.
    EXPECT_NEAR(darkest(), theme.disabledText.g * 0.6 + color(ColorId::ComboBoxBackground).g * 0.4, 6);
}

// The dark plate over a dark title bar: a dark line just outside its sides,
// nothing outside its top and bottom, light just inside the top and more
// inside the bottom, and no shadow under it.
TEST(ControlsTest, DarkWindowControlPlateEdge)
{
    window_controls::State state;
    state.dark = true;
    const Bitmap bitmap = window_controls::render(state, 2);
    ASSERT_EQ(bitmap.width(), 60);
    const auto over = [&bitmap](int x, int y) {
        const uint8_t* pixel = bitmap.bits() + size_t(y) * bitmap.stride() + size_t(x) * 4;
        return int(std::lround(pixel[1] + 38 * (255 - pixel[3]) / 255.0));
    };
    // The plate covers device pixels 10 to 53 both ways.
    EXPECT_NEAR(over(30, 9), 38, 2);
    EXPECT_NEAR(over(30, 50), 38, 2);
    EXPECT_NEAR(over(30, 56), 38, 1);
    EXPECT_GE(over(30, 10) - over(30, 18), 40);
    EXPECT_GE(over(30, 49) - over(30, 10), 15);
    EXPECT_LE(over(9, 30), 38 - 15);
    EXPECT_LE(over(50, 30), 38 - 15);
    EXPECT_NEAR(over(10, 30), over(14, 30), 4);
}

// A dark plate painted over a title bar, at 2 pixels a point.
class DarkPlateOnBar : public View
{
public:
    explicit DarkPlateOnBar(int bar)
        : m_bar(bar)
    {
    }

    void paint(Painter& painter) override
    {
        painter.fillRect(localRect(), Color {uint8_t(m_bar), uint8_t(m_bar), uint8_t(m_bar), 255});
        window_controls::State state;
        state.dark = true;
        window_controls::paint(painter, {5, 5, window_controls::kButton, window_controls::kButton}, state);
    }

private:
    int m_bar;
};

// Painted in a window the dark plate's light is added to what lies under it,
// so it brightens the top as much over a black title bar as over a grey one.
TEST(ControlsTest, DarkWindowControlPlateLightIsAdded)
{
    int gain[2] = {};
    const int bars[2] = {4, 90};
    for (int i = 0; i < 2; ++i) {
        Window window;
        window.resize({32, 32});
        window.setContentView(std::make_unique<DarkPlateOnBar>(bars[i]));
        window.setScale(2);
        window.show();
        const Image image = window.grab();
        // The plate covers device pixels 10 to 53 both ways.
        gain[i] = int(image.pixel(30, 10).g) - int(image.pixel(30, 18).g);
    }
    EXPECT_GE(gain[0], 40);
    EXPECT_NEAR(gain[0], gain[1], 3);
}

// The pressed plate while checked, as while the button's menu is open, in
// the alphas a header gives it.
TEST(ControlsTest, HeaderButtonShowsCheckedPlate)
{
    Window window;
    window.setBackgroundColor(Color::rgb(0xFFFFFF));
    HeaderButton* button = host(window, std::make_unique<HeaderButton>("menu"), {40, 40});
    const auto plate = [&window, button] {
        const RectF bounds = button->geometry();
        return int(window.grab().pixel(int(bounds.x + 5), int(bounds.y + 16)).g);
    };
    EXPECT_EQ(plate(), 255);
    button->setChecked(true);
    // 0x32 over white at 0.21.
    EXPECT_NEAR(plate(), 255 - 0.21 * (255 - 0x32), 1.5);
    button->setPlateAlphas({0.17, 0.26}, {0.21, 0.15});
    EXPECT_NEAR(plate(), 255 - 0.26 * (255 - 0x32), 1.5);
    button->setChecked(false);
    button->setHighlighted(true);
    EXPECT_NEAR(plate(), 255 - 0.17 * (255 - 0x32), 1.5);
}

TEST(ControlsTest, GlyphsFillTheirSize)
{
    Window window;
    auto icon = std::make_unique<Icon>("check", 16);
    icon->setColor(Color::rgb(0xFF0000));
    host(window, std::move(icon), {16, 16});
    const Image image = window.grab();
    int covered = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixel(x, y).g < 230)
                ++covered;
        }
    }
    // Drawn at its declared 64 pixels, the check would fall outside 16 by 16.
    EXPECT_GT(covered, 30);
}

TEST(ControlsTest, ThemeIconsFollowTheInheritChain)
{
    ThemeIcon icon("folder", 16);
    const std::string path = icon.path();
    if (!std::filesystem::exists("/usr/share/icons/" + Theme::current().iconTheme))
        GTEST_SKIP() << "the icon theme is not installed";
    EXPECT_FALSE(path.empty());
    // An unknown name falls back along its dashes.
    ThemeIcon fallback("folder-some-unknown-kind", 16);
    EXPECT_EQ(fallback.path(), path);
}

// The theme's calendar carries today's date: text in the slots of its dated
// drawing, the slots themselves not drawn. Too small for a weekday, it has
// the day alone, where its own drawing still has both.
TEST(ControlsTest, CalendarIconShowsTheDate)
{
    const std::filesystem::path path = ThemeIcon("office-calendar", 64).path();
    if (path.empty() || !std::filesystem::exists(path.parent_path().string() + "@dated/calendar.svg"))
        GTEST_SKIP() << "the icon theme has no dated calendar";
    Application& application = *Application::instance();
    const char* saved = std::getenv("LANGUAGE");
    const std::string previous = saved ? saved : "";
    std::string language = previous;
    // The icon is drawn again for a region with the next change of the
    // language.
    const auto inRegion = [&application, &language](const std::string& region) {
        tilanux::base::RegionalPreferences preferences;
        preferences.region = region;
        tilanux::base::Locale::setSystemPreferences(preferences);
        language = language == "en_GB" ? "en_AU" : "en_GB";
        application.setLanguageEnvironment({{"LANGUAGE", language}});
    };
    inRegion("US");
    const auto grab = [](const std::string& name, int size) {
        Window window;
        host(window, std::make_unique<ThemeIcon>(name, size), {double(size), double(size)});
        return window.grab();
    };
    const auto digitsOfToday = [] {
        return tilanux::base::DateTime::fromSecondsSinceEpoch(std::time(nullptr)).date.day >= 10 ? 2 : 1;
    };
    const int digitsBefore = digitsOfToday();
    const Image image = grab("office-calendar", 64);
    // If the day turned between the clock reads, the drawing may carry
    // either day; the smaller digit count is then the permissive bound.
    const int digits = std::min(digitsBefore, digitsOfToday());
    ASSERT_EQ(image.width(), 64);
    int weekday = 0;
    for (int y = 14; y < 22; ++y) {
        for (int x = 12; x < 52; ++x) {
            const Color pixel = image.pixel(x, y);
            if (pixel.r > 200 && pixel.g < 150)
                ++weekday;
        }
    }
    EXPECT_GT(weekday, 10);
    EXPECT_LT(weekday, 40 * 8 * 6 / 10);
    int day = 0;
    for (int y = 31; y < 50; ++y) {
        for (int x = 10; x < 54; ++x) {
            if (image.pixel(x, y).r < 120)
                ++day;
        }
    }
    // A day of one digit draws about half the ink of two; the floor must
    // hold on every day of the month, not only the one the test was
    // written on, while an undrawn slot stays near zero either way.
    EXPECT_GT(day, digits == 2 ? 30 : 14);
    EXPECT_LT(day, 44 * 19 * 6 / 10);

    const auto reddish = [](const Image& small) {
        int count = 0;
        for (int y = 0; y < small.height(); ++y) {
            for (int x = 0; x < small.width(); ++x) {
                const Color pixel = small.pixel(x, y);
                if (pixel.r - pixel.g > 40)
                    ++count;
            }
        }
        return count;
    };
    EXPECT_EQ(reddish(grab("office-calendar", 24)), 0);
    // By its path a file is drawn as it is.
    EXPECT_GT(reddish(grab(std::filesystem::canonical(path).string(), 24)), 0);

    // In Japan the weekday is as dark as the day.
    inRegion("JP");
    const Image dark = grab("office-calendar", 64);
    inRegion("US");
    EXPECT_EQ(reddish(dark), 0);
    int darkWeekday = 0;
    for (int y = 14; y < 22; ++y) {
        for (int x = 12; x < 52; ++x) {
            if (dark.pixel(x, y).r < 120)
                ++darkWeekday;
        }
    }
    EXPECT_GT(darkWeekday, 10);
    EXPECT_GT(reddish(grab("office-calendar", 64)), 10);

    using tilanux::base::RegionalPreferences;
    tilanux::base::Locale::setSystemPreferences(RegionalPreferences::read(RegionalPreferences::sessionPath()));
    application.setLanguageEnvironment({{"LANGUAGE", previous}});
}

namespace {

struct DividerHost
{
    DividerHost()
    {
        window.resize({600, 300});
        auto root = std::make_unique<View>();
        divider = root->addChild<SidebarDivider>(140, 400, 190);
        divider->setGeometry({190 - SidebarDivider::kWidth / 2, 0, SidebarDivider::kWidth, 300});
        window.setContentView(std::move(root));
        window.show();
        window.grab();
        divider->onResized = [this](double width) { resized.push_back(width); };
        divider->onFinished = [this](double width) { finished.push_back(width); };
    }

    Window window;
    SidebarDivider* divider;
    std::vector<double> resized;
    std::vector<double> finished;
};

} // namespace

// A drag moves the edge in whole pixels within the range, from the width
// laid out.
TEST(ControlsTest, SidebarDividerResizesWithinItsRange)
{
    DividerHost host;
    EXPECT_EQ(host.divider->cursorShape(), CursorShape::ResizeHorizontal);
    EXPECT_EQ(host.divider->sidebarWidth(), 190);
    host.divider->setSidebarWidth(300);
    TestInput::press(host.window, {190, 100});
    TestInput::movePointer(host.window, {250.4, 100});
    TestInput::movePointer(host.window, {900, 100});
    TestInput::movePointer(host.window, {-400, 100});
    TestInput::release(host.window, {-400, 100});
    ASSERT_GE(host.resized.size(), 3u);
    EXPECT_EQ(std::vector<double>(host.resized.begin(), host.resized.begin() + 3),
              (std::vector<double> {360, 400, 140}));
    EXPECT_EQ(host.finished, (std::vector<double> {140}));
}

// A double click puts back the default width.
TEST(ControlsTest, SidebarDividerDoubleClickRestoresTheDefault)
{
    DividerHost host;
    host.divider->setSidebarWidth(300);
    TestInput::click(host.window, {190, 100});
    TestInput::click(host.window, {190, 100});
    ASSERT_FALSE(host.finished.empty());
    EXPECT_EQ(host.finished.back(), 190);
}

TEST(ControlsTest, DestroyedChooserDoesNotDeliverQueuedPortalFailure)
{
    bool rejected = false;
    {
        FileChooser chooser;
        chooser.onRejected = [&] { rejected = true; };
        chooser.open();
    }
    Application::instance()->loop().dispatch();
    EXPECT_FALSE(rejected);
}

TEST(ControlsTest, AppearanceResolvesTheFullServiceSnapshot)
{
    const AppearancePreferences preferences{true, accent::silver, 13, "Sans", "Mono", "Test",
                                 false, false, true};
    const Theme theme = preferences.resolve();
    EXPECT_EQ(theme.highlight, accent::entry(accent::silver).color(true));
    EXPECT_EQ(theme.highlightedText, accent::entry(accent::silver).foreground(true));
    EXPECT_EQ(theme.fontFamily, "Sans");
    EXPECT_EQ(theme.fixedFontFamily, "Mono");
    EXPECT_DOUBLE_EQ(theme.fontPointSize, 13);
    EXPECT_EQ(theme.iconTheme, "Test");
    EXPECT_FALSE(theme.continuousCorners);
    EXPECT_FALSE(theme.coloredWindowControls);
    EXPECT_TRUE(theme.reduceTransparency);
}

TEST(ControlsTest, CommandsFollowValidationAndWindowMenuLifetime)
{
    Menu menu;
    Window window;
    window.resize({300, 120});
    window.setContentView(std::make_unique<View>());
    window.setMainMenu(&menu);
    window.show();
    bool enabled = false;
    int calls = 0;
    auto* file = menu.addSubmenu("File");
    const auto index = file->addItem("Open", [&] { ++calls; });
    file->bindCommand(index, 'o', ControlModifier);
    file->onAboutToShow = [&] { file->setItemEnabled(index, enabled); };
    TestInput::setKeyboardFocus(window, true);
    TestInput::typeKey(window, key::letter('o'), ControlModifier);
    EXPECT_EQ(calls, 0);
    enabled = true;
    TestInput::typeKey(window, key::letter('o'), ControlModifier);
    EXPECT_EQ(calls, 1);
    menu.clear();
    TestInput::typeKey(window, key::letter('o'), ControlModifier);
    EXPECT_EQ(calls, 1);
}

TEST(ControlsTest, ListStepsFromModelSelectionAfterReordering)
{
    Window window;
    auto* list = host(window, std::make_unique<ListView>());
    std::optional<size_t> selected;
    list->selectedRow = [&] { return selected; };
    list->onSelect = [&](size_t row) { selected = row; };
    list->createItem = [] { return std::make_unique<Label>(); };
    list->setRowCount(20);
    TestInput::setKeyboardFocus(window, true);
    list->setFocus();
    TestInput::typeKey(window, key::Down);
    EXPECT_EQ(selected, 0u);
    selected = 15;
    TestInput::typeKey(window, key::Up);
    EXPECT_EQ(selected, 14u);
    list->setRowCount(0);
    selected.reset();
    TestInput::typeKey(window, key::Down);
    EXPECT_FALSE(selected);
}

TEST(ControlsTest, CardButtonCancelsAnInterruptedPress)
{
    Window window;
    auto* button = host(window, std::make_unique<CardButton>(28));
    button->setGlyph("close");
    button->setAccessibleName("Close");
    EXPECT_EQ(button->accessibleName(), "Close");
    EXPECT_EQ(button->accessibleRole(), View::AccessibleRole::Button);
    int clicks = 0;
    button->onClicked = [&] { ++clicks; };
    button->setFocus();
    TestInput::pressKey(window, {.key = key::Space});
    EXPECT_TRUE(button->isPressed());
    button->setEnabled(false);
    TestInput::releaseKey(window, {.key = key::Space});
    EXPECT_FALSE(button->isPressed());
    EXPECT_EQ(clicks, 0);
    button->setEnabled(true);
    button->setFocus();
    TestInput::typeKey(window, key::Space);
    EXPECT_EQ(clicks, 1);
}
