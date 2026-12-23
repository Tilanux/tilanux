// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "base/Strings.h"
#include "tilanux/accounts/AccountValidation.h"
#include "ui/CellLayout.h"
#include "ui/ColorProvider.h"
#include "ui/DropDownPopup.h"
#include "ui/Icon.h"
#include "ui/Keys.h"
#include "ui/Painter.h"
#include "ui/TextField.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <random>

using namespace tilanux::ui;
using tilanux::i18n::format;
using tilanux::i18n::tr;
namespace strings = tilanux::base::strings;

static constexpr double kFieldHeight = 36;
static constexpr double kFormRowHeight = 44;
static constexpr double kFormCaptionGap = 24;
// The line between the two password fields: to the fields beside it, and
// to the row's edges.
static constexpr double kFormDividerGap = 12;
static constexpr double kFormDividerInset = 12;
static constexpr double kMessageGap = 10;
static constexpr double kPickerInset = 14;
static constexpr double kPickerPicture = 44;
static constexpr double kPickerSpacing = 12;
static constexpr size_t kPickerColumns = 5;
static constexpr double kPickerGap = 8;
// The card of the account's fields, with a line between the two that share
// its last row.
class AccountPage::Form : public Card
{
public:
    void setDivider(double x, double y, double height)
    {
        m_x = x;
        m_y = y;
        m_height = height;
        requestPaint();
    }

protected:
    void paint(Painter& painter) override
    {
        Card::paint(painter);
        if (m_height > 0)
            painter.drawVerticalLine(m_x, m_y, m_height, color(ColorId::Separator));
    }

private:
    double m_x = 0;
    double m_y = 0;
    double m_height = 0;
};

// The pictures to choose the account's from, in rows.
class AccountPage::PictureGrid : public View
{
public:
    explicit PictureGrid(const std::vector<std::string>& files)
    {
        for (const std::string& file : files) {
            AccountPicture* picture = addChild<AccountPicture>(file);
            picture->setAccessibleName(std::filesystem::path(file).stem().string());
            picture->setClickFocusOnly(true);
            picture->onClicked = [this, file] {
                if (onChosen)
                    onChosen(file);
            };
            m_pictures.push_back(picture);
        }
    }

    void setChosen(const std::string& file)
    {
        for (size_t i = 0; i < m_pictures.size(); ++i) {
            const bool selected = m_pictures[i]->file() == file;
            m_pictures[i]->setSelected(selected);
            if (selected)
                m_current = i;
        }
    }

    bool acceptsFocus() const override { return true; }

    bool keyPress(const KeyEvent& event) override
    {
        if (m_current >= m_pictures.size())
            return false;
        auto next = m_current;
        switch (event.key) {
        case key::Left:
            if (next > 0)
                --next;
            break;
        case key::Right:
            ++next;
            break;
        case key::Up:
            if (next >= kPickerColumns)
                next -= kPickerColumns;
            break;
        case key::Down:
            next += kPickerColumns;
            break;
        case key::Space:
        case key::Return:
        case key::KeypadEnter:
            if (!event.repeat)
                m_pictures[m_current]->onClicked();
            return true;
        default:
            return false;
        }
        if (next < m_pictures.size())
            setChosen(m_pictures[next]->file());
        return true;
    }

    SizeF sizeHint() const override
    {
        const double columns = double(std::min(m_pictures.size(), kPickerColumns));
        const double rows = std::ceil(double(m_pictures.size()) / double(kPickerColumns));
        return {2 * kPickerInset + columns * kPickerPicture + (columns - 1) * kPickerSpacing,
                2 * kPickerInset + rows * kPickerPicture + (rows - 1) * kPickerSpacing};
    }

    double heightForWidth(double) const override
    {
        return sizeHint().height;
    }

    std::function<void(const std::string& file)> onChosen;

protected:
    void layout() override
    {
        for (size_t i = 0; i < m_pictures.size(); ++i) {
            const double step = kPickerPicture + kPickerSpacing;
            m_pictures[i]->setGeometry({kPickerInset + double(i % kPickerColumns) * step,
                                        kPickerInset + double(i / kPickerColumns) * step, kPickerPicture,
                                        kPickerPicture});
        }
    }

private:
    std::vector<AccountPicture*> m_pictures;
    size_t m_current = 0;
};

AccountPage::AccountPage()
{
    const std::vector<std::string> pictures = accountPictures();
    if (pictures.empty()) {
        setThemeIcon("preferences-desktop-user");
    } else {
        // Any of them to begin with, as the service picks without a choice.
        std::random_device device;
        std::uniform_int_distribution<size_t> pick(0, pictures.size() - 1);
        auto picture = std::make_unique<AccountPicture>(pictures[pick(device)]);
        m_picture = picture.get();
        m_picture->onClicked = [this] { choosePicture(); };
        setIcon(std::move(picture), kIconSize, kIconSize);

        m_picker = std::make_unique<DropDownPopup>();
        m_grid = m_picker->setContent<PictureGrid>(pictures);
        m_grid->onChosen = [this](const std::string& file) {
            m_picture->setFile(file);
            m_picker->close();
        };
    }
    m_card = content()->addChild<Form>();
    m_card->setRowSeparators(kFormRowHeight);
    m_fullName = addField();
    m_userName = addField();
    m_hostName = addField();
    m_password = addField();
    m_confirm = addTextField();
    m_password.field->setEchoMode(TextField::EchoMode::Password);
    m_confirm->setEchoMode(TextField::EchoMode::Password);
    m_userName.field->setMaximumLength(tilanux::accounts::kMaximumUserNameLength);
    m_hostName.field->setMaximumLength(63);
    m_message = addLabel(content(), {}, 12);
    m_message->setWrap(true);
    m_message->setTextAlignment(Label::TextAlignment::Center);

    retranslate();

    m_fullName.field->onTextEdited = [this] {
        if (!m_userNameEdited)
            m_userName.field->setText(tilanux::accounts::suggestedUserName(m_fullName.field->text()));
        if (!m_hostNameEdited)
            m_hostName.field->setText(tilanux::accounts::suggestedHostName(m_userName.field->text()));
        changed();
    };
    m_userName.field->onTextEdited = [this] {
        m_userNameEdited = true;
        if (!m_hostNameEdited)
            m_hostName.field->setText(tilanux::accounts::suggestedHostName(m_userName.field->text()));
        changed();
    };
    m_hostName.field->onTextEdited = [this] {
        m_hostNameEdited = true;
        changed();
    };
    m_password.field->onTextEdited = [this] { changed(); };
    m_confirm->onTextEdited = [this] { changed(); };

    const std::vector<TextField*> order {m_fullName.field, m_userName.field, m_hostName.field, m_password.field,
                                         m_confirm};
    for (size_t i = 0; i + 1 < order.size(); ++i)
        order[i]->onAccepted = [next = order[i + 1]] { next->setFocus(); };
    m_confirm->onAccepted = [this] {
        if (isComplete() && onAccepted)
            onAccepted();
    };
}

AccountPage::~AccountPage() = default;

AccountPage::Field AccountPage::addField()
{
    Field field;
    field.caption = addLabel(m_card, {}, 14);
    field.field = addTextField();
    return field;
}

TextField* AccountPage::addTextField()
{
    // A held Return must not traverse the form and accept its last field.
    class AccountField final : public TextField
    {
        bool keyPress(const KeyEvent& event) override
        {
            if (event.repeat && (event.key == key::Return || event.key == key::KeypadEnter))
                return true;
            return TextField::keyPress(event);
        }
    };
    TextField* field = m_card->addChild<AccountField>();
    field->setFrameVisible(false);
    field->setTextMargins(0, 0);
    field->setFontSize(14);
    return field;
}

void AccountPage::choosePicture()
{
    m_grid->setChosen(m_picture->file());
    // Centred under the picture.
    const double width = m_grid->sizeHint().width;
    m_picker->popupFor(m_picture, kPickerGap, RectF {std::round((kIconSize - width) / 2), 0, width, kIconSize});
}

std::string AccountPage::problem() const
{
    using tilanux::accounts::PasswordProblem;
    using tilanux::accounts::UserNameProblem;
    const std::string& userName = m_userName.field->text();
    switch (tilanux::accounts::checkNewUserName(userName)) {
    case UserNameProblem::None:
    case UserNameProblem::Empty:
        break;
    case UserNameProblem::TooLong:
    case UserNameProblem::InvalidStart:
    case UserNameProblem::InvalidCharacters:
        return tr("A user name starts with a lower-case letter and uses only a–z, 0–9, “-” and “_”.");
    case UserNameProblem::Reserved:
        return format(tr("“{name}” is taken by the system. Choose another user name."), {{"name", userName}});
    }
    const std::string& hostName = m_hostName.field->text();
    if (!hostName.empty() && !tilanux::accounts::isValidHostName(hostName))
        return tr("A computer name uses only letters, digits and hyphens, and does not start or end with a hyphen.");
    // The installer creates the account offline, through chpasswd.
    switch (tilanux::accounts::checkOfflineInstallationPassword(m_password.field->text())) {
    case PasswordProblem::None:
    case PasswordProblem::Empty:
        break;
    case PasswordProblem::OfflineInstallationSeparator:
        return tr("Passwords cannot contain colons or line breaks.");
    case PasswordProblem::NullCharacter:
        return tr("Passwords cannot contain null characters.");
    }
    const std::string& confirm = m_confirm->text();
    if (!confirm.empty() && confirm != m_password.field->text()
        && !m_password.field->text().starts_with(confirm))
        return tr("The passwords do not match.");
    return {};
}

bool AccountPage::isComplete() const
{
    for (const Field* field : {&m_fullName, &m_userName, &m_hostName, &m_password}) {
        if (field->field->text().empty())
            return false;
    }
    return !strings::trimmed(m_fullName.field->text()).empty() && problem().empty()
            && m_password.field->text() == m_confirm->text();
}

void AccountPage::clearPasswords()
{
    m_password.field->setText({});
    m_confirm->setText({});
    changed();
}

void AccountPage::fill(installer::Options& options) const
{
    fillProfile(options);
    fillPassword(options);
}

void AccountPage::fillPassword(installer::Options& options) const
{
    options.password = m_password.field->text();
}

void AccountPage::fillProfile(installer::Options& options) const
{
    options.fullName = std::string(strings::trimmed(m_fullName.field->text()));
    options.userName = m_userName.field->text();
    options.hostName = m_hostName.field->text();
    if (m_picture)
        options.picture = std::filesystem::path(m_picture->file()).filename().string();
}

void AccountPage::focusFirstField()
{
    // Keep the current text selection when only the labels changed.
    for (const auto* field : {m_fullName.field, m_userName.field, m_hostName.field, m_password.field, m_confirm}) {
        if (field->hasFocus())
            return;
    }
    m_fullName.field->setFocus();
}

void AccountPage::retranslate()
{
    setTitle(tr("Create Your Account"));
    setSubtitle(tr("This account can change settings and install software."));

    if (m_picture)
        m_picture->setAccessibleName(tr("Account picture"));
    m_fullName.caption->setText(tr("Full name"));
    m_userName.caption->setText(tr("Account name"));
    m_hostName.caption->setText(tr("Computer name"));
    m_password.caption->setText(tr("Password"));
    for (const auto* field : {&m_fullName, &m_userName, &m_hostName, &m_password}) {
        field->field->setAccessibleName(field->caption->text());
        // TRANSLATORS: In an empty field that must be filled in.
        field->field->setPlaceholder(tr("Required"));
    }
    // TRANSLATORS: In the empty field where the password is typed a second time.
    m_confirm->setPlaceholder(tr("Verify"));
    m_confirm->setAccessibleName(tr("Verify"));
    m_message->setText(problem());
    requestLayout();
}

void AccountPage::changed()
{
    m_message->setText(problem());
    if (onChanged)
        onChanged();
}

// Room for a message of two lines under the card, and as much above it, so
// the card stays in the middle.
double AccountPage::contentHeight(double) const
{
    return 4 * kFormRowHeight + 2 * (kMessageGap + 2 * m_message->sizeHint().height);
}

void AccountPage::layoutContent()
{
    const double width = content()->geometry().width;
    const double top = kMessageGap + 2 * m_message->sizeHint().height;
    const Field* fields[] = {&m_fullName, &m_userName, &m_hostName, &m_password};
    double captionWidth = 0;
    for (const Field* field : fields)
        captionWidth = std::max(captionWidth, field->caption->sizeHint().width);
    const double fieldLeft = kCardPadding + captionWidth + kFormCaptionGap;
    const double fieldRight = std::max(fieldLeft, width - kCardPadding);
    m_card->setGeometry({0, top, width, 4 * kFormRowHeight});
    double y = 0;
    for (const Field* field : fields) {
        const double fieldTop = y + rounding::centeredStart(kFormRowHeight, kFieldHeight);
        field->field->setGeometry({fieldLeft, fieldTop, fieldRight - fieldLeft, kFieldHeight});
        // The caption on the baseline of what is typed beside it.
        field->caption->setGeometry({kCardPadding,
                                     fieldTop + field->field->baseline() - field->caption->baselineOffset(),
                                     captionWidth, field->caption->sizeHint().height});
        y += kFormRowHeight;
    }
    // The password and its second typing share the last row.
    const double row = y - kFormRowHeight;
    const double middle = std::round((fieldLeft + fieldRight) / 2);
    const double fieldTop = row + rounding::centeredStart(kFormRowHeight, kFieldHeight);
    m_password.field->setGeometry({fieldLeft, fieldTop, std::max(0.0, middle - kFormDividerGap - fieldLeft),
                                   kFieldHeight});
    m_confirm->setGeometry({middle + kFormDividerGap, fieldTop, std::max(0.0, fieldRight - middle - kFormDividerGap),
                            kFieldHeight});
    m_card->setDivider(middle, row + kFormDividerInset, kFormRowHeight - 2 * kFormDividerInset);

    m_message->setColor(accent::red);
    m_message->setGeometry({0, top + y + kMessageGap, width, m_message->heightForWidth(width)});
}
