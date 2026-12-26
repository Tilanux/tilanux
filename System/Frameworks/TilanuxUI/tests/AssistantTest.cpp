// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The assistant window's size for an output, and the assistant components
// laying out long translated text without clipping at the assistants'
// minimum window and at fractional scales.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <memory>
#include <numbers>
#include <string>
#include <typeinfo>
#include <vector>

#include "ui/AssistantFrame.h"
#include "ui/AssistantMetrics.h"
#include "ui/AssistantPage.h"
#include "ui/DialogWindow.h"
#include "ui/Icon.h"
#include "ui/ScrollView.h"
#include "ui/Window.h"

using namespace tilanux::ui;
using namespace tilanux::ui::assistant;

TEST(AssistantWindowSize, Examples)
{
    struct Example
    {
        double output;
        SizeF window;
    };
    const Example examples[] = {
            // Narrower than the floor: as wide as the output, in whole pixels.
            {800, {800, 566}},
            {819.2, {819, 579}},
            // Typical displays keep the floor, 820 × 580.
            {1024, {820, 580}},
            {1366, {820, 580}},
            {1920, {820, 580}},
            // 38 percent once that is more than the floor.
            {2160, {821, 581}},
            {2560, {973, 688}},
            // Ultrawide and larger stop at the ceiling.
            {3440, {1100, 778}},
            {7680, {1100, 778}},
            {1, {1, 1}},
    };
    for (const Example& example : examples)
        EXPECT_EQ(assistantWindowSize(example.output), example.window) << example.output;
}

TEST(AssistantWindowSize, UnknownOutputsGetTheTypicalSize)
{
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    for (const double output : {std::numeric_limits<double>::quiet_NaN(), kInfinity, -kInfinity, 0.0, 0.5, -1366.0})
        EXPECT_EQ(assistantWindowSize(output), (SizeF{kWindowWidth, kWindowHeight})) << output;
}

TEST(AssistantWindowSize, NeverWiderThanTheOutput)
{
    SizeF previous;
    for (double output = 1; output <= 8000; output += 0.25) {
        const SizeF size = assistantWindowSize(output);
        ASSERT_LE(size.width, output) << output;
        ASSERT_EQ(size.width, std::floor(size.width)) << output;
        ASSERT_GE(size.width, std::min(kWindowWidth, std::floor(output))) << output;
        ASSERT_LE(size.width, kMaximumWindowWidth) << output;
        ASSERT_EQ(size.height, std::round(size.width / std::numbers::sqrt2)) << output;
        // A wider output never gets a smaller window.
        ASSERT_GE(size.width, previous.width) << output;
        previous = size;
    }
}

namespace {

// The assistants' minimum window, and the size of the metric's floor.
constexpr SizeF kWindowSizes[] = {{520, 360}, {kWindowWidth, kWindowHeight}};
constexpr double kScales[] = {1, 1.25, 1.5, 1.75};
constexpr double kGap = 12;

// Text of the length the installer's German catalog has.
struct Disk
{
    const char* title;
    const char* detail;
};
constexpr Disk kDisks[] = {
        {"Samsung SSD 990 PRO 2TB", "2 TB · /dev/nvme0n1 · Intern"},
        {"SanDisk Ultra", "15,4 GB · /dev/sda · Wechselmedium · Automatisch ab 16 GB"},
};

// Every assistant component that shows text, on one page.
class ComponentPage final : public AssistantPage
{
public:
    ComponentPage()
    {
        setThemeIcon("drive-harddisk");
        setTitle("Festplatte löschen und Tilanux installieren");
        setSubtitle("Die automatische Installation löscht den ausgewählten Datenträger. Prüfen Sie Ihre Auswahl. "
                    "Gehen Sie zurück, um etwas zu ändern.");
        m_choices = content()->addChild<AssistantCard>();
        m_list = addChoiceList(m_choices, ChoiceRow::kTallHeight);
        m_list->bindItem = [](View* item, size_t row) {
            auto* choice = static_cast<ChoiceRow*>(item);
            choice->setIconName("drive-harddisk");
            choice->setTitle(kDisks[row].title);
            choice->setDetail(kDisks[row].detail);
            choice->setSelected(row == 0);
            choice->setSeparatorVisible(row + 1 < std::size(kDisks));
        };
        m_list->setRowCount(std::size(kDisks));
        m_summary = content()->addChild<AssistantCard>();
        item = m_summary->addChild<SummaryItem>();
        item->setPicture(std::make_unique<ThemeIcon>("drive-harddisk", SummaryItem::kPictureSize));
        item->setText("Samsung SSD 990 PRO with Heatsink 4TB NV",
                      "/dev/nvme0n1 · Manuell partitioniert, 4 TB · Bei der Installation wird die Partitionstabelle "
                      "ersetzt und alle Partitionen werden gelöscht.");
        item->setSeparatorVisible(false);
        m_warning = content()->addChild<Callout>();
        m_warning->setText("Alle Daten auf Samsung SSD 990 PRO 2TB werden gelöscht. Dies kann nicht rückgängig "
                           "gemacht werden.\nBei der Installation wird die Partitionstabelle ersetzt und alle "
                           "Partitionen werden gelöscht.",
                           true);
        m_notice = content()->addChild<Callout>();
        m_notice->setText("Starten Sie den Computer neu und entfernen Sie das Installationsmedium, um Tilanux zu "
                          "verwenden.",
                          false);
    }

    double minimumContentWidth() const override { return 320; }

    double contentHeight(double width) const override
    {
        return std::size(kDisks) * ChoiceRow::kTallHeight + kGap + item->heightForWidth(width) + kGap
                + m_warning->heightForWidth(width) + kGap + m_notice->heightForWidth(width);
    }

    SummaryItem* item;

protected:
    void layoutContent() override
    {
        const double width = content()->geometry().width;
        double y = 0;
        const auto place = [&y, width](View* view, double height) {
            view->setGeometry({0, y, width, height});
            y += height + kGap;
        };
        place(m_choices, std::size(kDisks) * ChoiceRow::kTallHeight);
        m_list->setGeometry(m_choices->localRect());
        place(m_summary, item->heightForWidth(width));
        item->setGeometry(m_summary->localRect());
        place(m_warning, m_warning->heightForWidth(width));
        place(m_notice, m_notice->heightForWidth(width));
    }

private:
    AssistantCard* m_choices;
    ChoiceList* m_list;
    AssistantCard* m_summary;
    Callout* m_warning;
    Callout* m_notice;
};

std::string describe(const RectF& rect)
{
    return std::to_string(rect.x) + "," + std::to_string(rect.y) + " " + std::to_string(rect.width) + "x"
            + std::to_string(rect.height);
}

// The layout dump's lines of labels whose text does not fit them.
std::string clippedLines(const std::string& dump)
{
    std::string clipped;
    for (size_t start = 0; start < dump.size();) {
        const size_t end = dump.find('\n', start);
        const std::string line = dump.substr(start, end - start);
        if (line.ends_with(" clipped"))
            clipped += line + "\n";
        start = end == std::string::npos ? dump.size() : end + 1;
    }
    return clipped;
}

// Every shown view under `view` lies inside its parent, but for a scroll
// view's content and bars, which scroll.
void expectInsideParents(const View& view, double scale, const std::string& state)
{
    const double tolerance = 0.5 / scale;
    const RectF bounds = view.geometry();
    for (const auto& owned : view.children()) {
        const View& child = *owned;
        if (!child.isVisible())
            continue;
        const RectF box = child.geometry();
        if (!dynamic_cast<const ScrollView*>(&view))
            EXPECT_TRUE(box.x >= -tolerance && box.y >= -tolerance && box.right() <= bounds.width + tolerance
                        && box.bottom() <= bounds.height + tolerance)
                    << state << ": a " << typeid(child).name() << " at " << describe(box) << " leaves its "
                    << typeid(view).name() << " of " << describe(bounds);
        expectInsideParents(child, scale, state);
    }
}

// The navigation buttons are whole, inside the window and apart.
void expectNavigationReachable(const Window& window, const AssistantFrame& frame, const std::string& state)
{
    std::vector<RectF> occupied;
    for (const DialogButton* button : {frame.primary, frame.back, frame.other}) {
        if (!button->isVisible())
            continue;
        const RectF box = button->geometry();
        EXPECT_GE(box.width, button->sizeHint().width) << state;
        EXPECT_TRUE(box.x >= 0 && box.y >= 0 && box.right() <= window.size().width
                    && box.bottom() <= window.size().height)
                << state << ": a button at " << describe(box);
        for (const RectF& other : occupied)
            EXPECT_TRUE(box.right() <= other.x || other.right() <= box.x || box.bottom() <= other.y
                        || other.bottom() <= box.y)
                    << state << ": buttons at " << describe(box) << " and " << describe(other) << " overlap";
        occupied.push_back(box);
    }
}

} // namespace

TEST(AssistantLayout, LongTextFitsAtTheMinimumWidthAndFractionalScales)
{
    Window window;
    auto content = std::make_unique<AssistantFrame>();
    AssistantFrame* frame = content.get();
    frame->setTitle("Tilanux installieren");
    frame->other->setText("Manuell partitionieren");
    frame->back->setText("Zurück");
    frame->primary->setText("Festplatte löschen und installieren");
    auto* page = frame->pages->addChild<ComponentPage>();
    window.setContentView(std::move(content));
    window.show();
    for (const SizeF size : kWindowSizes) {
        for (const double scale : kScales) {
            const std::string state = std::to_string(int(size.width)) + "x" + std::to_string(int(size.height))
                    + " at " + std::to_string(scale);
            window.setScale(scale);
            window.resize(size);
            window.grab();
            const std::string dump = window.layoutDump();
            EXPECT_EQ(clippedLines(dump), "") << state << "\n" << dump;
            expectNavigationReachable(window, *frame, state);
            EXPECT_LE(page->content()->geometry().bottom(), page->geometry().height + 0.5 / scale) << state;
            expectInsideParents(*page, scale, state);
            // The text is long enough to wrap.
            EXPECT_GT(page->item->geometry().height, SummaryItem::kHeight) << state;
        }
    }
}
