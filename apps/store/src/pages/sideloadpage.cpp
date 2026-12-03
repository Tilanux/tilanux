// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include "pages/sideloadpage.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>

#include "base/i18n.h"
#include "base/packagekit_info.h"
#include "operations/operationmanager.h"
#include "ui/button.h"
#include "ui/dialog_window.h"
#include "ui/icon.h"
#include "ui/layout.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "window/storewindow.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace store {

namespace {

using packagekit_info::plannedInstall;
using packagekit_info::plannedRemoval;

// The last part of a path.
std::string fileName(const std::string& path)
{
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// The group header a line like "[Flatpak Ref]" names, or empty.
std::string iniGroup(const std::string& line)
{
    const size_t start = line.find('[');
    if (start == std::string::npos)
        return {};
    const size_t end = line.find(']', start);
    if (end == std::string::npos)
        return {};
    return line.substr(start + 1, end - start - 1);
}

// One fact of the file the page holds, as the details page shows its own.
class FactRow : public View
{
public:
    FactRow(std::string label, std::string value)
    {
        m_label = addChild<Label>(std::move(label));
        m_label->setColor(ColorId::DisabledText);
        m_value = addChild<Label>(std::move(value));
        m_value->setWrap(true);
        m_value->setLayoutHints({.fillWidth = true});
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
        m_label->setGeometry({0, 0, labelWidth, label.height});
        m_value->setGeometry({labelWidth, 0, std::max(0.0, bounds.width - labelWidth),
                              std::max(label.height, bounds.height)});
    }

private:
    Label* m_label = nullptr;
    Label* m_value = nullptr;
};

} // namespace

SideloadPage::SideloadPage(StoreWindow& store)
    : m_store(store)
{
    m_scroll = addChild<ScrollView>();
    m_scroll->setLayoutHints({.fillWidth = true, .fillHeight = true, .stretch = 1});
    m_content = m_scroll->setContent<Column>();
    m_content->setMargins(Margins{0, 10, 0, 24});
    m_content->setSpacing(4);

    m_subscriptions.push_back(m_store.operations().changed.connect([this] {
        m_dirtyLayout = true;
        requestLayout();
    }));
}

void SideloadPage::layout()
{
    View::layout();
    if (m_dirtyLayout) {
        m_dirtyLayout = false;
        refresh();
        View::layout();
    }
}

void SideloadPage::clear()
{
    ++m_generation;
    m_path.clear();
    m_kind = Kind::None;
    m_name.clear();
    m_version.clear();
    m_summary.clear();
    m_detail.clear();
    m_ref.clear();
    m_url.clear();
    m_runtime = false;
    m_wouldInstall.reset();
    m_wouldRemove.reset();
    m_inspected = false;
    m_blocked = false;
    m_error.clear();
    m_warning.clear();
}

// The kind of a package file, read from what the file itself is. The name
// is a hint for the two forms that share a text format; the content
// decides, because a file's name says nothing the file's bytes do not.
int SideloadPage::detectKind(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return static_cast<int>(Kind::Unknown);
    char head[24] = {};
    file.read(head, sizeof(head));
    const std::streamsize read = file.gcount();
    // A .deb is an ar archive whose first member is debian-binary.
    if (read >= 20 && std::memcmp(head, "!<arch>\ndebian-binary", 20) == 0)
        return static_cast<int>(Kind::Deb);
    // A Flatpak bundle is a gzip-compressed Ostree repository.
    if (read >= 2 && static_cast<unsigned char>(head[0]) == 0x1f
        && static_cast<unsigned char>(head[1]) == 0x8b)
        return static_cast<int>(Kind::FlatpakBundle);
    // The Flatpak text forms are INI files whose group header says which
    // they are; read the first lines for it.
    file.clear();
    file.seekg(0);
    std::string line;
    for (int lines = 0; lines < 32 && std::getline(file, line); ++lines) {
        const std::string group = iniGroup(line);
        if (group == "Flatpak Repo")
            return static_cast<int>(Kind::FlatpakRepo);
        if (group == "Flatpak Ref")
            return static_cast<int>(Kind::FlatpakRef);
    }
    return static_cast<int>(Kind::Unknown);
}

void SideloadPage::setPath(const std::string& path)
{
    clear();
    if (path.empty()) {
        for (View* view : m_dynamic)
            delete m_content->takeChild(view).release();
        m_dynamic.clear();
        return;
    }
    m_path = path;
    m_kind = static_cast<Kind>(detectKind(path));
    if (m_kind == Kind::Deb)
        inspectDeb(path);
    else if (m_kind == Kind::FlatpakRef || m_kind == Kind::FlatpakBundle)
        inspectFlatpakFile(path);
    refresh();
}

void SideloadPage::inspectDeb(const std::string& path)
{
    // The file's own description first: read from the file, nothing run
    // from it and nothing installed.
    const uint64_t generation = m_generation;
    const AsyncGuard::Watch watch = m_guard.watch();
    m_detail = tr("Reading the package...");
    m_store.catalog().packageKit().catalog().localDetails(
            {path}, [this, watch, generation, path](
                            const std::vector<tilanux::packagekit::Details>& details,
                            const tilanux::packagekit::Transaction::Result&) {
                if (!watch.alive() || generation != m_generation)
                    return;
                if (!details.empty()) {
                    const tilanux::packagekit::Details& file = details.front();
                    // The package id is "name;version;arch;".
                    const size_t first = file.id.find(';');
                    const size_t second = first == std::string::npos ? std::string::npos
                                                                     : file.id.find(';', first + 1);
                    m_name = first == std::string::npos ? file.id : file.id.substr(0, first);
                    m_version = second == std::string::npos ? std::string()
                                                            : file.id.substr(first + 1, second - first - 1);
                    m_summary = file.summary;
                }
                // Then what installing it would do, without doing it.
                m_detail = tr("Checking what the installation would do...");
                auto simulation = std::make_shared<tilanux::packagekit::Operation>();
                auto wouldInstall = std::make_shared<std::vector<std::string>>();
                auto wouldRemove = std::make_shared<std::vector<std::string>>();
                m_wouldInstall = wouldInstall;
                m_wouldRemove = wouldRemove;
                simulation->onPackages = [wouldInstall, wouldRemove](
                        const std::vector<tilanux::packagekit::Package>& packages) {
                    for (const tilanux::packagekit::Package& package : packages) {
                        if (plannedInstall(package.info))
                            wouldInstall->push_back(package.id);
                        else if (plannedRemoval(package.info))
                            wouldRemove->push_back(package.id);
                    }
                };
                simulation->onFinished = [this, watch, generation, wouldInstall, wouldRemove](
                        const tilanux::packagekit::Operation::Result& result) {
                    if (!watch.alive() || generation != m_generation)
                        return;
                    m_inspected = true;
                    if (!result.success) {
                        m_error = result.error.empty() ? tr("The package could not be read.")
                                                       : result.error;
                    } else {
                        // The Tilanux desktop's own components never go
                        // through a local file.
                        for (const std::string& id : *wouldRemove) {
                            const std::string name = id.substr(0, id.find(';'));
                            if (name.rfind("tilanux-", 0) == 0) {
                                m_blocked = true;
                                m_warning = tilanux::i18n::format(
                                        tr("Installing this package would remove {other}, which the "
                                           "Tilanux desktop needs. It is not installed from here."),
                                        {{"other", name}});
                                break;
                            }
                        }
                    }
                    m_detail.clear();
                    refresh();
                };
                simulation->simulateInstallFiles({path});
                refresh();
            });
}

void SideloadPage::inspectFlatpakFile(const std::string& path)
{
    // The file's own description of what it carries, read from the file
    // alone: the ref and the repository a reference names, the ref a
    // bundle holds.
    const uint64_t generation = m_generation;
    const AsyncGuard::Watch watch = m_guard.watch();
    m_detail = tr("Reading the file...");
    const bool reference = m_kind == Kind::FlatpakRef;
    const auto answered = [this, watch, generation](const FlatpakFileData& data, const std::string& error) {
        if (!watch.alive() || generation != m_generation)
            return;
        m_detail.clear();
        if (!error.empty()) {
            m_error = error;
        } else {
            m_ref = data.ref;
            m_url = data.url;
            m_runtime = data.runtime;
            // The name between the kind and the architecture of the ref.
            const size_t first = data.ref.find('/');
            const size_t second = first == std::string::npos ? std::string::npos
                                                             : data.ref.find('/', first + 1);
            if (first != std::string::npos && second != std::string::npos) {
                m_name = data.ref.substr(first + 1, second - first - 1);
                const size_t lastSlash = data.ref.rfind('/');
                if (lastSlash != std::string::npos && lastSlash > second)
                    m_version = data.ref.substr(lastSlash + 1);
            }
        }
        m_inspected = true;
        refresh();
    };
    if (reference)
        m_store.flatpak().inspectRefFile(path, answered);
    else
        m_store.flatpak().inspectBundle(path, answered);
}

void SideloadPage::refresh()
{
    for (View* view : m_dynamic)
        delete m_content->takeChild(view).release();
    m_dynamic.clear();

    if (m_kind == Kind::None)
        return;

    // The file's identity.
    Row* header = m_content->addChild<Row>();
    header->setMargins(Margins{8, 6, 8, 10});
    header->setSpacing(14);
    const char* icon = "package-x-generic";
    if (m_kind == Kind::Deb)
        icon = "application-vnd.debian.binary-package";
    else if (m_kind != Kind::Unknown)
        icon = "application-x-flatpak";
    auto* glyph = header->addChild<Icon>(icon, 40);
    (void)glyph;
    Column* identity = header->addChild<Column>();
    identity->setSpacing(1);
    auto* name = identity->addChild<Label>(!m_name.empty() ? m_name
                                                            : fileName(m_path));
    name->setWeight(600);
    name->setFontSize(Theme::current().fontSize() * 1.2);
    if (!m_version.empty()) {
        auto* version = identity->addChild<Label>(m_version);
        version->setColor(ColorId::DisabledText);
    }
    if (!m_summary.empty()) {
        auto* summary = identity->addChild<Label>(m_summary);
        summary->setWrap(true);
        summary->setLayoutHints({.fillWidth = true});
    }
    m_dynamic.push_back(header);

    // The path itself, so the user sees which file this is.
    auto* fileRow = m_content->addChild<FactRow>(tr("File"), m_path);
    fileRow->setLayoutHints({.fillWidth = true, .preferredHeight = -1});
    m_dynamic.push_back(fileRow);

    // What the file itself says it carries.
    if (!m_ref.empty()) {
        auto* refRow = m_content->addChild<FactRow>(tr("Flatpak ref"), m_ref);
        refRow->setLayoutHints({.fillWidth = true, .preferredHeight = -1});
        m_dynamic.push_back(refRow);
    }
    if (!m_url.empty()) {
        auto* urlRow = m_content->addChild<FactRow>(tr("Repository"), m_url);
        urlRow->setLayoutHints({.fillWidth = true, .preferredHeight = -1});
        m_dynamic.push_back(urlRow);
    }

    const auto paragraph = [this](const std::string& text, bool warning = false) {
        auto* label = m_content->addChild<Label>(text);
        label->setWrap(true);
        label->setLayoutHints({.fillWidth = true, .margins = Margins{8, 4, 8, 4}});
        if (warning)
            label->setColor(ColorId::DestructiveAction);
        m_dynamic.push_back(label);
        return label;
    };

    if (!m_detail.empty())
        paragraph(m_detail);

    if (m_kind == Kind::Deb) {
        // A local package file is not a repository package: no signature
        // answers for it. The page says so plainly, and the confirmation
        // is explicit.
        paragraph(tr("This is a package file, not a package from a repository. Nothing vouches "
                     "for it: it is installed as it is, exactly because you chose the file. "
                     "Install it only if you trust where it came from."));
        if (m_inspected && m_error.empty()) {
            if (!m_blocked) {
                if (m_wouldInstall && !m_wouldInstall->empty() && m_wouldInstall->size() > 1)
                    paragraph(tilanux::i18n::format(
                            tr("Installing it would install {count} packages in all."),
                            {{"count", std::to_string(m_wouldInstall->size())}}));
                if (m_wouldRemove && !m_wouldRemove->empty())
                    paragraph(tilanux::i18n::format(
                            tr("Installing it would remove {count} packages."),
                            {{"count", std::to_string(m_wouldRemove->size())}}));
            }
            if (m_blocked)
                paragraph(m_warning, true);
        }
    } else if (m_kind == Kind::FlatpakRef) {
        paragraph(tr("A Flatpak reference: the repository it names is added if the system does "
                     "not have it, and the application installs from there. The Flatpak system "
                     "helper asks for its own authorization."));
    } else if (m_kind == Kind::FlatpakBundle) {
        paragraph(tr("A Flatpak bundle file: the application installs from this file, together "
                     "with the runtime it needs if the system does not have it."));
    } else if (m_kind == Kind::FlatpakRepo) {
        paragraph(tr("A Flatpak repository file: the repository is added, and its application "
                     "catalog is downloaded. Nothing installs from it by itself."));
    } else if (m_kind == Kind::Unknown) {
        paragraph(tr("This file is not a package the store knows how to install."));
        return;
    }

    if (!m_error.empty())
        paragraph(m_error, true);

    // The action, when there is one.
    if (m_error.empty() && !m_blocked) {
        Row* actions = m_content->addChild<Row>();
        actions->setMargins(Margins{8, 8, 8, 4});
        actions->setSpacing(8);
        if (m_kind == Kind::FlatpakRepo) {
            auto* add = actions->addChild<Button>(tr("Add repository"));
            add->onClicked = [this] { install(); };
        } else {
            auto* installButton = actions->addChild<Button>(
                    m_kind == Kind::Deb ? tr("Install package") : tr("Install"));
            installButton->onClicked = [this] { install(); };
        }
        m_dynamic.push_back(actions);
    }
}

void SideloadPage::install()
{
    if (m_path.empty())
        return;

    if (m_kind == Kind::FlatpakRepo) {
        // The repository file goes straight to the worker: the system
        // helper asks for its own authorization.
        const uint64_t generation = m_generation;
        const AsyncGuard::Watch watch = m_guard.watch();
        m_detail = tr("Adding the repository...");
        m_store.flatpak().addRepoFile(m_path, [this, watch, generation](const std::string& error) {
            if (!watch.alive() || generation != m_generation)
                return;
            m_detail.clear();
            if (error.empty()) {
                const AsyncGuard::Watch refreshWatch = m_guard.watch();
                m_store.flatpak().refreshAppstream(true, [this, refreshWatch](const std::string&) {
                    if (!refreshWatch.alive())
                        return;
                    m_store.catalog().refreshInstalled();
                    m_store.catalog().refreshSources();
                });
                m_error.clear();
            } else {
                m_error = error;
            }
            refresh();
        });
        refresh();
        return;
    }

    // Everything else asks first, in the words of its kind.
    std::string question;
    std::string body;
    if (m_kind == Kind::Deb) {
        question = tilanux::i18n::format(tr("Install {name}?"), {{"name", m_name.empty() ? m_path : m_name}});
        body = tr("The package file is installed exactly as it is. It is not checked against "
                  "any repository's signature.");
    } else {
        question = tilanux::i18n::format(tr("Install {name}?"),
                                          {{"name", m_name.empty() ? m_path : m_name}});
        body = tr("The application installs from this file.");
    }
    auto* dialog = new ConfirmDialog(m_store.window(), question, body);
    dialog->setConfirmText(tr("Install"));
    const AsyncGuard::Watch watch = m_guard.watch();
    const uint64_t generation = m_generation;
    dialog->onAccepted = [this, watch, generation] {
        if (!watch.alive() || generation != m_generation)
            return;
        OperationManager::Task task;
        task.name = m_name.empty() ? m_path : m_name;
        task.path = m_path;
        // One operation per file: the record the busy state follows.
        task.recordId = "file:" + m_path;
        switch (m_kind) {
        case Kind::Deb:
            task.kind = OperationManager::Kind::InstallLocalDeb;
            break;
        case Kind::FlatpakBundle:
            task.kind = OperationManager::Kind::InstallFlatpakBundle;
            break;
        case Kind::FlatpakRef:
            task.kind = OperationManager::Kind::InstallFlatpakRef;
            break;
        default:
            return;
        }
        m_store.operations().enqueue(std::move(task));
    };
    dialog->show();
}

void SideloadPage::paint(Painter& painter)
{
    painter.fillRect(localRect(), Theme::current().background);
}

} // namespace store
