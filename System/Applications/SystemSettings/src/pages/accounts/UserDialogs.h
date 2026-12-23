// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <memory>
#include <string>

#include "pages/accounts/PasswordChanger.h"
#include "widgets/FormDialog.h"

namespace tilanux::accounts {
class AccountsManager;
}

namespace tilanux::ui {
class DialogButton;
class TextField;
}

namespace settings {

class Card;
class Footnote;
class RowComboBox;

// A new password for an account, typed twice. With a changer it is the
// user's own: the current password is asked too, and the dialog stays open
// until the change is made, saying why it was not.
class ChangePasswordDialog : public FormDialog
{
public:
    ChangePasswordDialog(SettingsWindow& parent, const std::string& userName,
                         std::unique_ptr<PasswordChanger> changer = nullptr);
    ~ChangePasswordDialog() override;

    // Without a changer: the password as typed; the caller hashes it.
    std::function<void(const std::string& password)> onPasswordSubmitted;

private:
    void update();
    void change();
    void showError(const std::string& error);

    std::unique_ptr<PasswordChanger> m_changer;
    Card* m_form;
    tilanux::ui::TextField* m_current = nullptr;
    tilanux::ui::TextField* m_password;
    tilanux::ui::TextField* m_verify;
    Footnote* m_error = nullptr;
    tilanux::ui::DialogButton* m_cancel;
    tilanux::ui::DialogButton* m_change;
};

// A new account: its name, password and type. Stays open, and refuses to
// close, until the service has answered.
class AddUserDialog : public FormDialog
{
public:
    AddUserDialog(SettingsWindow& parent, tilanux::accounts::AccountsManager& manager);

private:
    void update();
    void add();
    void setWaiting(bool waiting);

    tilanux::accounts::AccountsManager& m_manager;
    Card* m_form;
    tilanux::ui::TextField* m_name;
    tilanux::ui::TextField* m_password;
    tilanux::ui::TextField* m_verify;
    RowComboBox* m_type;
    Footnote* m_error;
    tilanux::ui::DialogButton* m_cancel;
    tilanux::ui::DialogButton* m_add;
    // The service's answer to the last Add, until the fields change.
    std::string m_serviceError;
    bool m_waiting = false;
};

} // namespace settings
