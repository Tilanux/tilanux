// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallerWindow.h"
#include "pages/Pages.h"

#include "base/I18n.h"
#include "ui/Application.h"
#include "ui/DialogWindow.h"
#include "ui/Menu.h"
#include "ui/TextField.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;
namespace dbus = tilanux::base::dbus;

void InstallerWindow::confirm(std::string title, std::string action, std::function<void()> accepted)
{
    if (m_alert && m_alert->window())
        return;
    m_alert = std::make_unique<AlertDialog>(&m_window, std::move(title));
    m_alert->setConfirmText(std::move(action));
    m_alert->onAccepted = std::move(accepted);
    m_alert->show();
}

void InstallerWindow::requestQuit()
{
    if (m_client.isRunning() || m_workflow.step() == Step::Progress || m_switching)
        return;
    if (m_initial)
        confirm(tr("Quit Installer and try Tilanux?"), tr("Try Tilanux"), [this] { tryDesktop(); });
    else
        Application::instance()->quit();
}

void InstallerWindow::returnToUtilities()
{
    if (m_client.isRunning() || m_switching || m_workflow.step() == Step::Progress || m_workflow.step() == Step::Utilities)
        return;
    if (m_workflow.step() == Step::Language)
        go(Step::Utilities);
    else
        confirm(tr("Leave installation and return to Utilities?"), tr("Return to Utilities"),
                [this] {
                    if (!m_client.isRunning() && m_workflow.step() != Step::Progress && !m_switching) {
                        m_account->clearPasswords();
                        go(Step::Utilities);
                    }
                });
}

void InstallerWindow::tryDesktop()
{
    if (m_client.isRunning() || m_switching || m_workflow.step() == Step::Progress)
        return;
    if (!m_initial) {
        Application::instance()->quit();
        return;
    }
    m_switching = true;
    m_window.contentView()->setEnabled(false);
    const auto complete = [this](const dbus::Reply& reply) {
        if (reply.value<bool>().value_or(false)) {
            Application::instance()->quit();
            return;
        }
        m_switching = false;
        m_window.contentView()->setEnabled(true);
        focusPage();
        confirm(tr("The live desktop could not start."), tr("Retry"), [this] { tryDesktop(); });
    };
    dbus::Proxy shell(Application::instance()->sessionBus(), "org.tilanux.LiveShell", "/LiveShell",
                      "org.tilanux.LiveShell");
    m_handoff = shell.callAsync("tryDesktop", complete);
    if (m_handoff.isNull())
        complete({});
}

void InstallerWindow::buildMenu()
{
    m_window.setMainMenu(nullptr);
    m_mainMenu = std::make_unique<Menu>();
    Menu* app = m_mainMenu->addSubmenu(tr("Tilanux Installer"));
    app->setRole(MenuRole::Application);
    app->addItem(tr("About Tilanux Installer"), [this] {
        if (m_alert && m_alert->window())
            return;
        m_alert = std::make_unique<AlertDialog>(&m_window, tr("Tilanux Installer"),
            tr("Install Tilanux on this computer."), AlertDialog::Purpose::Information);
        m_alert->setCancelVisible(false);
        m_alert->setConfirmText(tr("OK"));
        m_alert->show();
    });
    app->addSeparator();
    const auto utilities = app->addItem(tr("Return to Utilities"), [this] { returnToUtilities(); });
    app->addSeparator();
    const auto quit = app->addItem(tr("Quit Installer"), [this] { requestQuit(); });
    app->bindCommand(quit, 'q', ControlModifier);
    app->onAboutToShow = [this, app, utilities, quit] {
        const bool available = !m_switching && !m_client.isRunning() && m_workflow.step() != Step::Progress;
        app->setItemEnabled(utilities, available && m_workflow.step() != Step::Utilities);
        app->setItemEnabled(quit, available);
    };

    Menu* edit = m_mainMenu->addSubmenu(tr("Edit"));
    const auto focused = [this]() -> TextField* {
        auto* field = dynamic_cast<TextField*>(m_window.focusView());
        for (auto* view = static_cast<View*>(field); view; view = view->parent()) {
            if (!view->isVisible() || !view->isEnabled())
                return nullptr;
        }
        return field;
    };
    const auto command = [edit, focused](std::string text, char key, void (TextField::*action)(), bool shift = false) {
        auto index = edit->addItem(std::move(text), [focused, action] {
            if (auto* field = focused())
                (field->*action)();
        });
        edit->setItemKeyEquivalent(index, std::string(1, key), shift ? ControlModifier | ShiftModifier : ControlModifier);
        return index;
    };
    const auto undo = command(tr("Undo"), 'z', &TextField::undo);
    const auto redo = command(tr("Redo"), 'z', &TextField::redo, true);
    edit->addSeparator();
    const auto cut = command(tr("Cut"), 'x', &TextField::cut);
    const auto copy = command(tr("Copy"), 'c', &TextField::copy);
    const auto paste = command(tr("Paste"), 'v', &TextField::paste);
    const auto all = command(tr("Select All"), 'a', &TextField::selectAll);
    edit->onAboutToShow = [=] {
        auto* field = focused();
        edit->setItemEnabled(undo, field && field->canUndo());
        edit->setItemEnabled(redo, field && field->canRedo());
        edit->setItemEnabled(cut, field && field->canCopy() && !field->isReadOnly());
        edit->setItemEnabled(copy, field && field->canCopy());
        edit->setItemEnabled(paste, field && field->canPaste());
        edit->setItemEnabled(all, field && !field->text().empty());
    };
    m_window.setMainMenu(m_mainMenu.get());
}
