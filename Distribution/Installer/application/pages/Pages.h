// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "DestinationDiscovery.h"
#include "LanguageConfiguration.h"

#include "contracts/InstallationRequest.h"
#include "contracts/PartitionPlan.h"
#include "ui/AssistantPage.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tilanux::ui {
class BusyIndicator;
class ProgressBar;
}


// The languages, each in its own name; the one chosen is spoken from then on.
class LanguagePage : public tilanux::ui::AssistantPage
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
    tilanux::ui::AssistantCard* m_card;
    tilanux::ui::ChoiceList* m_list;
    void select(size_t row);
    size_t m_selected = 0;
};

class UtilitiesPage : public tilanux::ui::AssistantPage
{
public:
    enum class Action { Install, DiskUtility };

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
class DiskPage : public tilanux::ui::AssistantPage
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
    tilanux::ui::AssistantCard* m_card;
    tilanux::ui::ChoiceList* m_list;
    tilanux::ui::BusyIndicator* m_busy;
    tilanux::ui::Label* m_message;
    std::vector<DiskInfo> m_disks;
    std::optional<DiskInfo> m_previous;
    bool m_reselect = false;
    int m_selected = -1;
    std::string m_error;
    bool m_loading = true;
};

// What is about to happen, before it does: the destination, the changes
// installing makes to it and, for a plan that rules them out, that system
// snapshots will not be available and why. Account, language and time zone
// belong to the Setup Assistant, not the installer, so the review does not
// show them.
class SummaryPage : public tilanux::ui::AssistantPage
{
public:
    SummaryPage();

    // With a plan, the partitions chosen by hand; without, the disk erased.
    void setSummary(const DiskInfo& disk, const installer::PartitionPlan* plan);
    // Installing erases data on the disk.
    double contentWidth() const override { return 592; }
    double minimumContentWidth() const override { return 352; }
    bool erases() const { return m_erases; }

    double contentHeight(double) const override;

protected:
    void layoutContent() override;

private:
    tilanux::ui::AssistantCard* m_card;
    tilanux::ui::SummaryItem* m_disk;
    tilanux::ui::Callout* m_warning;
    // Shown only for a plan whose system cannot have recovery protection.
    tilanux::ui::Callout* m_recovery;
    bool m_erases = true;
};

class ProgressPage : public tilanux::ui::AssistantPage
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

class ResultPage : public tilanux::ui::AssistantPage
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

    tilanux::ui::AssistantCard* m_card;
    tilanux::ui::Label* m_error;
};
