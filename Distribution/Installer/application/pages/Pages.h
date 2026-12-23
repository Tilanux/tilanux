// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "DestinationDiscovery.h"
#include "LanguageConfiguration.h"
#include "RegionalConfiguration.h"
#include "views/Page.h"

#include "contracts/InstallationRequest.h"
#include "contracts/PartitionPlan.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tilanux::ui {
class BusyIndicator;
class DropDownPopup;
class ProgressBar;
class SearchField;
class TextField;
}


// The languages, each in its own name; the one chosen is spoken from then on.
class LanguagePage : public Page
{
public:
    LanguagePage();

    const InstallerLanguage& selectedLanguage() const;
    // Its own text again, in the language now spoken.
    void retranslate();
    void focusList();
    double minimumContentWidth() const override { return 280; }

    std::function<void()> onSelectionChanged;

    double contentHeight(double) const override;

protected:
    void layoutContent() override;

private:
    Card* m_card;
    ChoiceList* m_list;
    void select(size_t row);
    size_t m_selected = 0;
};

class UtilitiesPage : public Page
{
public:
    enum class Action { Install, Try, DiskUtility };

    UtilitiesPage();
    Action selection() const { return m_selection; }
    void select(Action action);
    std::function<void()> onActivated;

    bool acceptsFocus() const override { return true; }
    AccessibleRole accessibleRole() const override { return AccessibleRole::List; }
    double contentWidth() const override { return 536; }
    double minimumContentWidth() const override { return 340; }
    double contentHeight(double width) const override;

protected:
    void layoutContent() override;
    bool keyPress(const tilanux::ui::KeyEvent& event) override;

private:
    class Row;
    Action m_selection = Action::Install;
};

// The disks to install on, one chosen: side by side as tiles, or as a list
// when there are more than fit.
class DiskPage : public Page
{
public:
    DiskPage();
    bool acceptsFocus() const override { return true; }
    bool keyPress(const tilanux::ui::KeyEvent& event) override;

    void requireReselection();
    // Forgets the disks and the choice, as before the first listing.
    void discardDisks();
    void setLoading();
    void setDisks(std::vector<DiskInfo> disks, std::optional<DiskInfo> preferred = {});
    double minimumContentWidth() const override { return 320; }
    void setError(const std::string& error);
    // Null while none is chosen.
    const DiskInfo* selectedDisk() const;
    // The disks and the choice of a page made in another language.
    void takeStateFrom(const DiskPage& other);

    std::function<void()> onSelectionChanged;

    double contentWidth() const override;
    double contentHeight(double) const override;

protected:
    void layoutContent() override;

private:
    class Tile;

    bool isUsable(const DiskInfo& disk) const;
    std::string detailOf(const DiskInfo& disk, bool withPath) const;
    void select(int index);
    bool showsTiles() const;
    double tileHeight() const;
    double listHeight() const;

    tilanux::ui::View* m_row;
    std::vector<Tile*> m_tiles;
    Card* m_card;
    ChoiceList* m_list;
    tilanux::ui::BusyIndicator* m_busy;
    tilanux::ui::Label* m_message;
    std::vector<DiskInfo> m_disks;
    std::optional<DiskInfo> m_previous;
    bool m_reselect = false;
    int m_selected = -1;
    std::string m_error;
    bool m_loading = true;
};

// The first user and their picture, and the computer's name.
class AccountPage : public Page
{
public:
    AccountPage();
    ~AccountPage() override;

    // Everything filled in and valid.
    bool isComplete() const;
    void fill(installer::Options& options) const;
    void focusFirstField();
    void retranslate();
    void fillPassword(installer::Options& options) const;
    void clearPasswords();
    double minimumContentWidth() const override { return 392; }
    void fillProfile(installer::Options& options) const;

    std::function<void()> onChanged;
    // Enter in the last field.
    std::function<void()> onAccepted;

    double contentHeight(double) const override;

protected:
    void layoutContent() override;

private:
    class Form;
    class PictureGrid;

    struct Field
    {
        tilanux::ui::Label* caption;
        tilanux::ui::TextField* field;
    };

    Field addField();
    tilanux::ui::TextField* addTextField();
    void choosePicture();
    std::string problem() const;
    void changed();

    // Null without pictures to choose from.
    AccountPicture* m_picture = nullptr;
    std::unique_ptr<tilanux::ui::DropDownPopup> m_picker;
    PictureGrid* m_grid = nullptr;
    Form* m_card;
    Field m_fullName;
    Field m_userName;
    Field m_hostName;
    Field m_password;
    tilanux::ui::TextField* m_confirm;
    tilanux::ui::Label* m_message;
    bool m_userNameEdited = false;
    bool m_hostNameEdited = false;
};

// Searchable list of cities and countries.
class TimeZonePage : public Page
{
public:
    TimeZonePage();

    // Null while none is chosen.
    const TimeZone* selectedZone() const;
    double minimumContentWidth() const override { return 344; }
    void scrollToSelection();
    void focusSearch();
    // What the search field holds.
    void setQuery(const std::string& query);
    void takeStateFrom(const TimeZonePage& other);

    std::function<void()> onSelectionChanged;

    double contentHeight(double) const override;

protected:
    void layoutContent() override;

private:
    void select(int index);
    void filter();

    tilanux::ui::SearchField* m_search;
    Card* m_card;
    ChoiceList* m_list;
    tilanux::ui::Label* m_empty;
    std::vector<TimeZone> m_zones;
    std::vector<size_t> m_shown;
    int m_selected = -1;
};

// What is about to happen, before it does.
class SummaryPage : public Page
{
public:
    SummaryPage();

    // With a plan, the partitions chosen by hand; without, the disk erased.
    void setSummary(const installer::Options& options, const DiskInfo& disk, const TimeZone& zone,
                    const installer::PartitionPlan* plan);
    // Installing erases data on the disk.
    double contentWidth() const override { return 592; }
    double minimumContentWidth() const override { return 352; }
    bool erases() const { return m_erases; }

    double contentHeight(double) const override;

protected:
    void layoutContent() override;

private:
    Card* m_card;
    SummaryItem* m_disk;
    SummaryItem* m_account;
    SummaryItem* m_zone;
    Callout* m_warning;
    bool m_erases = true;
};

class ProgressPage : public Page
{
public:
    ProgressPage();

    double minimumContentWidth() const override { return 320; }
    void setDestination(const std::string& destination);
    void setProgress(const std::string& stage, double fraction, bool uncertain = false);
    void takeStateFrom(const ProgressPage& other);

    double contentHeight(double) const override;

protected:
    void layoutContent() override;

private:
    tilanux::ui::ProgressBar* m_bar;
    tilanux::ui::Label* m_stageText;
    tilanux::ui::Label* m_hint;
    std::string m_destination;
    bool m_uncertain = false;
    std::string m_stage;
    double m_fraction = 0;
};

class ResultPage : public Page
{
public:
    ResultPage();

    double minimumContentWidth() const override { return 320; }
    void setSucceeded();
    void setFailed(const std::string& error);

    double contentHeight(double) const override;

protected:
    void layoutContent() override;

private:
    void setBadge(const char* glyph, tilanux::ui::Color color);

    Card* m_card;
    tilanux::ui::Label* m_error;
};
