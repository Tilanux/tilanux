// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include "pages/downloadspage.h"

#include "base/i18n.h"
#include "operations/operationmanager.h"
#include "ui/button.h"
#include "ui/icon.h"
#include "ui/layout.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "widgets/appwidgets.h"
#include "window/storewindow.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace store {

namespace {

// One operation: its name, what it is doing, how far it has gone, the
// cancel of what can still be stopped and the retry of what ended badly.
// The row follows its task by the stable id the manager gave it, so
// nothing the manager does -- replacing a queued task, pruning finished
// ones -- ever moves a task under the row that shows it.
class TaskRow : public View
{
public:
    TaskRow(StoreWindow& store, uint64_t id)
        : m_store(store)
        , m_id(id)
    {
        const OperationManager::Task* task = store.operations().task(id);
        if (!task) {
            // A task the manager no longer holds: nothing to show.
            setVisible(false);
            return;
        }
        m_icon = addChild<Icon>(iconFor(task->kind), 18);
        m_name = addChild<Label>(task->name);
        m_name->setWeight(600);
        m_name->setElide(Label::Elide::Right);
        m_status = addChild<Label>();
        m_status->setColor(ColorId::DisabledText);
        m_status->setFontSize(Theme::current().smallFontSize());
        m_status->setElide(Label::Elide::Right);
        m_progress = addChild<ProgressBar>();
        m_cancel = addChild<Button>(tr("Cancel"));
        m_cancel->onClicked = [this] { m_store.operations().cancel(m_id); };
        m_retry = addChild<Button>(tr("Try again"));
        m_retry->onClicked = [this] { m_store.operations().retry(m_id); };
        refresh();
    }

    void refresh()
    {
        const OperationManager::Task* task = m_store.operations().task(m_id);
        if (!task) {
            setVisible(false);
            return;
        }
        setVisible(true);
        m_cancel->setVisible(false);
        m_retry->setVisible(false);
        switch (task->state) {
        case OperationManager::Task::State::Queued:
            m_status->setText(tr("Waiting"));
            m_status->setColor(ColorId::DisabledText);
            m_progress->setVisible(false);
            m_progress->setIndeterminate(true);
            m_cancel->setVisible(true);
            break;
        case OperationManager::Task::State::Running:
            m_status->setText(statusText(*task));
            m_status->setColor(ColorId::DisabledText);
            m_progress->setVisible(true);
            m_progress->setIndeterminate(task->progress < 0);
            m_progress->setValue(task->progress / 100.0);
            m_cancel->setVisible(true);
            break;
        case OperationManager::Task::State::Done:
            m_status->setText(tr("Done"));
            m_status->setColor(ColorId::DisabledText);
            m_progress->setVisible(false);
            break;
        case OperationManager::Task::State::Failed:
            m_status->setText(task->status.empty() ? tr("Failed") : task->status);
            m_status->setColor(ColorId::DestructiveAction);
            m_progress->setVisible(false);
            m_retry->setVisible(true);
            break;
        case OperationManager::Task::State::Cancelled:
            m_status->setText(tr("Cancelled"));
            m_status->setColor(ColorId::DisabledText);
            m_progress->setVisible(false);
            m_retry->setVisible(true);
            break;
        }
        requestLayout();
    }

protected:
    SizeF sizeHint() const override { return {100, 54}; }

    void layout() override
    {
        const RectF bounds = localRect();
        const double inset = 12;
        m_icon->setGeometry({inset, (bounds.height - 18) / 2, 18, 18});
        const double textX = inset + 18 + 10;
        // The control of the moment: the cancel while it can stop, the
        // retry after it ended badly, nothing once it is done.
        Button* control = nullptr;
        if (m_cancel->isVisible())
            control = m_cancel;
        else if (m_retry->isVisible())
            control = m_retry;
        const double controlWidth = control ? control->sizeHint().width + 8 : 0;
        const double textWidth = std::max(0.0, bounds.width - textX - controlWidth - inset);
        const SizeF name = m_name->sizeHint();
        const SizeF status = m_status->sizeHint();
        m_name->setGeometry({textX, inset, textWidth, name.height});
        m_status->setGeometry({textX, inset + name.height + 2, textWidth, status.height});
        if (m_progress->isVisible())
            m_progress->setGeometry({textX, bounds.height - inset - 4, textWidth, 4});
        else
            m_progress->setGeometry({textX, bounds.height - inset - 4, 0, 0});
        if (control) {
            const SizeF size = control->sizeHint();
            control->setGeometry({bounds.width - size.width - inset,
                                  (bounds.height - size.height) / 2, size.width, size.height});
        }
    }

    void paint(Painter& painter) override
    {
        const Theme& theme = Theme::current();
        painter.fillRoundedRect(localRect().adjusted(4, 2, -4, -2), theme.bigRadius, theme.secondBackground);
    }

private:
    static const char* iconFor(OperationManager::Kind kind)
    {
        switch (kind) {
        case OperationManager::Kind::InstallNative:
        case OperationManager::Kind::InstallLocalDeb:
        case OperationManager::Kind::InstallFlatpak:
        case OperationManager::Kind::InstallFlatpakRef:
        case OperationManager::Kind::InstallFlatpakBundle:
            return "software-install";
        case OperationManager::Kind::UpdateNative:
        case OperationManager::Kind::UpdateFlatpak:
            return "software-update-available";
        case OperationManager::Kind::RemoveNative:
        case OperationManager::Kind::RemoveFlatpak:
            return "edit-delete";
        }
        return "package-x-generic";
    }

    std::string statusText(const OperationManager::Task& task) const
    {
        if (task.status == "preparing")
            return tr("Preparing");
        if (task.status == "downloading")
            return tr("Downloading");
        if (task.status == "installing")
            return tr("Installing");
        if (task.progress >= 0)
            return std::to_string(task.progress) + "%";
        return {};
    }

    StoreWindow& m_store;
    uint64_t m_id;
    Icon* m_icon = nullptr;
    Label* m_name = nullptr;
    Label* m_status = nullptr;
    ProgressBar* m_progress = nullptr;
    Button* m_cancel = nullptr;
    Button* m_retry = nullptr;
};

} // namespace

DownloadsPage::DownloadsPage(StoreWindow& store)
    : m_store(store)
{
    m_scroll = addChild<ScrollView>();
    m_scroll->setLayoutHints({.fillWidth = true, .fillHeight = true, .stretch = 1});
    m_content = m_scroll->setContent<Column>();
    m_content->setMargins(Margins{0, 10, 0, 24});
    m_content->setSpacing(4);

    m_empty = addChild<Label>(tr("No downloads or other operations. Everything the store is asked "
                                 "to do appears here with its progress."));
    m_empty->setColor(ColorId::DisabledText);
    m_empty->setWrap(true);
    m_empty->setTextAlignment(Label::TextAlignment::Center);
    m_empty->setLayoutHints({.fillWidth = true, .alignment = Alignment::Center});

    m_subscriptions.push_back(m_store.operations().changed.connect([this] {
        m_dirty = true;
        requestLayout();
    }));
    refresh();
}

void DownloadsPage::refresh()
{
    for (View* view : m_dynamic)
        delete m_content->takeChild(view).release();
    m_dynamic.clear();

    const std::vector<OperationManager::Task>& tasks = m_store.operations().tasks();
    m_empty->setVisible(tasks.empty());
    // Newest first: what runs is at the top of the page.
    for (size_t i = tasks.size(); i-- > 0;) {
        auto* row = m_content->addChild<TaskRow>(m_store, tasks[i].id);
        if (!row->isVisible()) {
            // A task the manager pruned between the snapshot and the row.
            m_content->takeChild(row).reset();
            continue;
        }
        row->setLayoutHints({.fillWidth = true, .preferredHeight = 54});
        m_dynamic.push_back(row);
    }
}

void DownloadsPage::layout()
{
    const RectF bounds = localRect();
    m_scroll->setGeometry(bounds);
    m_empty->setGeometry(bounds.adjusted(48, 24, -48, -24));
    View::layout();
    if (m_dirty) {
        m_dirty = false;
        refresh();
        View::layout();
    }
}

void DownloadsPage::paint(Painter& painter)
{
    painter.fillRect(localRect(), Theme::current().background);
}

} // namespace store
