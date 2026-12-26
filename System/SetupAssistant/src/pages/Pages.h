// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "OfferedLanguages.h"
#include "PasswordBuffer.h"
#include "SetupState.h"
#include "base/Signal.h"
#include "base/Timer.h"
#include "base/WeakPtr.h"
#include "tilanux/locale/KeyboardLayouts.h"
#include "tilanux/networkmanager/NetworkModel.h"
#include "ui/AssistantPage.h"

namespace tilanux::locale {
class Locale;
}
namespace tilanux::hostname {
class Hostname;
}
namespace tilanux::timedate {
class TimeDate;
class TimeZoneCatalog;
}
namespace tilanux::appearance {
class Appearance;
}
namespace tilanux::networkmanager {
class Handler;
}
namespace tilanux::ui {
class ComboBox;
class Label;
class SearchField;
class Switch;
class TextField;
}

namespace tilanux::setup {

class FirstAccount;

// Reports how applying a step ended: the error the system service gave,
// empty once the service confirmed the change.
using AppliedCallback = std::function<void(const std::string& error)>;

// A page of one step. It shows what is offered and the choice made, and
// applies the choice through the step's system configuration client only
// when the user continues; the window moves on only once that succeeded.
class SetupPage : public ui::AssistantPage
{
public:
    using AssistantPage::AssistantPage;

    // Whether the choice is complete enough to apply.
    virtual bool canContinue() const { return true; }
    // Applies the choice. `done` runs once, from the event loop, with the
    // service's error or with nothing on success.
    virtual void apply(AppliedCallback done) = 0;
    // The page's text again, in the language now spoken.
    virtual void retranslate() = 0;
    // Gives the keyboard focus to the page's first control.
    virtual void focusFirst() = 0;

    // canContinue() may have changed.
    std::function<void()> onChanged;
};

// Greeting and language: the offered languages, each in its own name.
class LanguagePage : public SetupPage
{
public:
    LanguagePage(locale::Locale& locale, const OfferedLanguageCatalog& catalog, const SetupHints& hints);

    const OfferedLanguage* selected() const;
    bool canContinue() const override { return selected(); }
    void apply(AppliedCallback done) override;
    void retranslate() override;
    void focusFirst() override;
    double minimumContentWidth() const override { return 280; }
    double contentHeight(double width) const override;

protected:
    void layoutContent() override;

private:
    void select(size_t row);

    locale::Locale& m_locale;
    const OfferedLanguageCatalog& m_catalog;
    ui::AssistantCard* m_card;
    ui::ChoiceList* m_list;
    ui::Label* m_unavailable;
    std::optional<size_t> m_selected;
};

// Region and keyboard: the formats region among the offered locales, and
// the xkb layout the system and the login screen type with.
class RegionPage : public SetupPage
{
public:
    RegionPage(locale::Locale& locale, const OfferedLanguageCatalog& catalog, const SetupHints& hints);

    // The language step's choice decides the region preselected, until the
    // user picks another.
    void setLanguage(const OfferedLanguage& language);
    // The territory of the region chosen, such as "DE".
    std::string territory() const;
    std::string regionName() const;
    std::string layoutName() const;

    bool canContinue() const override;
    void apply(AppliedCallback done) override;
    void retranslate() override;
    void focusFirst() override;
    double contentWidth() const override;
    double minimumContentWidth() const override { return 320; }
    double contentHeight(double width) const override;

protected:
    void layoutContent() override;

private:
    void filter();
    void selectLayout(size_t index);

    locale::Locale& m_locale;
    std::vector<std::string> m_regionLocales;
    std::string m_language;
    bool m_regionChosen = false;
    const std::vector<locale::KeyboardLayout>& m_layouts;
    std::vector<size_t> m_shown;
    std::optional<size_t> m_layout;
    ui::Label* m_regionLabel;
    ui::ComboBox* m_region;
    ui::Label* m_layoutLabel;
    ui::SearchField* m_search;
    ui::AssistantCard* m_card;
    ui::ChoiceList* m_list;
};

// Network: the wired connection and the Wi-Fi networks in range. Only shown
// while the system has a wired or wireless device. A joined Wi-Fi network is
// stored as a system connection, for every account.
class NetworkPage : public SetupPage
{
public:
    NetworkPage(networkmanager::NetworkModel& model, networkmanager::Handler& handler);

    // A network is connected now.
    bool isConnected() const;
    std::string connectionName() const;

    bool canContinue() const override;
    // Joins the network chosen, or confirms the one already connected.
    void apply(AppliedCallback done) override;
    void retranslate() override;
    void focusFirst() override;
    double minimumContentWidth() const override { return 320; }
    double contentHeight(double width) const override;

protected:
    void layoutContent() override;

private:
    void rebuild();
    void select(size_t row);
    const networkmanager::NetworkItem* chosen() const;
    bool needsPassword() const;
    void settle();

    networkmanager::NetworkModel& m_model;
    networkmanager::Handler& m_handler;
    std::vector<networkmanager::NetworkItem> m_items;
    std::string m_chosenKey;
    // The join in progress and where its outcome goes.
    std::string m_joining;
    bool m_joinSeenActivating = false;
    AppliedCallback m_joined;
    ui::AssistantCard* m_card;
    ui::ChoiceList* m_list;
    ui::Label* m_empty;
    ui::TextField* m_password;
    base::Subscription m_changed;
    base::Timer m_deadline;
};

// Local account: the person's name, the account name and password, and the
// computer's name, checked with the shared account validation. Continuing
// creates the administrator account through FirstAccount, unless it exists,
// sets its password, then sets the computer's static host name. Once the
// account exists its names are fixed, and a password is entered only to
// change the one set.
class AccountPage : public SetupPage
{
public:
    AccountPage(hostname::Hostname& hostname, FirstAccount& firstAccount);

    std::string fullName() const;
    std::string userName() const;
    std::string computerName() const;
    // Shows the account FirstAccount found or created, and fixes its names.
    void showAccount();

    bool canContinue() const override;
    void apply(AppliedCallback done) override;
    void retranslate() override;
    void focusFirst() override;
    double minimumContentWidth() const override { return 320; }
    double contentHeight(double width) const override;

protected:
    void layoutContent() override;

private:
    // The first problem with what is entered, empty when there is none.
    std::string problem() const;
    void edited();

    hostname::Hostname& m_hostname;
    FirstAccount& m_firstAccount;
    ui::TextField* m_fullName;
    ui::TextField* m_userName;
    ui::TextField* m_password;
    ui::TextField* m_verify;
    ui::TextField* m_computerName;
    ui::Label* m_problem;
    // The user has typed their own account or computer name.
    bool m_userNameEdited = false;
    bool m_computerNameEdited = false;
    bool m_settingSuggestion = false;
    base::WeakPtrFactory<AccountPage> m_weak {this};
};

// Date and time: the time zone, found by place, and automatic time where a
// network time service is installed.
class DateTimePage : public SetupPage
{
public:
    DateTimePage(timedate::TimeDate& timeDate, const timedate::TimeZoneCatalog& zones);

    // The region step's choice decides the zones suggested before a search.
    void setTerritory(const std::string& territory);
    std::string zoneName() const;

    bool canContinue() const override { return !m_zone.empty(); }
    void apply(AppliedCallback done) override;
    void retranslate() override;
    void focusFirst() override;
    double minimumContentWidth() const override { return 320; }
    double contentHeight(double width) const override;

protected:
    void layoutContent() override;

private:
    void filter();
    void select(size_t row);

    timedate::TimeDate& m_timeDate;
    const timedate::TimeZoneCatalog& m_zones;
    std::string m_territory;
    std::string m_zone;
    std::vector<std::string> m_shown;
    ui::SearchField* m_search;
    ui::AssistantCard* m_card;
    ui::ChoiceList* m_list;
    ui::Switch* m_automatic;
};

// Appearance: light or dark, for the setup session and for the account
// setup created, whose first session starts in it.
class AppearancePage : public SetupPage
{
public:
    AppearancePage(appearance::Appearance& appearance, FirstAccount& firstAccount);

    bool dark() const { return m_dark; }

    bool canContinue() const override;
    // Done once the appearance service reports the mode chosen and
    // AccountsService recorded it for the account.
    void apply(AppliedCallback done) override;
    void retranslate() override;
    void focusFirst() override;
    double contentHeight(double width) const override;

protected:
    void layoutContent() override;

private:
    void select(bool dark);
    void settle();

    appearance::Appearance& m_appearance;
    FirstAccount& m_firstAccount;
    bool m_dark = false;
    bool m_chosen = false;
    AppliedCallback m_applied;
    ui::AssistantCard* m_card;
    ui::ChoiceList* m_list;
    base::Subscription m_changed;
    base::Timer m_deadline;
    base::WeakPtrFactory<AppearancePage> m_weak {this};
};

// Final configuration: what setup configured, before setup completes.
class FinalPage : public SetupPage
{
public:
    FinalPage();

    struct Summary
    {
        std::string language;
        std::string region;
        std::string keyboard;
        // Empty when setup continued without a network.
        std::string network;
        std::string account;
        std::string computer;
        std::string timeZone;
        std::string appearance;
    };
    void setSummary(const Summary& summary);

    // Whether setup can be completed from here: the window passes whether
    // the Setup shell's handoff channel is available. When the password set
    // for `userName` is no longer held, as after a restart, the page asks
    // for it, for the handoff alone; it is never set or checked here.
    void setCompletion(bool available, bool needsPassword, const std::string& userName);
    // The password typed for the handoff, in a wiping buffer; the field is
    // emptied.
    PasswordBuffer takePassword();

    bool canContinue() const override;
    // Applies nothing: the window completes setup from this step.
    void apply(AppliedCallback done) override;
    void retranslate() override;
    void focusFirst() override;
    double contentWidth() const override { return 520; }
    double minimumContentWidth() const override { return 320; }
    double contentHeight(double width) const override;

protected:
    void layoutContent() override;

private:
    double itemsHeight(double width) const;

    Summary m_summary;
    ui::AssistantCard* m_card;
    std::vector<ui::SummaryItem*> m_items;
    ui::TextField* m_password;
    bool m_available = false;
    bool m_needsPassword = false;
    std::string m_userName;
};

} // namespace tilanux::setup
