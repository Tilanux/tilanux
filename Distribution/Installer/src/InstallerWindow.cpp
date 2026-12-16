// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallerWindow.h"
#include "Components.h"
#include "Languages.h"

#include "base/EventLoop.h"
#include "base/I18n.h"
#include "ui/Application.h"
#include "ui/ColorProvider.h"
#include "ui/DialogWindow.h"
#include "ui/ScrollView.h"
#include "ui/TextField.h"
#include "ui/Theme.h"

#include <algorithm>

using namespace tilanux;
using namespace tilanux::ui;
using namespace installer;
using tilanux::i18n::tr;

class InstallerWindow::Page final : public View
{
public:
    Page(const std::string& title, const std::string& detail)
    {
        if (title == tr("Tilanux Recovery"))
            addChild<Picture>(wordmarkPath());
        auto* heading = addLabel(this, title, 24, 600);
        heading->setWrap(true);
        auto* text = addLabel(this, detail, 14);
        text->setWrap(true);
        text->setWrapAnywhere(true);
    }

    DialogButton* action(const std::string& title, std::function<void()> callback, bool primary = false)
    {
        auto* button = addChild<DialogButton>(title, primary);
        // Replacing the page from a button must wait for input dispatch to unwind.
        button->onClicked = [alive = std::weak_ptr<bool>(m_alive), callback = std::move(callback)] {
            base::EventLoop::current()->post([alive, callback] {
                if (alive.lock())
                    callback();
            });
        };
        return button;
    }

    double heightForWidth(double width) const override
    {
        double height = 36;
        for (const auto& child : children())
            height += rowHeight(*child, width) + 10;
        return height;
    }

private:
    static double rowHeight(const View& view, double width)
    {
        return std::max(34.0, view.heightForWidth(std::max(1.0, width - 64)));
    }

    void layout() override
    {
        double y = 22;
        for (const auto& child : children()) {
            const double height = rowHeight(*child, geometry().width);
            child->setGeometry({32, y, std::max(1.0, geometry().width - 64), height});
            y += height + 10;
        }
    }

    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

InstallerWindow::InstallerWindow(Backend& backend)
    : m_backend(backend)
{
    m_window.setBackgroundColor(ColorId::SecondBackground);
    m_window.onCloseRequested = [this] { render(); };
    m_screens = Application::instance()->screensChanged.connect([this] { fit(); });
    fit();
    backend.changed = [this] { render(); };
    backend.failed = [this](std::string reason) { error(std::move(reason)); };
    render();
}

InstallerWindow::~InstallerWindow()
{
    m_backend.failed = {};
    m_backend.changed = {};
}

bool InstallerWindow::publishPreferences(base::dbus::Connection* bus)
{
    // Only the read-only properties followed by TilanuxUI exist on this
    // private bus. Recovery preferences expire with the service session.
    m_appearance = std::make_unique<base::dbus::Object>(bus, "/org/tilanux/Services/Appearance",
                                                        "org.tilanux.Services.Appearance");
    m_appearance->addProperty("isDarkMode", [this] { return m_dark; });
    m_appearance->addSignal("darkModeChanged", "b");
    m_locale = std::make_unique<base::dbus::Object>(bus, "/org/tilanux/Services/Language",
                                                   "org.tilanux.Services.Language");
    m_locale->addProperty("environment", [this] { return m_language; });
    m_locale->addSignal("languageChanged", "");
    return m_appearance->publish() && m_locale->publish() && bus->requestName("org.tilanux.Services");
}

void InstallerWindow::fit()
{
    const auto screens = Application::instance()->screens();
    const auto area = screens.empty() ? RectF{0, 0, 800, 600} : screens.front().workArea;
    m_window.resize({std::clamp(area.width - 64, 280.0, 600.0), std::clamp(area.height - 76, 200.0, 522.0)});
}

InstallerWindow::Page* InstallerWindow::page(const std::string& title, const std::string& detail)
{
    m_window.setTitle(tr("Tilanux Recovery"));
    auto body = std::make_unique<ScrollView>();
    auto* content = body->setContent<Page>(title, detail);
    m_window.setContentView(std::move(body));
    return content;
}

void InstallerWindow::render()
{
    const auto stage = m_backend.stage;
    const auto detail = m_backend.release + "\n" + m_backend.message;
    if (stage == Stage::Idle) {
        auto* home = page(tr("Tilanux Recovery"), detail);
        home->action(tr("Install or reinstall offline"), [this] { m_backend.begin(Source::Offline); }, true);
        home->action(tr("Download and install"), [this] { m_backend.begin(Source::Network); });
        home->action(tr("Startup Disk"), [this] { startup(); });
        home->action(tr("Disk Utility"), [this] { diskUtility(); });
        home->action(tr("Recovery Log"), [this] { diagnostics(); });
        home->action(tr("Language"), [this] { languages(); });
        home->action(m_dark ? tr("Light appearance") : tr("Dark appearance"), [this] {
            m_dark = !m_dark;
            Theme::setApplicationDarkMode(m_dark);
            if (!m_appearance->emitSignal("darkModeChanged", m_dark))
                error(tr("Could not update the appearance."));
            else
                render();
        });
        return;
    }
    if (stage == Stage::Complete || stage == Stage::Failed) {
        auto* result = page(stage == Stage::Complete ? tr("Operation complete") : tr("Operation stopped"), detail);
        if (stage == Stage::Complete)
            result->action(tr("Restart…"), [this] { power(true); }, true);
        result->action(tr("Return to Recovery"), [this] { m_backend.cancel(); });
        return;
    }
    const bool writing = stage == Stage::Prepare || stage == Stage::Deploy || stage == Stage::Verify;
    auto* work = page(stage == Stage::Select ? tr("Choose a destination")
                      : stage == Stage::Review ? tr("Confirm the operation")
                      : writing ? tr("Installing Tilanux") : tr("Checking installation sources"), detail);
    if (stage == Stage::Select) {
        for (uint32_t i = 0; i < m_backend.choices.size(); ++i)
            work->action(m_backend.choices[i], [this, i] { m_backend.select(i); });
    } else if (stage == Stage::Review) {
        TextField* user = nullptr;
        TextField* password = nullptr;
        if (m_backend.administrator) {
            user = work->addChild<TextField>();
            user->setAccessibleName(tr("Installed administrator"));
            user->setPlaceholder(tr("Installed administrator"));
            password = work->addChild<TextField>();
            password->setEchoMode(TextField::EchoMode::Password);
            password->setAccessibleName(tr("Password"));
            password->setPlaceholder(tr("Password"));
        }
        auto* consent = work->addChild<TextField>();
        consent->setAccessibleName(tr("Confirmation"));
        consent->setPlaceholder(m_backend.challenge);
        auto* confirm = work->action(tr("Confirm and continue"), [this, consent, user, password] {
            if (password) {
                m_backend.confirm(consent->text(), user->text(), password->text());
            } else {
                m_backend.confirm(consent->text(), {}, {});
            }
        });
        confirm->setDestructive(true);
        confirm->setEnabled(false);
        consent->onTextChanged = [this, consent, confirm] {
            confirm->setEnabled(!m_backend.challenge.empty() && consent->text() == m_backend.challenge);
        };
    }
    if (!writing)
        work->action(tr("Cancel"), [this] { m_backend.cancel(); });
    else
        addLabel(work, tr("Cancellation is unavailable while writing. Keep the power connected."))->setWrap(true);
}

void InstallerWindow::activate()
{
    m_window.show();
    m_window.activate();
}

void InstallerWindow::error(std::string reason)
{
    auto* failure = page(tr("Recovery needs attention"), reason);
    failure->action(tr("Check status"), [this] { m_backend.refresh(); });
    activate();
}

void InstallerWindow::languages()
{
    auto* list = page(tr("Language"), tr("Use this language in Recovery."));
    for (const auto& language : installerLanguages()) {
        list->action(language.name, [this, locale = language.locale] {
            m_language = {{"LANG", locale}, {"LC_MESSAGES", locale}};
            Application::instance()->setLanguageEnvironment(m_language);
            if (!m_locale->emitSignal("languageChanged"))
                error(tr("Could not update the language."));
            else
                render();
        });
    }
}

void InstallerWindow::launch(base::Process& process, const std::string& program,
                             const std::vector<std::string>& arguments)
{
    if (process.isRunning()) {
        error(tr("This utility is already open."));
        return;
    }
    process.setOutputForwarded(true);
    process.onFinished = [this](int code, bool crashed) {
        if (code || crashed)
            error(tr("The utility stopped unexpectedly."));
        else
            activate();
    };
    if (!process.start(program, arguments))
        error(tr("Could not start the utility."));
}

void InstallerWindow::diskUtility()
{
    launch(m_disk, "/usr/bin/tilanux-disk-utility");
}

void InstallerWindow::network()
{
    launch(m_network, "/usr/bin/tilanux-terminal", {"-e", "/usr/bin/nmtui"});
}

void InstallerWindow::terminal()
{
    auto* prompt = page(tr("Open Terminal?"), tr("This diagnostic shell runs without administrator privileges. "
                                               "It cannot unlock user data or authorize an installation."));
    prompt->action(tr("Open Terminal"), [this] {
        render();
        launch(m_terminal, "/usr/bin/tilanux-terminal", {"-e", "/bin/bash", "--noprofile", "--norc"});
    });
    prompt->action(tr("Cancel"), [this] { render(); });
    activate();
}

void InstallerWindow::startup()
{
    activate();
    m_backend.begin(Source::Startup);
}

void InstallerWindow::diagnostics()
{
    auto* log = page(tr("Recovery Log"), m_backend.release + "\n" + m_backend.message);
    if (m_backend.stage == Stage::Idle)
        log->action(tr("Export to removable storage…"), [this] { m_backend.begin(Source::Export); });
    log->action(tr("Return"), [this] { render(); });
    activate();
}

void InstallerWindow::power(bool restart)
{
    const auto stage = m_backend.stage;
    const bool busy = stage != Stage::Idle && stage != Stage::Complete && stage != Stage::Failed;
    const bool open = m_terminal.isRunning() || m_disk.isRunning() || m_network.isRunning();
    auto* prompt = page(restart ? tr("Restart?") : tr("Shut Down?"),
                        busy ? tr("Finish or safely cancel the current operation first.")
                        : open ? tr("Close all utilities first.") : tr("Any unsaved diagnostics will be lost."));
    prompt->action(tr("Cancel"), [this] { render(); });
    if (!busy && !open)
        prompt->action(restart ? tr("Restart") : tr("Shut Down"), [this, restart] { m_backend.power(restart); });
    activate();
}
