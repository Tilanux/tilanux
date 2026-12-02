// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <memory>
#include <string>

#include "pages/accounts/passwordchanger.h"
#include "widgets/formdialog.h"

namespace titanium::accounts {
class AccountsManager;
}

namespace titanium::ui {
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
    titanium::ui::TextField* m_current = nullptr;
    titanium::ui::TextField* m_password;
    titanium::ui::TextField* m_verify;
    Footnote* m_error = nullptr;
    titanium::ui::DialogButton* m_cancel;
    titanium::ui::DialogButton* m_change;
};

// A new account: its name, password and type. Stays open, and refuses to
// close, until the service has answered.
class AddUserDialog : public FormDialog
{
public:
    AddUserDialog(SettingsWindow& parent, titanium::accounts::AccountsManager& manager);

private:
    void update();
    void add();
    void setWaiting(bool waiting);

    titanium::accounts::AccountsManager& m_manager;
    Card* m_form;
    titanium::ui::TextField* m_name;
    titanium::ui::TextField* m_password;
    titanium::ui::TextField* m_verify;
    RowComboBox* m_type;
    Footnote* m_error;
    titanium::ui::DialogButton* m_cancel;
    titanium::ui::DialogButton* m_add;
    bool m_waiting = false;
};

} // namespace settings
