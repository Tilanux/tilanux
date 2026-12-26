// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "FirstAccount.h"
#include "PasswordBuffer.h"
#include "base/I18n.h"
#include "tilanux/accounts/AccountValidation.h"
#include "tilanux/hostname/Hostname.h"
#include "ui/TextField.h"
#include "ui/Theme.h"

#include <algorithm>

using namespace tilanux::ui;
using tilanux::i18n::tr;
namespace accounts = tilanux::accounts;

namespace tilanux::setup {

static constexpr double kFieldHeight = 30;
static constexpr double kFieldGap = 10;
static constexpr double kProblemGap = 12;
static constexpr int kFieldCount = 5;

AccountPage::AccountPage(hostname::Hostname& hostname, FirstAccount& firstAccount)
    : m_hostname(hostname)
    , m_firstAccount(firstAccount)
{
    setThemeIcon("system-users");
    m_fullName = content()->addChild<TextField>();
    m_userName = content()->addChild<TextField>();
    m_password = content()->addChild<TextField>();
    m_verify = content()->addChild<TextField>();
    m_computerName = content()->addChild<TextField>();
    // Typed only into these fields: the password never reaches an input
    // method or the clipboard, and is never written or logged here.
    m_password->setEchoMode(TextField::EchoMode::Password);
    m_verify->setEchoMode(TextField::EchoMode::Password);
    m_userName->setMaximumLength(accounts::kMaximumUserNameLength);

    m_fullName->onTextChanged = [this] {
        if (!m_userNameEdited) {
            m_settingSuggestion = true;
            m_userName->setText(accounts::suggestedUserName(m_fullName->text()));
            m_settingSuggestion = false;
        }
        edited();
    };
    m_userName->onTextChanged = [this] {
        if (!m_settingSuggestion)
            m_userNameEdited = !m_userName->text().empty();
        if (!m_computerNameEdited) {
            m_settingSuggestion = true;
            m_computerName->setText(m_userName->text().empty()
                                            ? std::string()
                                            : accounts::suggestedHostName(m_userName->text()));
            m_settingSuggestion = false;
        }
        edited();
    };
    m_computerName->onTextChanged = [this] {
        if (!m_settingSuggestion)
            m_computerNameEdited = !m_computerName->text().empty();
        edited();
    };
    m_password->onTextChanged = [this] { edited(); };
    m_verify->onTextChanged = [this] { edited(); };

    m_problem = assistant::addLabel(content(), {}, 12);
    m_problem->setWrap(true);
    retranslate();
}

std::string AccountPage::fullName() const
{
    return m_fullName->text();
}

std::string AccountPage::userName() const
{
    return m_userName->text();
}

std::string AccountPage::computerName() const
{
    return m_computerName->text();
}

std::string AccountPage::problem() const
{
    // The account exists: its names are AccountsService's now, and a password
    // is only entered to change the one set.
    const bool exists = m_firstAccount.exists();
    if (!exists && m_fullName->text().empty())
        return tr("Enter your name.");
    switch (exists ? accounts::UserNameProblem::None : accounts::checkNewUserName(m_userName->text())) {
    case accounts::UserNameProblem::None:
        break;
    case accounts::UserNameProblem::Empty:
        return tr("Enter an account name.");
    case accounts::UserNameProblem::TooLong:
        return tr("The account name is too long.");
    case accounts::UserNameProblem::InvalidStart:
        return tr("The account name must start with a lower-case letter.");
    case accounts::UserNameProblem::InvalidCharacters:
        return tr("The account name may hold only lower-case letters, digits, “-” and “_”.");
    case accounts::UserNameProblem::Reserved:
        return tr("The system uses this account name. Choose another.");
    }
    const bool keepsPassword = exists && m_password->text().empty() && m_verify->text().empty();
    switch (keepsPassword ? accounts::PasswordProblem::None : accounts::checkNewPassword(m_password->text())) {
    case accounts::PasswordProblem::None:
        break;
    case accounts::PasswordProblem::Empty:
        return tr("Enter a password.");
    case accounts::PasswordProblem::NullCharacter:
    case accounts::PasswordProblem::OfflineInstallationSeparator:
        return tr("The password holds a character that cannot be used.");
    }
    if (m_verify->text() != m_password->text())
        return tr("The passwords do not match.");
    if (!accounts::isValidHostName(m_computerName->text()))
        return tr("The computer name may hold only letters, digits and inner hyphens.");
    return {};
}

void AccountPage::edited()
{
    // Feedback only once something was typed, so an empty form is not shown
    // as wrong.
    const bool started = !m_fullName->text().empty() || !m_userName->text().empty()
            || !m_password->text().empty();
    m_problem->setText(started ? problem() : std::string());
    requestLayout();
    if (onChanged)
        onChanged();
}

bool AccountPage::canContinue() const
{
    return problem().empty();
}

void AccountPage::apply(AppliedCallback done)
{
    if (const std::string reason = problem(); !reason.empty()) {
        done(reason);
        return;
    }
    // The one copy of the password made here goes into the wiping buffer,
    // and the copy is wiped as it goes.
    std::string typed = m_password->text();
    PasswordBuffer password = PasswordBuffer::take(typed);
    m_firstAccount.create(m_userName->text(), m_fullName->text(), std::move(password),
                          [weak = m_weak.getWeakPtr(), done = std::move(done)](const std::string& error) {
                              if (!weak)
                                  return;
                              weak->showAccount();
                              if (!error.empty()) {
                                  done(error);
                                  return;
                              }
                              // The account holds the password now; the
                              // fields no longer need it.
                              weak->m_password->setText({});
                              weak->m_verify->setText({});
                              weak->m_hostname.setStaticHostname(weak->m_computerName->text(), done);
                          });
}

void AccountPage::showAccount()
{
    const bool exists = m_firstAccount.exists();
    if (exists) {
        m_settingSuggestion = true;
        m_userNameEdited = true;
        if (const std::string fullName = m_firstAccount.fullName(); !fullName.empty())
            m_fullName->setText(fullName);
        m_userName->setText(m_firstAccount.userName());
        if (!m_computerNameEdited && !m_hostname.staticHostname().empty())
            m_computerName->setText(m_hostname.staticHostname());
        m_settingSuggestion = false;
    }
    m_fullName->setEnabled(!exists);
    m_userName->setEnabled(!exists);
    edited();
}

void AccountPage::retranslate()
{
    setTitle(tr("Create Your Account"));
    setSubtitle(tr("This account administers the computer. You sign in with its password."));
    m_fullName->setPlaceholder(tr("Full Name"));
    m_fullName->setAccessibleName(tr("Full Name"));
    m_userName->setPlaceholder(tr("Account Name"));
    m_userName->setAccessibleName(tr("Account Name"));
    m_password->setPlaceholder(tr("Password"));
    m_password->setAccessibleName(tr("Password"));
    m_verify->setPlaceholder(tr("Verify Password"));
    m_verify->setAccessibleName(tr("Verify Password"));
    m_computerName->setPlaceholder(tr("Computer Name"));
    m_computerName->setAccessibleName(tr("Computer Name"));
    edited();
}

void AccountPage::focusFirst()
{
    if (m_firstAccount.exists())
        m_password->setFocus(FocusReason::Keyboard);
    else
        m_fullName->setFocus(FocusReason::Keyboard);
}

double AccountPage::contentHeight(double width) const
{
    const double fields = kFieldCount * kFieldHeight + (kFieldCount - 1) * kFieldGap;
    const double problem = m_problem->text().empty() ? 0 : kProblemGap + m_problem->heightForWidth(width);
    return fields + problem;
}

void AccountPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    double y = 0;
    for (TextField* field : {m_fullName, m_userName, m_password, m_verify, m_computerName}) {
        field->setGeometry({0, y, bounds.width, kFieldHeight});
        y += kFieldHeight + kFieldGap;
    }
    y += kProblemGap - kFieldGap;
    m_problem->setColor(Theme::current().disabledText);
    m_problem->setGeometry({0, y, bounds.width, std::max(0.0, bounds.height - y)});
}

} // namespace tilanux::setup
