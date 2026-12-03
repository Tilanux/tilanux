// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include "pages/appdetailspage.h"

#include <cstdio>
#include <memory>

#include "base/i18n.h"
#include "catalog/apprecord.h"
#include "catalog/catalog.h"
#include "operations/operationmanager.h"
#include "ui/button.h"
#include "ui/color_provider.h"
#include "ui/image_view.h"
#include "ui/layout.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "window/storewindow.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace store {

namespace {

// One line of the page's facts: a label and its value.
class FactRow : public View
{
public:
    FactRow(std::string label, std::string value)
    {
        m_label = addChild<Label>(std::move(label));
        m_label->setColor(ColorId::DisabledText);
        m_value = addChild<Label>(std::move(value));
        m_value->setElide(Label::Elide::Right);
    }

protected:
    SizeF sizeHint() const override
    {
        const SizeF label = m_label->sizeHint();
        const SizeF value = m_value->sizeHint();
        return {100, std::max(label.height, value.height) + 2};
    }

    void layout() override
    {
        const RectF bounds = localRect();
        const double labelWidth = 110;
        const SizeF label = m_label->sizeHint();
        const SizeF value = m_value->sizeHint();
        m_label->setGeometry({0, (bounds.height - label.height) / 2, labelWidth, label.height});
        m_value->setGeometry({labelWidth, (bounds.height - value.height) / 2,
                              std::max(0.0, bounds.width - labelWidth), value.height});
    }

private:
    Label* m_label = nullptr;
    Label* m_value = nullptr;
};

// One screenshot: the file the metadata named, kept to the column's width
// with its own rounded corners.
class Screenshot : public View
{
public:
    explicit Screenshot(const std::string& path)
    {
        m_image = addChild<ImageView>();
        m_image->setSource(path);
        m_image->setFillMode(ImageView::FillMode::PreserveAspectFit);
        m_image->setCornerRadius(Theme::current().smallRadius);
        m_image->setSmooth(true);
    }

protected:
    SizeF sizeHint() const override
    {
        // The shape the column asks for: as wide as it is, a hand's height.
        return {100, 220};
    }

    void layout() override
    {
        m_image->setGeometry(localRect());
    }

    void paint(Painter& painter) override
    {
        const Theme& theme = Theme::current();
        painter.fillRoundedRect(localRect(), theme.smallRadius, theme.secondBackground);
    }

private:
    ImageView* m_image = nullptr;
};

// One source of several: a small selectable pill, as the source bar shows
// them beside the application's action.
class SourcePill : public View
{
public:
    SourcePill(std::string text, bool checked)
        : m_checked(checked)
    {
        m_label = addChild<Label>(std::move(text));
        m_label->setFontSize(Theme::current().fontSize() * 0.9);
        m_label->setWeight(m_checked ? 600 : 400);
        m_label->setColor(m_checked ? ColorId::HighlightedText : ColorId::Text);
    }

    std::function<void()> onClicked;

    void setChecked(bool checked)
    {
        if (checked == m_checked)
            return;
        m_checked = checked;
        m_label->setWeight(m_checked ? 600 : 400);
        m_label->setColor(m_checked ? ColorId::HighlightedText : ColorId::Text);
        requestPaint();
    }

protected:
    SizeF sizeHint() const override
    {
        const SizeF text = m_label->sizeHint();
        return {text.width + 22, 26};
    }
    bool acceptsPointer() const override { return true; }

    void layout() override
    {
        const SizeF text = m_label->sizeHint();
        m_label->setGeometry({(geometry().width - text.width) / 2,
                              (geometry().height - text.height) / 2, text.width, text.height});
    }

    void paint(Painter& painter) override
    {
        const Theme& theme = Theme::current();
        const RectF plate = localRect().adjusted(0, 1, -1, -1);
        painter.fillRoundedRect(plate, plate.height / 2,
                                m_checked ? theme.highlight
                                          : (m_hovered ? color(ColorId::ButtonBackgroundHovered)
                                                       : theme.secondBackground));
        painter.strokeRoundedRect(plate, plate.height / 2, color(ColorId::Border).withAlpha(0.5), 1);
    }

    void pointerEnter() override
    {
        m_hovered = true;
        requestPaint();
    }
    void pointerLeave() override
    {
        m_hovered = false;
        requestPaint();
    }
    void pointerRelease(const PointerEvent& event) override
    {
        if (event.button != MouseButton::Left || !localRect().contains(event.position))
            return;
        if (onClicked)
            onClicked();
    }

private:
    Label* m_label = nullptr;
    bool m_checked = false;
    bool m_hovered = false;
};

} // namespace

AppDetailsPage::AppDetailsPage(StoreWindow& store)
    : m_store(store)
{
    m_scroll = addChild<ScrollView>();
    m_scroll->setLayoutHints({.fillWidth = true, .fillHeight = true, .stretch = 1});
    m_content = m_scroll->setContent<Column>();
    m_content->setMargins(Margins{0, 10, 0, 24});
    m_content->setSpacing(4);

    m_subscriptions.push_back(m_store.catalog().changed.connect([this] {
        m_dirty = true;
        requestLayout();
    }));
    m_subscriptions.push_back(m_store.operations().changed.connect([this] {
        m_dirty = true;
        requestLayout();
    }));
}

void AppDetailsPage::setRecord(const std::string& recordId)
{
    if (m_recordId == recordId)
        return;
    m_recordId = recordId;
    m_permissions.clear();
    m_permissionsAsked = false;
    refresh();
}

void AppDetailsPage::refresh()
{
    for (View* view : m_dynamic)
        delete m_content->takeChild(view).release();
    m_dynamic.clear();

    std::shared_ptr<const AppRecord> record = m_store.catalog().byId(m_recordId);
    if (!record)
        return;

    // The source of the page's actions: the one the user last chose, or
    // the store's own first answer -- the native repository where one
    // carries the application, the Flatpak otherwise.
    SourceChoice choice;
    const auto chosen = m_choices.find(m_recordId);
    if (chosen != m_choices.end())
        choice = chosen->second;
    else if (record->native)
        choice = {SourceChoice::Kind::Native, 0};
    else if (!record->flatpaks.empty())
        choice = {SourceChoice::Kind::Flatpak, 0};

    // Where both variants of one application are installed, both are
    // managed; the choice says which.
    const bool bothInstalled = record->nativeInstalled && !record->installedFlatpakRef.empty();
    // The selector shows where a choice exists: several sources can
    // install what is not installed yet, or both variants are installed
    // and each is managed on its own.
    const bool selectorVisible = (!record->installed() && record->multiSource()) || bothInstalled;

    // The header: the application's icon, its name, its developer, its
    // one-line summary, and the actions of the moment.
    Row* header = m_content->addChild<Row>();
    header->setMargins(Margins{8, 6, 8, 10});
    header->setSpacing(14);
    AppIcon* icon = header->addChild<AppIcon>(80);
    icon->setIcon(record->icon);
    Column* identity = header->addChild<Column>();
    identity->setSpacing(1);
    Label* name = identity->addChild<Label>(record->name);
    name->setWeight(600);
    name->setFontSize(Theme::current().fontSize() * 1.25);
    if (!record->developer.empty()) {
        Label* developer = identity->addChild<Label>(record->developer);
        developer->setColor(ColorId::DisabledText);
    }
    Row* actions = identity->addChild<Row>();
    actions->setSpacing(8);
    actions->setMargins(Margins{0, 6, 0, 0});
    InstallButton* primary = actions->addChild<InstallButton>();
    const bool busy = m_store.operations().isBusy(record->id);
    if (busy) {
        int progress = -1;
        for (const OperationManager::Task& task : m_store.operations().tasks()) {
            if (task.recordId == record->id && task.state == OperationManager::Task::State::Running)
                progress = task.progress;
        }
        primary->setState(InstallButton::State::Progress, progress);
    } else if (record->updateAvailable()) {
        primary->setState(InstallButton::State::Update);
    } else if (record->installed()) {
        primary->setState(InstallButton::State::Open);
    } else if (record->native || !record->flatpaks.empty()) {
        primary->setState(InstallButton::State::Install);
    } else {
        primary->setState(InstallButton::State::Unavailable);
    }
    primary->onClicked = [this, id = record->id, choice] { m_store.installFrom(id, choice); };
    if (record->installed() && !busy) {
        Button* remove = actions->addChild<Button>(tr("Remove"));
        remove->onClicked = [this, id = record->id, choice] { m_store.removeFrom(id, choice); };
    }
    m_dynamic.push_back(header);

    // The source bar: one pill per source, the chosen one marked, choosing
    // governs the actions above it -- installs where nothing is installed
    // yet, removals where both variants are.
    if (selectorVisible) {
        Row* sources = m_content->addChild<Row>();
        sources->setMargins(Margins{8, 0, 8, 8});
        sources->setSpacing(6);
        const auto addPill = [this, &sources, &record](const std::string& text,
                                                       const SourceChoice& pillChoice,
                                                       bool checked) {
            auto* pill = sources->addChild<SourcePill>(text, checked);
            pill->setLayoutHints({.preferredWidth = -1, .preferredHeight = 24});
            pill->onClicked = [this, id = record->id, pillChoice] {
                m_choices[id] = pillChoice;
                m_dirty = true;
                requestLayout();
            };
        };
        if (record->native)
            addPill(tr("Debian package"), {SourceChoice::Kind::Native, 0},
                    choice.kind == SourceChoice::Kind::Native);
        for (size_t i = 0; i < record->flatpaks.size(); ++i) {
            const AppRecord::Flatpak& flatpak = record->flatpaks[i];
            const bool installedHere = record->installedFlatpakRef == flatpak.ref;
            const std::string text = (flatpak.remote.empty() ? tr("Flatpak") : flatpak.remote)
                    + (installedHere && bothInstalled ? std::string(" · ") + tr("installed")
                                                      : std::string());
            addPill(text, {SourceChoice::Kind::Flatpak, i},
                    choice.kind == SourceChoice::Kind::Flatpak && choice.flatpak == i);
        }
        m_dynamic.push_back(sources);
    }

    // The facts the sources carry.
    Column* facts = m_content->addChild<Column>();
    facts->setMargins(Margins{8, 0, 8, 8});
    facts->setSpacing(2);
    const auto addFact = [&facts, this](const std::string& label, const std::string& value) {
        if (value.empty())
            return;
        FactRow* row = facts->addChild<FactRow>(label, value);
        row->setLayoutHints({.fillWidth = true, .preferredHeight = -1});
        m_dynamic.push_back(row);
    };
    if (record->installed())
        addFact(tr("Installed version"),
                !record->installedVersion.empty() ? record->installedVersion
                     : !record->installedFlatpakBranch.empty() ? record->installedFlatpakBranch
                                                               : tr("Yes"));
    if (!record->installed() && record->native && !record->native->version.empty())
        addFact(tr("Version"), record->native->version);
    if (!record->nativeCandidateVersion.empty() && record->nativeUpdate)
        addFact(tr("Available version"), record->nativeCandidateVersion);
    if (!record->license.empty())
        addFact(tr("License"), record->license);
    if (!record->homepage.empty())
        addFact(tr("Website"), record->homepage);
    if (record->native && record->native->installedSize > 0)
        addFact(tr("Installed size"), bytes(record->native->installedSize));
    if (!record->installedFlatpakRef.empty())
        addFact(tr("Flatpak ref"), record->installedFlatpakRef);
    if (!facts->children().empty())
        m_dynamic.push_back(facts);

    // The description, paragraph by paragraph.
    if (!record->description.empty()) {
        auto* descriptionHeading = m_content->addChild<SectionHeading>(tr("About"));
        m_dynamic.push_back(descriptionHeading);
        size_t start = 0;
        std::string text = record->description;
        while (start <= text.size()) {
            size_t end = text.find("\n\n", start);
            const std::string paragraph =
                    text.substr(start, end == std::string::npos ? std::string::npos : end - start);
            std::string folded;
            for (char c : paragraph) {
                if (c != '\n')
                    folded += c;
                else if (!folded.empty() && folded.back() != ' ')
                    folded += ' ';
            }
            if (!folded.empty()) {
                Label* paragraphLabel = m_content->addChild<Label>(folded);
                paragraphLabel->setWrap(true);
                paragraphLabel->setLayoutHints({.fillWidth = true, .margins = Margins{8, 2, 8, 2}});
                m_dynamic.push_back(paragraphLabel);
            }
            if (end == std::string::npos)
                break;
            start = end + 2;
        }
    }

    // The permissions of the installed Flatpak, from its own metadata:
    // what the sandbox lets it reach. Asked once per record shown; the
    // answer rebuilds this page with its section.
    if (!record->installedFlatpakRef.empty() && !m_permissionsAsked) {
        m_permissionsAsked = true;
        const AsyncGuard::Watch watch = m_guard.watch();
        const std::string recordId = m_recordId;
        m_store.flatpak().loadMetadata(
                record->installedFlatpakRef, record->installedFlatpakSystem,
                [this, watch, recordId](const std::vector<std::string>& permissions, const std::string&) {
                    if (!watch.alive() || recordId != m_recordId)
                        return;
                    m_permissions = permissions;
                    m_dirty = true;
                    requestLayout();
                });
    }
    if (!record->installedFlatpakRef.empty() && !m_permissions.empty()) {
        auto* permissionsHeading = m_content->addChild<SectionHeading>(tr("Permissions"));
        m_dynamic.push_back(permissionsHeading);
        for (const std::string& permission : m_permissions) {
            Label* line = m_content->addChild<Label>(permission);
            line->setLayoutHints({.fillWidth = true, .margins = Margins{8, 1, 8, 1}});
            m_dynamic.push_back(line);
        }
    }

    // The screenshots, as far as their files are on the machine.
    size_t screenshots = 0;
    for (const std::string& path : record->screenshots) {
        if (screenshots >= 6 || path.empty() || path.find('/') == std::string::npos)
            continue;
        if (screenshots == 0) {
            auto* heading = m_content->addChild<SectionHeading>(tr("Screenshots"));
            m_dynamic.push_back(heading);
        }
        auto* shot = m_content->addChild<Screenshot>(path);
        shot->setLayoutHints({.fillWidth = true, .preferredHeight = 220});
        m_dynamic.push_back(shot);
        ++screenshots;
    }
}

std::string AppDetailsPage::bytes(uint64_t value)
{
    static const char* units[] = {"B", "kB", "MB", "GB"};
    double size = double(value);
    int unit = 0;
    while (size >= 1000 && unit < 3) {
        size /= 1000;
        ++unit;
    }
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%.1f %s", size, units[unit]);
    return buffer;
}

void AppDetailsPage::layout()
{
    View::layout();
    if (m_dirty) {
        m_dirty = false;
        refresh();
        View::layout();
    }
}

void AppDetailsPage::paint(Painter& painter)
{
    painter.fillRect(localRect(), Theme::current().background);
}

} // namespace store
