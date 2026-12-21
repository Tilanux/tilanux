// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Setup.h"

#include <ctime>
#include <optional>
#include <locale.h>
#include <sys/socket.h>
#include <unistd.h>
#include "base/I18n.h"
#include "core/MainLoop.h"
#include "embedded/Console.h"
#include "embedded/status/NetworkPanel.h"
#include "input/Seat.h"
#include "ui/TextField.h"

namespace tilanux::setup {
namespace {
using namespace ui;
using namespace std::chrono_literals;
using i18n::tr;
using embedded::List;
enum class Page { Welcome, Keyboard, Network, Join, Machine, Account, Password, Resume, Applying, Error, Done };

const char *message(Result error)
{
    switch (error) {
    case Result::Name: return tr("Use a lowercase letter first, then letters, numbers, underscores or hyphens.");
    case Result::Conflict: return tr("Account name, ID or home already in use. Choose a different name.");
    case Result::Computer: return tr("Use a computer name with lowercase letters, numbers and internal hyphens.");
    case Result::Zone: return tr("Check the time zone spelling, including capital letters.");
    case Result::Configuration: return tr("Check the clock, language and system services, then retry.");
    case Result::Storage: return tr("Check the mounted Data volume and installation identity before retrying.");
    case Result::Credentials: return tr("Password rejected. Use at least ten characters and avoid colons.");
    case Result::Account: return tr("Check local accounts and administrator policy, then retry.");
    case Result::Preferences: return tr("Could not save preferences. Check home permissions and free space.");
    case Result::Disconnected: return tr("Setup stopped responding. Restart setup.");
    default: return tr("Check the protected setup record and available space before retrying.");
    }
}

class Assistant final : public View
{
public:
    explicit Assistant(input::Seat &seat) : m_seat(seat)
    {
        m_title = addChild<Label>();
        m_title->setWeight(650);
        m_title->setFontSize(22);
        m_scroll = addChild<ScrollView>();
        m_back = addChild<Button>();
        m_back->onClicked = [this] { back(); };
        m_next = addChild<Button>("", Button::Style::Tinted);
        m_refresh.setSingleShot(true);
        m_refresh.onTimeout = [this] { build(); };
        m_network.joinPage = [this](bool join) { show(join ? Page::Join : Page::Network); };
        m_network.changed = [this] {
            if (m_page == Page::Network)
                m_refresh.start(0ms);
        };
        copy(m_choices.host, "tilanux");
        copy(m_choices.zone, "UTC");
        submit(Operation::Inspect);
    }

    ~Assistant() override
    {
        if (m_language) {
            uselocale(LC_GLOBAL_LOCALE);
            freelocale(m_language);
        }
    }

private:
    void language(uint32_t index)
    {
        if (auto *locale = newlocale(LC_MESSAGES_MASK, locales.at(index).data(), nullptr)) {
            uselocale(locale);
            if (m_language)
                freelocale(m_language);
            m_language = locale;
        }
        m_choices.locale = index;
    }

    void show(Page page)
    {
        m_next->setEnabled(false);
        m_back->setEnabled(false);
        m_scroll->setEnabled(false);
        m_page = page;
        m_refresh.start(0ms);
    }

    void submit(Operation op, std::string_view password = {})
    {
        if (m_job.isPending())
            return;
        auto request = std::make_unique<Request>(m_choices);
        request->operation = op;
        if (!copy(request->password, password)) {
            m_error = Result::Credentials;
            show(Page::Password);
            return;
        }
        show(Page::Applying);
        m_job = base::runInThread([request = std::move(request)] {
            Reply reply;
            const auto sent = send(STDIN_FILENO, request.get(), sizeof(Request), MSG_NOSIGNAL);
            request->clear();
            if (sent != sizeof(Request) || recv(STDIN_FILENO, &reply, sizeof reply, MSG_TRUNC) != sizeof reply)
                return Reply{};
            return reply;
        }, [this, op](Reply reply) {
            switch (reply.result) {
            case Result::Welcome:
            case Result::Reconcile:
                m_reconcile = reply.result == Result::Reconcile;
                show(Page::Welcome);
                break;
            case Result::Password:
            case Result::Resume:
                language(reply.locale);
                if (!m_seat.setKeyboardLayout(std::string(layouts.at(reply.keyboard)))) {
                    m_error = Result::Configuration;
                    show(Page::Error);
                    break;
                }
                Theme::setApplicationDarkMode(reply.dark);
                copy(m_choices.name, reply.name);
                show(reply.result == Result::Password ? Page::Password : Page::Resume);
                break;
            case Result::Complete:
                show(Page::Done);
                break;
            case Result::Name:
            case Result::Conflict:
                m_error = reply.result;
                show(op == Operation::Prepare ? Page::Account : Page::Error);
                break;
            case Result::Zone:
            case Result::Computer:
                m_error = reply.result;
                show(Page::Machine);
                break;
            default:
                m_error = reply.result;
                show(Page::Error);
            }
        });
    }

    void back()
    {
        switch (m_page) {
        case Page::Keyboard: show(Page::Welcome); break;
        case Page::Network: show(Page::Keyboard); break;
        case Page::Join: show(Page::Network); break;
        case Page::Machine: show(Page::Network); break;
        case Page::Account: show(Page::Machine); break;
        default: break;
        }
    }

    bool keyPress(const KeyEvent &event) override
    {
        if (event.key == XKB_KEY_Escape) {
            back();
            return true;
        }
        return false;
    }

    TextField *field(List &list, const char *title, size_t limit, const char *value = "")
    {
        list.label(title);
        auto *input = list.addChild<TextField>();
        input->setAccessibleName(title);
        input->setMaximumLength(limit);
        input->setText(value);
        return input;
    }

    void build()
    {
        const bool canGoBack = m_page >= Page::Keyboard && m_page <= Page::Account;
        m_scroll->setEnabled(true);
        m_back->setVisible(canGoBack);
        m_back->setEnabled(canGoBack);
        m_back->setText(tr("Back"));
        m_next->onClicked = {};
        m_next->setText(tr("Continue"));
        m_next->setVisible(m_page != Page::Applying && m_page != Page::Join);
        m_next->setEnabled(true);
        auto &list = *m_scroll->setContent<List>();
        m_scroll->setScrollPosition({});
        if (m_error) {
            list.label(message(*m_error));
            m_error.reset();
        }
        switch (m_page) {
        case Page::Welcome: {
            m_title->setText(m_reconcile ? tr("Recover your identity") : tr("Welcome to Tilanux"));
            if (m_reconcile)
                list.label(tr("Your previous sign-in could not be restored. Old files and ownership are unchanged. Create a different administrator account. Access to old homes requires separate authorized recovery."));
            list.label(tr("Language and region"));
            const char *names[] = {"English (United States)", "English (United Kingdom)", "Français (France)", "Français (Canada)"};
            for (uint32_t i = 0; i < locales.size(); ++i) {
                auto *choice = list.action(std::string(i == m_choices.locale ? "✓  " : "") + names[i], [this, i] {
                    language(i);
                    m_choices.keyboard = i;
                    show(Page::Welcome);
                });
                if (i == m_choices.locale)
                    choice->setFocus();
            }
            m_next->onClicked = [this] { show(Page::Keyboard); };
            break;
        }
        case Page::Keyboard: {
            m_title->setText(tr("Keyboard and input"));
            auto *test = field(list, tr("Type here to test your keyboard"), 100);
            test->setFocus();
            for (uint32_t i = 0; i < layouts.size(); ++i) {
                list.action(std::string(i == m_choices.keyboard ? "✓  " : "") + std::string(layouts[i]), [this, i] {
                    if (m_seat.setKeyboardLayout(std::string(layouts[i])))
                        m_choices.keyboard = i;
                    else
                        m_error = Result::Configuration;
                    show(Page::Keyboard);
                });
            }
            if (!m_seat.setKeyboardLayout(std::string(layouts[m_choices.keyboard])))
                m_next->setEnabled(false);
            m_next->onClicked = [this] { show(Page::Network); };
            test->onAccepted = m_next->onClicked;
            break;
        }
        case Page::Network:
            m_title->setText(tr("Choose a network"));
            list.label(tr("You can finish offline and connect later in System Settings."));
            m_network.connectivity(list);
            m_next->setText(m_network.connected() ? tr("Continue") : tr("Skip"));
            m_next->setEnabled(!m_network.busy());
            m_next->onClicked = [this] { show(Page::Machine); };
            m_next->setFocus();
            break;
        case Page::Join:
            m_title->setText(tr("Join Wi-Fi"));
            m_network.wireless(list);
            break;
        case Page::Machine: {
            m_title->setText(tr("Date, time and computer"));
            const auto now = std::time(nullptr);
            char utc[48]{};
            std::tm clock{};
            if (gmtime_r(&now, &clock))
                std::strftime(utc, sizeof utc, "%Y-%m-%d  %H:%M UTC", &clock);
            list.label(utc);
            list.label(tr("Date and time synchronize automatically when connected."));
            auto *host = field(list, tr("Computer name"), 63, m_choices.host);
            auto *zone = field(list, tr("Time zone (for example Europe/Paris or Asia/Kolkata)"), 95, m_choices.zone);
            host->setFocus();
            host->onAccepted = [zone] { zone->setFocus(); };
            m_next->onClicked = [this, host, zone] {
                if (!copy(m_choices.host, host->text()) || !copy(m_choices.zone, zone->text())) {
                    m_error = Result::Computer;
                    show(Page::Machine);
                } else
                    show(Page::Account);
            };
            zone->onAccepted = m_next->onClicked;
            break;
        }
        case Page::Account: {
            m_title->setText(tr("Create an administrator"));
            list.label(tr("This permanent local account can use sudo with its own password."));
            auto *name = field(list, tr("Account name"), 31, m_choices.name);
            name->setFocus();
            list.label(tr("Appearance"));
            for (unsigned dark : {0u, 1u}) {
                list.action(std::string(dark == m_choices.dark ? "✓  " : "") + (dark ? tr("Dark") : tr("Light")),
                    [this, dark, name] {
                        copy(m_choices.name, name->text());
                        m_choices.dark = dark;
                        Theme::setApplicationDarkMode(dark);
                        show(Page::Account);
                    });
            }
            m_next->setText(tr("Create account"));
            m_next->onClicked = [this, name] {
                if (copy(m_choices.name, name->text()))
                    submit(Operation::Prepare);
                else {
                    m_error = Result::Name;
                    show(Page::Account);
                }
            };
            name->onAccepted = m_next->onClicked;
            break;
        }
        case Page::Password: {
            m_title->setText(tr("Protect your account"));
            list.label(m_choices.name);
            list.label(tr("Use at least ten characters. You will enter this password again at login."));
            auto *password = field(list, tr("Password"), 128);
            auto *confirm = field(list, tr("Confirm password"), 128);
            auto *warning = list.label("");
            for (auto *entry : {password, confirm})
                entry->setEchoMode(TextField::EchoMode::Password);
            password->setFocus();
            password->onAccepted = [confirm] { confirm->setFocus(); };
            m_next->setText(tr("Finish setup"));
            m_next->onClicked = [this, password, confirm, warning] {
                if (password->text() != confirm->text())
                    warning->setText(tr("Passwords do not match."));
                else if (password->text().size() < 10 || password->text().find(':') != std::string::npos)
                    warning->setText(message(Result::Credentials));
                else
                    submit(Operation::Finish, password->text());
                password->setText({});
                confirm->setText({});
                password->setFocus();
            };
            confirm->onAccepted = m_next->onClicked;
            break;
        }
        case Page::Resume:
            m_title->setText(tr("Resume setup"));
            list.label(m_choices.name);
            list.label(tr("Your password is already set. Finish setup and sign in with it."));
            m_next->onClicked = [this] { submit(Operation::Finish); };
            m_next->setFocus();
            break;
        case Page::Applying:
            m_title->setText(tr("Setting up Tilanux"));
            list.label(tr("Checking storage, account and system settings…"));
            break;
        case Page::Error:
            m_title->setText(tr("Setup needs attention"));
            m_next->setText(tr("Retry"));
            m_next->onClicked = [this] { submit(Operation::Inspect); };
            m_next->setFocus();
            break;
        case Page::Done:
            m_title->setText(tr("Setup complete"));
            list.label(tr("Sign in with your new account to open the desktop."));
            m_next->setText(tr("Go to login"));
            m_next->onClicked = [] { core::mainLoop()->quit(); };
            m_next->setFocus();
            break;
        }
        requestLayout();
        requestPaint();
    }

    void layout() override
    {
        const auto bounds = localRect();
        const double w = std::min(530., bounds.width - 32);
        const double h = std::min(510., bounds.height - 32);
        m_card = {(bounds.width - w) / 2, (bounds.height - h) / 2, w, h};
        m_title->setGeometry({m_card.x + 26, m_card.y + 15, w - 52, 40});
        m_scroll->setGeometry({m_card.x + 16, m_card.y + 60, w - 32, h - 136});
        m_back->setGeometry({m_card.x + 24, m_card.y + h - 56, 108, 36});
        m_next->setGeometry({m_card.x + w - 222, m_card.y + h - 56, 198, 36});
    }
    void paint(Painter &painter) override
    {
        const auto &theme = Theme::current();
        painter.drawShadow(m_card, theme.windowRadius, 22, Color::rgb(0).withAlpha(0.32), {0, 8});
        painter.fillRoundedRect(m_card, theme.windowRadius, theme.secondBackground);
        painter.strokeRoundedRect(m_card, theme.windowRadius, theme.border);
    }

    input::Seat &m_seat;
    Label *m_title;
    ScrollView *m_scroll;
    Button *m_back, *m_next;
    RectF m_card;
    locale_t m_language = nullptr;
    Page m_page = Page::Applying;
    bool m_reconcile = false;
    std::optional<Result> m_error;
    Request m_choices;
    embedded::NetworkPanel m_network;
    base::Timer m_refresh;
    base::Job m_job;
};
} // namespace
} // namespace tilanux::setup

int main()
{
    using namespace tilanux;
    ucred peer{};
    socklen_t size = sizeof peer;
    if (getsockopt(STDIN_FILENO, SOL_SOCKET, SO_PEERCRED, &peer, &size) || peer.uid || !getuid())
        return 1;
    return embedded::console("tilanux-setup", "SetupAssistant", "/usr/share/backgrounds/tilanux/default.jpg",
        [](input::Seat &seat) -> std::unique_ptr<ui::View> { return std::make_unique<setup::Assistant>(seat); },
        [] {
            setup::Request event{};
            event.operation = setup::Operation::Presented;
            if (send(STDIN_FILENO, &event, sizeof event, MSG_NOSIGNAL | MSG_DONTWAIT) != sizeof event)
                core::mainLoop()->quit(1);
        });
}
