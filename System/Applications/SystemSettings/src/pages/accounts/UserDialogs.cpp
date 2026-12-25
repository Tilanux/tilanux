// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "pages/accounts/UserDialogs.h"

#include <optional>

#include "base/I18n.h"
#include "tilanux/accounts/AccountPicture.h"
#include "tilanux/accounts/AccountValidation.h"
#include "tilanux/accounts/AccountsManager.h"
#include "tilanux/accounts/PasswordHash.h"
#include "ui/DialogWindow.h"
#include "ui/CellLayout.h"
#include "ui/TextField.h"
#include "ui/Theme.h"
#include "widgets/Card.h"
#include "widgets/ListRow.h"
#include "widgets/Metrics.h"
#include "widgets/RowComboBox.h"
#include "widgets/Sections.h"

using namespace tilanux;
using namespace tilanux::ui;
using tilanux::i18n::format;
using tilanux::i18n::tr;

namespace settings {

static constexpr double kWidth = 400;
static constexpr double kFieldWidth = 200;

static TextField* addField(Card* card, const std::string& label, bool password)
{
    TextField* field = card->addChild<TextFieldRow>(label, kFieldWidth)->field();
    field->setPlaceholder(tr("Required"));
    if (password)
        field->setEchoMode(TextField::EchoMode::Password);
    return field;
}

// Why the dialog stays open, under its card; hidden until there is a reason.
static Footnote* addError(ColumnLayout* content)
{
    Footnote* error = content->addChild<Footnote>();
    error->setColor(accent::red);
    error->setVisible(false);
    return error;
}

ChangePasswordDialog::ChangePasswordDialog(SettingsWindow& parent, const std::string& userName,
                                           std::unique_ptr<PasswordChanger> changer)
    : FormDialog(parent, tr("Change password"), kWidth)
    , m_changer(std::move(changer))
{
    m_form = content()->addChild<Card>(Card::Style::List);
    m_form->addChild<InfoRow>(tr("User name"), userName);
    if (m_changer) {
        m_current = addField(m_form, tr("Current password"), true);
        m_current->setName("password:current");
        m_password = addField(m_form, tr("New password"), true);
    } else {
        m_password = addField(m_form, tr("Password"), true);
    }
    m_password->setName("password:new");
    m_verify = addField(m_form, tr("Verify password"), true);
    m_verify->setName("password:verify");

    if (m_changer) {
        m_error = addError(content());
        m_error->setName("password:error");
        m_changer->onFinished = [this](PasswordChanger::Result result, const std::string& message) {
            switch (result) {
            case PasswordChanger::Result::Changed:
                close();
                return;
            case PasswordChanger::Result::WrongPassword:
                m_current->setText({});
                m_current->setFocus();
                showError(tr("The current password is incorrect"));
                break;
            case PasswordChanger::Result::Rejected:
                m_password->setText({});
                m_verify->setText({});
                m_password->setFocus();
                showError(message.empty() ? tr("The new password was not accepted") : message);
                break;
            case PasswordChanger::Result::Failed:
                showError(message.empty() ? tr("The password could not be changed") : message);
                break;
            case PasswordChanger::Result::TimedOut:
                showError(tr("The password change did not finish in time"));
                break;
            }
            update();
        };
    }

    RowLayout* buttons = addButtonRow();
    m_cancel = buttons->addChild<DialogButton>(tr("Cancel"));
    m_cancel->setName("password:cancel");
    m_cancel->onClicked = [this] { requestClose(); };
    m_change = buttons->addChild<DialogButton>(tr("Change password"), true);
    m_change->setName("password:change");
    m_change->onClicked = [this] { change(); };

    for (TextField* field : {m_current, m_password, m_verify}) {
        if (field)
            field->onTextChanged = [this] { update(); };
    }
    canClose = [this] { return !m_changer || !m_changer->isRunning(); };
    onShown = [this] { (m_current ? m_current : m_password)->setFocus(); };
    update();
}

ChangePasswordDialog::~ChangePasswordDialog() = default;

void ChangePasswordDialog::update()
{
    const bool waiting = m_changer && m_changer->isRunning();
    m_form->setEnabled(!waiting);
    m_cancel->setEnabled(!waiting);
    m_change->setEnabled(!waiting && !m_password->text().empty() && m_password->text() == m_verify->text());
}

void ChangePasswordDialog::change()
{
    if (!m_changer) {
        const std::string password = m_password->text();
        if (onPasswordSubmitted)
            onPasswordSubmitted(password);
        close();
        return;
    }

    showError({});
    if (!m_changer->start(m_current->text(), m_password->text()))
        showError(tr("The password could not be changed"));
    update();
}

void ChangePasswordDialog::showError(const std::string& error)
{
    m_error->setText(error);
    m_error->setVisible(!error.empty());
}

AddUserDialog::AddUserDialog(SettingsWindow& parent, accounts::AccountsManager& manager)
    : FormDialog(parent, tr("Add new user"), kWidth)
    , m_manager(manager)
{
    m_form = content()->addChild<Card>(Card::Style::List);
    m_name = addField(m_form, tr("User name"), false);
    m_name->setName("adduser:name");
    m_name->setMaximumLength(accounts::kMaximumUserNameLength);
    m_password = addField(m_form, tr("Password"), true);
    m_password->setName("adduser:password");
    m_verify = addField(m_form, tr("Verify password"), true);
    m_verify->setName("adduser:verify");
    ListRow* type = m_form->addChild<ListRow>(tr("Account type"));
    type->setInteractive(false);
    m_type = type->addContent<RowComboBox>(std::vector<std::string>{tr("Standard"), tr("Administrator")});
    m_type->setCurrentIndex(0);

    m_error = addError(content());
    m_error->setName("adduser:error");

    RowLayout* buttons = addButtonRow();
    m_cancel = buttons->addChild<DialogButton>(tr("Cancel"));
    m_cancel->setName("adduser:cancel");
    m_cancel->onClicked = [this] { requestClose(); };
    m_add = buttons->addChild<DialogButton>(tr("Add"), true);
    m_add->setName("adduser:add");
    m_add->onClicked = [this] { add(); };

    for (TextField* field : {m_name, m_password, m_verify}) {
        field->onTextChanged = [this] {
            m_serviceError.clear();
            update();
        };
    }
    canClose = [this] { return !m_waiting; };
    onShown = [this] { m_name->setFocus(); };
    update();
}

// The shared account validation's finding, for the field it is about; empty
// while the fields are valid or not filled in yet. AccountsService still
// decides on duplicates and authorization when the account is added.
static std::string creationProblem(const std::string& name, accounts::UserNameProblem nameProblem,
                                   accounts::PasswordProblem passwordProblem)
{
    switch (nameProblem) {
    case accounts::UserNameProblem::None:
    case accounts::UserNameProblem::Empty:
        break;
    case accounts::UserNameProblem::TooLong:
    case accounts::UserNameProblem::InvalidStart:
    case accounts::UserNameProblem::InvalidCharacters:
        return tr("A user name starts with a lower-case letter and uses only a–z, 0–9, “-” and “_”.");
    case accounts::UserNameProblem::Reserved:
        return format(tr("“{name}” is taken by the system. Choose another user name."), {{"name", name}});
    }
    if (passwordProblem == accounts::PasswordProblem::NullCharacter)
        return tr("Passwords cannot contain null characters.");
    return {};
}

void AddUserDialog::update()
{
    const accounts::UserNameProblem nameProblem = accounts::checkNewUserName(m_name->text());
    const accounts::PasswordProblem passwordProblem = accounts::checkNewPassword(m_password->text());
    const std::string problem = creationProblem(m_name->text(), nameProblem, passwordProblem);
    const std::string& message = problem.empty() ? m_serviceError : problem;
    m_error->setText(message);
    m_error->setVisible(!message.empty());

    m_form->setEnabled(!m_waiting);
    m_cancel->setEnabled(!m_waiting);
    m_add->setEnabled(!m_waiting && nameProblem == accounts::UserNameProblem::None
                      && passwordProblem == accounts::PasswordProblem::None && m_password->text() == m_verify->text());
}

void AddUserDialog::setWaiting(bool waiting)
{
    m_waiting = waiting;
    update();
}

void AddUserDialog::add()
{
    // Enabled only while the shared validation accepts the fields.
    if (!m_add->isEnabled())
        return;
    m_serviceError.clear();
    // Hash before creating the account, so a crypt failure never leaves an
    // account the service made without a password it can use.
    const std::optional<std::string> hashed = accounts::cryptPassword(m_password->text());
    if (!hashed) {
        m_serviceError = tr("The password could not be processed. Try again.");
        update();
        return;
    }
    setWaiting(true);
    m_manager.createUser(m_name->text(), {},
                         m_type->currentIndex() == 1 ? accounts::UserAccount::Administrator
                                                     : accounts::UserAccount::Standard,
                         [this, hashed = *hashed](const accounts::AccountsManager::AccountPtr& account,
                                                  const std::string& error) {
                             if (!account)
                                 m_serviceError = error;
                             setWaiting(false);
                             if (!account)
                                 return;
                             account->setPasswordMode(accounts::UserAccount::RegularPassword);
                             account->setIconFileName(accounts::randomPresetPicture());
                             account->setPassword(hashed);
                             close();
                         });
}

} // namespace settings
