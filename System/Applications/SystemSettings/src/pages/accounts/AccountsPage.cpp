// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <algorithm>
#include <memory>
#include <optional>
#include <unistd.h>

#include "tilanux/accounts/AccountsManager.h"
#include "tilanux/accounts/PasswordHash.h"
#include "base/EventLoop.h"
#include "base/I18n.h"
#include "pages/accounts/AccountOrder.h"
#include "pages/accounts/PasswordChanger.h"
#include "pages/accounts/PictureDialog.h"
#include "pages/accounts/UserDetailsDialog.h"
#include "pages/accounts/UserRow.h"
#include "pages/accounts/UserDialogs.h"
#include "ui/DialogWindow.h"
#include "ui/CellLayout.h"
#include "widgets/Card.h"
#include "widgets/Metrics.h"
#include "ui/Button.h"
#include "window/Page.h"
#include "window/PageList.h"
#include "window/SettingsWindow.h"

using namespace tilanux;
using namespace tilanux::ui;
using tilanux::i18n::format;
using tilanux::i18n::tr;

namespace settings {

namespace {

class AccountsPage : public Page
{
public:
    explicit AccountsPage(SettingsWindow& window)
        : Page(window, tr("Users"))
    {
        m_users = content()->addChild<Card>(Card::Style::List);
        m_users->setLayoutHints({.fillWidth = true});
        tilanux::ui::Button* add = content()->addChild<tilanux::ui::Button>(tr("Add user"), tilanux::ui::Button::Style::Form);
        add->onClicked = [this] {
            m_addUser = std::make_unique<AddUserDialog>(settingsWindow(), m_manager);
            m_addUser->onClosed = [this] { dispose(m_addUser); };
            m_addUser->show();
        };

        m_accountsChanged = m_manager.accountsChanged.connect([this] { updateUsers(); });
        updateUsers();
    }

private:
    // Lets a dialog finish the event that closed it before it goes.
    template<typename T>
    static void dispose(std::unique_ptr<T>& dialog)
    {
        std::shared_ptr<T> closing(dialog.release());
        base::EventLoop::current()->post([closing] {});
    }

    void updateUsers()
    {
        // Rows that are still there are kept; the one logged in goes first.
        std::vector<std::unique_ptr<View>> previous;
        while (!m_users->children().empty())
            previous.push_back(m_users->takeChild(m_users->children().front().get()));
        const auto accounts = loggedInFirst(m_manager.accounts(), int64_t(getuid()));
        for (const auto& account : accounts) {
            std::unique_ptr<View> row;
            for (auto& view : previous) {
                if (view && static_cast<UserRow*>(view.get())->account() == account) {
                    row = std::move(view);
                    break;
                }
            }
            if (!row)
                row = makeRow(account);
            m_users->addChild(std::move(row));
        }
        m_users->setVisible(!accounts.empty());
        // The details of an account that is gone close with it.
        if (m_details && std::find(accounts.begin(), accounts.end(), m_details->account()) == accounts.end())
            m_details->close();
    }

    std::unique_ptr<View> makeRow(const accounts::AccountsManager::AccountPtr& account)
    {
        auto row = std::make_unique<UserRow>(account, int64_t(getuid()));
        row->onPictureClicked = [this, account] {
            m_picture = std::make_unique<PictureDialog>(settingsWindow(), account);
            m_picture->onPicked = [this, account](const std::string& path) {
                // Shown from the file picked while the service copies it.
                for (const auto& child : m_users->children()) {
                    auto* row = static_cast<UserRow*>(child.get());
                    if (row->account() == account)
                        row->showPicture(path);
                }
            };
            m_picture->onClosed = [this] { dispose(m_picture); };
            m_picture->show();
        };
        row->onInfo = [this, account] {
            m_details = std::make_unique<UserDetailsDialog>(settingsWindow(), account, int64_t(getuid()));
            m_details->onChangePassword = [this, account] { changePassword(account); };
            m_details->onDelete = [this, account] { deleteUser(account); };
            m_details->onClosed = [this] { dispose(m_details); };
            m_details->show();
        };
        return row;
    }

    void changePassword(const accounts::AccountsManager::AccountPtr& account)
    {
        // The user's own goes through PAM, which asks for the current
        // password and updates the login keyring with it.
        const bool own = account->userId() == int64_t(getuid());
        m_changePassword = std::make_unique<ChangePasswordDialog>(
                settingsWindow(), account->userName(), own ? std::make_unique<PasswordChanger>() : nullptr);
        m_changePassword->onPasswordSubmitted = [account](const std::string& password) {
            // Only set it when hashing succeeds, never a broken hash.
            if (const std::optional<std::string> hashed = accounts::cryptPassword(password))
                account->setPassword(*hashed);
        };
        m_changePassword->onClosed = [this] { dispose(m_changePassword); };
        m_changePassword->show();
    }

    void deleteUser(const accounts::AccountsManager::AccountPtr& account)
    {
        const int64_t uid = account->userId();
        if (uid == int64_t(getuid()))
            return;
        m_confirm = std::make_unique<AlertDialog>(
                &settingsWindow().window(), tr("Delete this user"),
                format(tr("Delete user “{name}”? Their home directory and its contents will be permanently deleted. "
                          "This cannot be undone."),
                       {{"name", account->userName()}}));
        m_confirm->setCancelText(tr("Cancel"));
        m_confirm->setConfirmText(tr("Delete"));
        m_confirm->setDestructive(true);
        m_confirm->onAccepted = [this, uid] { m_manager.deleteUser(uid, true); };
        m_confirm->show();
    }

    accounts::AccountsManager m_manager;
    base::Subscription m_accountsChanged;
    Card* m_users;
    std::unique_ptr<UserDetailsDialog> m_details;
    std::unique_ptr<AddUserDialog> m_addUser;
    std::unique_ptr<ChangePasswordDialog> m_changePassword;
    std::unique_ptr<PictureDialog> m_picture;
    std::unique_ptr<AlertDialog> m_confirm;
};

} // namespace

static const PageRegistration registration("accounts", [](SettingsWindow& window) -> std::unique_ptr<Page> {
    return std::make_unique<AccountsPage>(window);
});

} // namespace settings
