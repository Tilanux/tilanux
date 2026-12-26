// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The Setup Assistant's pages on the shared assistant frame, at the
// assistant's minimum window and at fractional scales, in English and in
// "en_XA", a catalog that says every message twice: no label's text is
// clipped, every page's content stays inside it, and the navigation buttons
// stay whole, inside the window and apart. The layout dump marks a clipped
// label. The system services are never reached: the clients get no bus, and
// nothing is applied.

#include "FirstAccount.h"
#include "OfferedLanguages.h"
#include "SetupProgress.h"
#include "SetupState.h"
#include "pages/Pages.h"

#include "base/I18n.h"
#include "tilanux/appearance/Appearance.h"
#include "tilanux/hostname/Hostname.h"
#include "tilanux/locale/Locale.h"
#include "tilanux/networkmanager/Handler.h"
#include "tilanux/networkmanager/NetworkModel.h"
#include "tilanux/timedate/TimeDate.h"
#include "tilanux/timedate/TimeZoneCatalog.h"
#include "ui/Application.h"
#include "ui/AssistantFrame.h"
#include "ui/AssistantMetrics.h"
#include "ui/DialogWindow.h"
#include "ui/ScrollView.h"
#include "platform/TestInput.h"
#include "ui/Window.h"

#include <gtest/gtest.h>
#include <libintl.h>

#include <memory>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

using namespace tilanux;
using namespace tilanux::setup;
using tilanux::i18n::tr;

namespace {

// The assistant's minimum window, and its size on a typical display.
constexpr ui::SizeF kWindowSizes[] = {{520, 360}, {ui::assistant::kWindowWidth, ui::assistant::kWindowHeight}};
constexpr double kScales[] = {1, 1.25, 1.5, 1.75};

std::string describe(const ui::RectF& rect)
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
void expectInsideParents(const ui::View& view, double scale, const std::string& state)
{
    const double tolerance = 0.5 / scale;
    const ui::RectF bounds = view.geometry();
    for (const auto& owned : view.children()) {
        const ui::View& child = *owned;
        if (!child.isVisible())
            continue;
        const ui::RectF box = child.geometry();
        if (!dynamic_cast<const ui::ScrollView*>(&view))
            EXPECT_TRUE(box.x >= -tolerance && box.y >= -tolerance && box.right() <= bounds.width + tolerance
                        && box.bottom() <= bounds.height + tolerance)
                    << state << ": a " << typeid(child).name() << " at " << describe(box) << " leaves its "
                    << typeid(view).name() << " of " << describe(bounds);
        expectInsideParents(child, scale, state);
    }
}

class SetupPageLayout : public testing::TestWithParam<const char*>
{
};

} // namespace

TEST_P(SetupPageLayout, TextFitsEveryPage)
{
    int argc = 1;
    char program[] = "setup-assistant-layout-test";
    char* argv[] = {program, nullptr};
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    i18n::setDomain("tilanux-setup-assistant");
    bindtextdomain("tilanux-setup-assistant", SETUP_TEST_CATALOGS);
    const std::string language = GetParam();
    app.setLanguageEnvironment({{"LANG", "en_US.UTF-8"}, {"LANGUAGE", language == "en" ? "" : language}});
    if (language != "en")
        ASSERT_STREQ(tr("Continue"), "Continue Continue") << "the catalog is not in use; is en_US.UTF-8 missing?";

    locale::Locale localeClient(nullptr);
    hostname::Hostname hostnameClient(nullptr);
    timedate::TimeDate timeDateClient(nullptr);
    const timedate::TimeZoneCatalog zones;
    appearance::Appearance appearanceClient;
    networkmanager::NetworkModel networks;
    networkmanager::Handler networkHandler;
    const OfferedLanguageCatalog catalog = readOfferedLanguages(OFFERED_LANGUAGES_SOURCE);
    ASSERT_TRUE(catalog.ok()) << catalog.error;
    const SetupHints hints {"de_DE.UTF-8", "de"};
    // Neither read nor written: nothing is applied. Both outlive the pages.
    SetupProgressStore progress("/nonexistent/setup-assistant-layout-test/progress.json");
    FirstAccount firstAccount(nullptr, progress);

    // The pages on the frame as the assistant's window holds them.
    ui::Window window;
    auto content = std::make_unique<ui::AssistantFrame>();
    ui::AssistantFrame& frame = *content;
    auto* languagePage = frame.pages->addChild<LanguagePage>(localeClient, catalog, hints);
    auto* regionPage = frame.pages->addChild<RegionPage>(localeClient, catalog, hints);
    auto* networkPage = frame.pages->addChild<NetworkPage>(networks, networkHandler);
    auto* accountPage = frame.pages->addChild<AccountPage>(hostnameClient, firstAccount);
    auto* dateTimePage = frame.pages->addChild<DateTimePage>(timeDateClient, zones);
    auto* appearancePage = frame.pages->addChild<AppearancePage>(appearanceClient, firstAccount);
    auto* finalPage = frame.pages->addChild<FinalPage>();
    window.setContentView(std::move(content));
    frame.setHeaderVisible(false);
    ASSERT_NE(languagePage->selected(), nullptr);
    regionPage->setLanguage(*languagePage->selected());
    dateTimePage->setTerritory(regionPage->territory());
    frame.other->setText(tr("Continue Without Network"));
    frame.back->setText(tr("Back"));
    frame.primary->setText(tr("Continue"));
    window.show();

    // The final step twice: with the password set for the account held,
    // and asking for it to sign in with, as after a restart.
    struct Step
    {
        const char* name;
        SetupPage* page;
        bool signsIn = false;
    };
    const std::vector<Step> steps {
            {"language", languagePage},
            {"region", regionPage},
            {"network", networkPage},
            {"account", accountPage},
            {"date and time", dateTimePage},
            {"appearance", appearancePage},
            {"final", finalPage},
            {"final, signing in", finalPage, true},
    };
    const auto show = [&](const Step& step) {
        SetupPage* shown = step.page;
        if (shown == finalPage)
            finalPage->setCompletion(true, step.signsIn, accountPage->userName());
        for (const Step& other : steps) {
            other.page->setVisible(other.page == shown);
            other.page->setEnabled(other.page == shown);
        }
        // The buttons each step shows; the final one completes setup.
        frame.other->setVisible(shown == networkPage);
        frame.back->setVisible(shown != languagePage);
        frame.primary->setVisible(true);
        frame.primary->setText(shown == finalPage ? tr("Start Using Tilanux") : tr("Continue"));
    };

    // A name typed: the account's first problem shows under the fields.
    show(steps[3]);
    window.resize({ui::assistant::kWindowWidth, ui::assistant::kWindowHeight});
    window.grab();
    ui::TestInput::setKeyboardFocus(window, true);
    accountPage->focusFirst();
    ui::TestInput::typeText(window, "Ada Lovelace");
    ASSERT_EQ(accountPage->fullName(), "Ada Lovelace");

    FinalPage::Summary summary;
    summary.language = languagePage->selected()->name;
    summary.region = regionPage->regionName();
    summary.keyboard = regionPage->layoutName();
    summary.account = accountPage->fullName() + " (" + accountPage->userName() + ")";
    summary.computer = accountPage->computerName();
    summary.timeZone = dateTimePage->zoneName();
    summary.appearance = appearancePage->dark() ? tr("Dark") : tr("Light");
    finalPage->setSummary(summary);

    for (const ui::SizeF size : kWindowSizes) {
        for (const double scale : kScales) {
            window.setScale(scale);
            window.resize(size);
            for (const Step& step : steps) {
                SetupPage* const page = step.page;
                const std::string state = language + " " + step.name + " at " + std::to_string(int(size.width)) + "x"
                        + std::to_string(int(size.height)) + ", scale " + std::to_string(scale);
                show(step);
                window.grab();
                const std::string dump = window.layoutDump();
                EXPECT_EQ(clippedLines(dump), "") << state << "\n" << dump;

                std::vector<ui::RectF> occupied;
                for (const ui::DialogButton* button : {frame.primary, frame.back, frame.other}) {
                    if (!button->isVisible())
                        continue;
                    const ui::RectF box = button->geometry();
                    EXPECT_GE(box.width, button->sizeHint().width) << state;
                    EXPECT_TRUE(box.x >= 0 && box.y >= 0 && box.right() <= size.width && box.bottom() <= size.height)
                            << state << ": a button at " << describe(box);
                    for (const ui::RectF& other : occupied)
                        EXPECT_TRUE(box.right() <= other.x || other.right() <= box.x || box.bottom() <= other.y
                                    || other.bottom() <= box.y)
                                << state << ": buttons at " << describe(box) << " and " << describe(other);
                    occupied.push_back(box);
                }

                EXPECT_LE(page->content()->geometry().bottom(), page->geometry().height + 0.5 / scale) << state;
                expectInsideParents(*page, scale, state);
            }
        }
    }
    app.setLanguageEnvironment({{"LANGUAGE", ""}});
}

INSTANTIATE_TEST_SUITE_P(Catalogs, SetupPageLayout, testing::Values("en", "en_XA"),
                         [](const testing::TestParamInfo<const char*>& info) { return std::string(info.param); });
