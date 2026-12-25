// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallerWindow.h"
#include "pages/Pages.h"

#include "base/I18n.h"
#include "ui/DialogWindow.h"
#include "ui/Menu.h"
#include "ui/TextField.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;

void InstallerWindow::confirm(std::string title, std::string action, std::function<void()> accepted)
{
    if (m_alert && m_alert->window())
        return;
    m_alert = std::make_unique<AlertDialog>(&m_window, std::move(title));
    m_alert->setConfirmText(std::move(action));
    m_alert->onAccepted = std::move(accepted);
    m_alert->show();
}

bool InstallerWindow::busy() const
{
    return m_client.isRunning() || m_client.uncertain() || m_switching || m_workflow.step() == Step::Progress;
}

void InstallerWindow::requestQuit()
{
    if (busy())
        return;
    // The installer is the whole installation session; there is nowhere to
    // hand off to. From a configured step, go back to the chooser; otherwise
    // closing does nothing.
    if (InstallationWorkflow::configures(m_workflow.step()))
        returnToUtilities();
}

void InstallerWindow::returnToUtilities()
{
    if (busy() || m_workflow.step() == Step::Utilities)
        return;
    if (m_workflow.step() == Step::Language)
        go(Step::Utilities);
    else
        confirm(tr("Leave installation and return to Utilities?"), tr("Return to Utilities"),
                [this] {
                    if (!busy()) {
                        m_account->clearPasswords();
                        go(Step::Utilities);
                    }
                });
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
    // No quit command: the installer is the whole installation session.
    const auto utilities = app->addItem(tr("Return to Utilities"), [this] { returnToUtilities(); });
    app->onAboutToShow = [this, app, utilities] {
        app->setItemEnabled(utilities, !busy() && m_workflow.step() != Step::Utilities);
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
