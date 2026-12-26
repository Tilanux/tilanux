// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "Preselection.h"

#include "base/I18n.h"
#include "base/Locale.h"
#include "tilanux/locale/Locale.h"
#include "tilanux/timedate/TimeZoneCatalog.h"
#include "ui/ComboBox.h"
#include "ui/SearchField.h"

#include <algorithm>
#include <cctype>

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace tilanux::setup {

static constexpr double kLayoutRowsShown = 5;
static constexpr double kLabelHeight = 20;
static constexpr double kControlHeight = 30;
static constexpr double kGap = 8;
static constexpr double kSectionGap = 18;

// The categories a region decides; the language keeps LANG and messages.
static constexpr const char* kRegionCategories[] = {"LC_NUMERIC", "LC_TIME", "LC_MONETARY", "LC_PAPER",
                                                    "LC_MEASUREMENT"};

static std::string territoryOf(const std::string& locale)
{
    const size_t underscore = locale.find('_');
    const size_t dot = locale.find('.');
    if (underscore == std::string::npos || dot == std::string::npos || dot <= underscore)
        return {};
    return locale.substr(underscore + 1, dot - underscore - 1);
}

static std::string lowerCase(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return text;
}

RegionPage::RegionPage(locale::Locale& locale, const OfferedLanguageCatalog& catalog, const SetupHints& hints)
    : m_locale(locale)
    , m_layouts(locale::keyboardLayouts())
{
    setThemeIcon("preferences-desktop-keyboard");

    // Only the offered locales are generated on the system, so only their
    // regions can format dates and numbers.
    for (const OfferedLanguage& language : catalog.languages) {
        if (std::find(m_regionLocales.begin(), m_regionLocales.end(), language.locale) == m_regionLocales.end())
            m_regionLocales.push_back(language.locale);
    }
    std::sort(m_regionLocales.begin(), m_regionLocales.end(), [](const std::string& a, const std::string& b) {
        return base::Locale::system().compare(timedate::TimeZoneCatalog::territoryName(territoryOf(a)),
                                              timedate::TimeZoneCatalog::territoryName(territoryOf(b)))
                < 0;
    });

    m_regionLabel = assistant::addLabel(content(), {}, 13, 600);
    m_region = content()->addChild<ComboBox>();
    m_region->onActivated = [this](int) {
        m_regionChosen = true;
        if (onChanged)
            onChanged();
    };

    // The installer's hint first, else the layout the system has now.
    m_layout = hintedKeyboardLayout(m_layouts, hints.keyboard);
    if (!m_layout) {
        const std::string variant = m_locale.keyboardVariant();
        const std::string current = m_locale.keyboardLayout() + (variant.empty() ? "" : "-" + variant);
        m_layout = hintedKeyboardLayout(m_layouts, current);
    }

    m_layoutLabel = assistant::addLabel(content(), {}, 13, 600);
    m_search = content()->addChild<SearchField>();
    m_search->onTextChanged = [this] { filter(); };
    m_card = content()->addChild<AssistantCard>();
    m_list = addChoiceList(m_card, ChoiceRow::kHeight);
    m_list->bindItem = [this](View* item, size_t row) {
        auto* choice = static_cast<ChoiceRow*>(item);
        const size_t index = m_shown[row];
        choice->setTitle(m_layouts[index].name);
        choice->setSelected(m_layout == index);
        choice->setSeparatorVisible(row + 1 < m_shown.size());
        choice->onClicked = [this, index] { selectLayout(index); };
    };
    m_list->selectedRow = [this]() -> std::optional<size_t> {
        const auto it = std::find(m_shown.begin(), m_shown.end(), m_layout.value_or(m_layouts.size()));
        return it == m_shown.end() ? std::nullopt : std::optional<size_t>(size_t(it - m_shown.begin()));
    };
    m_list->onSelect = [this](size_t row) {
        if (row < m_shown.size())
            selectLayout(m_shown[row]);
    };
    retranslate();
    filter();
}

void RegionPage::setLanguage(const OfferedLanguage& language)
{
    m_language = language.locale;
    if (m_regionChosen)
        return;
    const auto it = std::find(m_regionLocales.begin(), m_regionLocales.end(), language.locale);
    if (it != m_regionLocales.end())
        m_region->setCurrentIndex(int(it - m_regionLocales.begin()));
}

std::string RegionPage::territory() const
{
    const int index = m_region->currentIndex();
    if (index < 0 || size_t(index) >= m_regionLocales.size())
        return {};
    return territoryOf(m_regionLocales[size_t(index)]);
}

std::string RegionPage::regionName() const
{
    return m_region->currentText();
}

std::string RegionPage::layoutName() const
{
    return m_layout ? m_layouts[*m_layout].name : std::string();
}

bool RegionPage::canContinue() const
{
    const int region = m_region->currentIndex();
    return !m_language.empty() && region >= 0 && size_t(region) < m_regionLocales.size() && m_layout;
}

void RegionPage::apply(AppliedCallback done)
{
    if (!canContinue()) {
        done(tr("Choose a region and a keyboard layout."));
        return;
    }
    const std::string region = m_regionLocales[size_t(m_region->currentIndex())];
    const std::pair<std::string, std::string> layout = splitKeyboardLayoutId(m_layouts[*m_layout].id);
    // The keyboard follows once the locale is set; the first failure ends it.
    auto keyboard = [this, layout, done](const std::string& error) {
        if (!error.empty()) {
            done(error);
            return;
        }
        m_locale.setKeyboardLayout(layout.first, layout.second, done);
    };
    if (region == m_language) {
        // The language's own region: no per-category overrides.
        m_locale.setLanguage(m_language, std::move(keyboard));
        return;
    }
    std::vector<std::string> assignments {"LANG=" + m_language};
    for (const char* category : kRegionCategories)
        assignments.push_back(std::string(category) + "=" + region);
    m_locale.setLocale(assignments, std::move(keyboard));
}

void RegionPage::retranslate()
{
    setTitle(tr("Region and Keyboard"));
    setSubtitle(tr("Choose how dates and numbers look, and the keyboard you type with."));
    m_regionLabel->setText(tr("Region"));
    m_region->setAccessibleName(tr("Region"));
    std::vector<std::string> names;
    for (const std::string& locale : m_regionLocales)
        names.push_back(timedate::TimeZoneCatalog::territoryName(territoryOf(locale)));
    const int current = m_region->currentIndex();
    m_region->setItems(std::move(names));
    m_region->setCurrentIndex(current);
    m_layoutLabel->setText(tr("Keyboard Layout"));
    m_search->setPlaceholder(tr("Search"));
    m_search->setAccessibleName(tr("Search keyboard layouts"));
    m_list->setAccessibleName(tr("Keyboard Layout"));
    m_list->reload();
}

void RegionPage::focusFirst()
{
    m_region->setFocus(FocusReason::Keyboard);
}

void RegionPage::filter()
{
    const std::string query = lowerCase(m_search->text());
    m_shown.clear();
    for (size_t i = 0; i < m_layouts.size(); ++i) {
        if (query.empty() || lowerCase(m_layouts[i].name).find(query) != std::string::npos
            || lowerCase(m_layouts[i].id).find(query) != std::string::npos)
            m_shown.push_back(i);
    }
    m_list->setRowCount(m_shown.size());
    m_list->reload();
    if (const std::optional<size_t> row = m_list->selectedRow())
        m_list->reveal(*row);
}

void RegionPage::selectLayout(size_t index)
{
    m_list->setFocus();
    if (index >= m_layouts.size() || m_layout == index)
        return;
    m_layout = index;
    m_list->reload();
    if (onChanged)
        onChanged();
}

double RegionPage::contentWidth() const
{
    return assistant::kContentWidth;
}

double RegionPage::contentHeight(double) const
{
    return 2 * (kLabelHeight + kGap) + 2 * kControlHeight + kSectionGap + kGap
            + kLayoutRowsShown * ChoiceRow::kHeight;
}

void RegionPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    double y = 0;
    m_regionLabel->setGeometry({0, y, bounds.width, kLabelHeight});
    y += kLabelHeight + kGap;
    m_region->setGeometry({0, y, bounds.width, kControlHeight});
    y += kControlHeight + kSectionGap;
    m_layoutLabel->setGeometry({0, y, bounds.width, kLabelHeight});
    y += kLabelHeight + kGap;
    m_search->setGeometry({0, y, bounds.width, kControlHeight});
    y += kControlHeight + kGap;
    m_card->setGeometry({0, y, bounds.width, std::max(0.0, bounds.height - y)});
    m_list->setGeometry(m_card->localRect());
}

} // namespace tilanux::setup
