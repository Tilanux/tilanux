// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "LocalesService.h"

#include "base/EventLoop.h"
#include "base/File.h"
#include "base/Logging.h"
#include "base/Strings.h"
#include "SessionEnvironment/DetachedCall.h"
#include "tilanux/locale/KeyboardLayouts.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <locale.h>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <sys/stat.h>
#include <tuple>
#include <unistd.h>

namespace dbus = tilanux::base::dbus;
namespace strings = tilanux::base::strings;

static const tilanux::base::LogCategory kLog("tilanux.locales");

static constexpr char kAction[] = "org.tilanux.locales.generate";
static constexpr char kSetLocaleAction[] = "org.tilanux.locales.set-locale";
static constexpr char kSetKeyboardAction[] = "org.tilanux.locales.set-keyboard";
static constexpr char kChanged[] = "systemConfigurationChanged";

// polkit's CheckAuthorization flag that lets it show a password dialog.
static constexpr uint32_t kAllowUserInteraction = 1;

// The categories the system locale may set; LC_ALL overrides them all and
// belongs to no configuration file.
static constexpr std::array<std::string_view, 13> kLocaleVariables = {
        "LANG",     "LC_CTYPE", "LC_NUMERIC", "LC_TIME",      "LC_COLLATE",     "LC_MONETARY",      "LC_MESSAGES",
        "LC_PAPER", "LC_NAME",  "LC_ADDRESS", "LC_TELEPHONE", "LC_MEASUREMENT", "LC_IDENTIFICATION"};

// /etc/default/keyboard is sourced by shell scripts: only the characters xkb
// names use.
static bool isXkbName(std::string_view name)
{
    if (name.empty())
        return false;
    for (const char c : name) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return false;
    }
    return true;
}

// polkit's Subject: a kind and its details.
using PolkitSubject = std::tuple<std::string, dbus::VariantMap>;

static bool isLetters(std::string_view text, bool upper)
{
    for (const char c : text) {
        if (upper ? !(c >= 'A' && c <= 'Z') : !(c >= 'a' && c <= 'z'))
            return false;
    }
    return !text.empty();
}

// ll_CC.UTF-8 or lll_CC.UTF-8, with an optional @modifier.
static bool isWellFormed(const std::string &name)
{
    const size_t underscore = name.find('_');
    const size_t dot = name.find('.');
    if (underscore == std::string::npos || dot != underscore + 3)
        return false;
    const std::string_view view(name);
    const std::string_view language = view.substr(0, underscore);
    const std::string_view territory = view.substr(underscore + 1, 2);
    std::string_view rest = view.substr(dot);
    if (language.size() < 2 || language.size() > 3 || !isLetters(language, false) || !isLetters(territory, true))
        return false;
    if (!rest.starts_with(".UTF-8"))
        return false;
    rest.remove_prefix(6);
    return rest.empty() || (rest.front() == '@' && isLetters(rest.substr(1), false));
}

// The locale's source: the name without its codeset, "sr_RS@latin" for
// "sr_RS.UTF-8@latin".
static std::string sourceName(const std::string &name)
{
    return strings::replaceAll(name, ".UTF-8", "");
}

LocalesService::LocalesService()
    : LocalesService(Paths())
{
}

LocalesService::LocalesService(Paths paths, std::chrono::milliseconds idleTimeout)
    : m_paths(std::move(paths))
{
    m_idleTimer.setSingleShot(true);
    m_idleTimer.setInterval(idleTimeout);
    m_idleTimer.onTimeout = [this] {
        if (isIdle() && onIdle)
            onIdle();
    };
    m_idleTimer.start();
}

LocalesService::~LocalesService() = default;

bool LocalesService::isIdle() const
{
    return m_jobs.empty() && m_localeWrites.empty() && !m_pendingAuthorizations;
}

bool LocalesService::exportTo(dbus::Connection *bus)
{
    m_bus = bus;
    m_object = std::make_unique<dbus::Object>(bus, "/org/tilanux/Locales", "org.tilanux.Locales");
    m_object->addMethod(
            "generate", "as", "", [this](dbus::MethodCall &call) { generate(call); }, {{"names"}, {}});
    m_object->addMethod(
            "setSystemLocale", "as", "", [this](dbus::MethodCall &call) { setSystemLocale(call); },
            {{"assignments"}, {}});
    m_object->addMethod(
            "setSystemKeyboard", "ss", "", [this](dbus::MethodCall &call) { setSystemKeyboard(call); },
            {{"layout", "variant"}, {}});
    m_object->addSignal(kChanged, "");
    return m_object->publish();
}

void LocalesService::authorize(const dbus::MethodCall &call, const char *action, bool interactive,
                               std::function<void(bool authorized)> done)
{
    dbus::Message check = m_bus->newMethodCall("org.freedesktop.PolicyKit1", "/org/freedesktop/PolicyKit1/Authority",
                                               "org.freedesktop.PolicyKit1.Authority", "CheckAuthorization");
    const PolkitSubject subject {"system-bus-name", {{"name", dbus::Variant(call.message().sender())}}};
    check.append(subject, std::string(action), std::map<std::string, std::string>(),
                 interactive ? kAllowUserInteraction : uint32_t(0), std::string());

    ++m_pendingAuthorizations;
    // A password dialog waits for the user as long as the caller does.
    tilanux::core::callDetached(
            m_bus, check,
            [this, done = std::move(done)](const dbus::Reply &reply) {
                --m_pendingAuthorizations;
                m_idleTimer.start();

                bool authorized = false;
                std::tuple<bool, bool, std::map<std::string, std::string>> result;
                if (reply.read(result))
                    authorized = std::get<0>(result);
                else
                    CF_WARNING(kLog) << "tilanux-locales: polkit check failed:" << reply.error().message;
                done(authorized);
            },
            interactive ? std::chrono::seconds(120) : std::chrono::seconds(30));
}

bool LocalesService::isSupported(const std::string &name) const
{
    if (!isWellFormed(name))
        return false;
    const std::optional<std::string> supported = tilanux::base::file::read(m_paths.supported);
    if (!supported)
        return false;
    bool listed = false;
    for (const std::string &line : strings::split(*supported, '\n')) {
        if (strings::trimmed(line) == name + " UTF-8") {
            listed = true;
            break;
        }
    }
    return listed && ::access((m_paths.sources + '/' + sourceName(name)).c_str(), R_OK) == 0;
}

bool LocalesService::isGenerated(const std::string &name) const
{
    const std::string directory = strings::replaceAll(name, ".UTF-8", ".utf8");
    if (::access((m_paths.output + '/' + directory + "/LC_CTYPE").c_str(), F_OK) == 0)
        return true;
    locale_t locale = newlocale(LC_ALL_MASK, name.c_str(), nullptr);
    if (!locale)
        return false;
    freelocale(locale);
    return true;
}

bool LocalesService::enableInLocaleGen(const std::string &name) const
{
    const std::optional<std::string> contents = tilanux::base::file::read(m_paths.localeGen);
    if (!contents)
        return ::access(m_paths.localeGen.c_str(), F_OK) != 0;

    const std::string entry = name + " UTF-8";
    std::vector<std::string> lines = strings::split(*contents, '\n');
    if (!lines.empty() && lines.back().empty())
        lines.pop_back();
    bool found = false;
    for (std::string &line : lines) {
        const std::string text(strings::trimmed(line));
        if (text == entry)
            return true;
        if (!found && text.starts_with('#') && strings::trimmed(std::string_view(text).substr(1)) == entry) {
            line = entry;
            found = true;
        }
    }
    if (!found)
        lines.push_back(entry);

    // Replaced whole, so a reader never sees half of it.
    const std::string temporary = m_paths.localeGen + ".tilanux-new";
    const int fd = ::open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) {
        CF_WARNING(kLog) << "tilanux-locales: cannot write" << temporary << std::strerror(errno);
        return false;
    }
    const std::string text = strings::join(lines, "\n") + '\n';
    const bool written = ::write(fd, text.data(), text.size()) == ssize_t(text.size()) && ::fsync(fd) == 0;
    ::close(fd);
    if (!written || ::rename(temporary.c_str(), m_paths.localeGen.c_str()) != 0) {
        CF_WARNING(kLog) << "tilanux-locales: cannot replace" << m_paths.localeGen << std::strerror(errno);
        ::unlink(temporary.c_str());
        return false;
    }
    return true;
}

void LocalesService::generate(dbus::MethodCall &call)
{
    m_idleTimer.start();

    std::vector<std::string> requested;
    call.read(requested);
    std::vector<std::string> names;
    for (const std::string &name : requested) {
        if (!isSupported(name)) {
            call.replyError("org.freedesktop.DBus.Error.InvalidArgs", "Not a locale that can be generated: " + name);
            return;
        }
        if (!isGenerated(name))
            names.push_back(name);
    }
    if (names.empty()) {
        call.reply();
        return;
    }

    // No interaction: a caller the policy does not allow outright is refused.
    authorize(call, kAction, false, [this, request = call, names](bool authorized) mutable {
        if (!authorized) {
            request.replyError("org.freedesktop.DBus.Error.AccessDenied", "Not authorized to generate locales");
            return;
        }
        m_jobs.push_back({request, names});
        if (m_jobs.size() == 1)
            runNext();
    });
}

void LocalesService::runNext()
{
    if (m_jobs.empty())
        return;
    Job &job = m_jobs.front();
    if (job.names.empty()) {
        finishJob(true);
        return;
    }

    const std::string name = job.names.back();
    job.names.pop_back();
    if (!enableInLocaleGen(name)) {
        finishJob(false);
        return;
    }

    std::vector<std::string> arguments {"--no-archive", "-i", sourceName(name), "-c", "-f", "UTF-8"};
    if (::access(m_paths.aliases.c_str(), R_OK) == 0) {
        arguments.push_back("-A");
        arguments.push_back(m_paths.aliases);
    }
    arguments.push_back(name);

    m_localedef = std::make_unique<tilanux::base::Process>();
    // localedef exits non-zero for warnings it was told to ignore; what it
    // wrote decides.
    m_localedef->onFinished = [this, name](int, bool) {
        tilanux::base::EventLoop::current()->post([this, name] {
            m_localedef.reset();
            if (!isGenerated(name)) {
                CF_WARNING(kLog) << "tilanux-locales: localedef did not generate" << name;
                finishJob(false);
                return;
            }
            runNext();
        });
    };
    if (!m_localedef->start(m_paths.localedef, arguments)) {
        m_localedef.reset();
        finishJob(false);
    }
}

void LocalesService::finishJob(bool succeeded)
{
    Job job = std::move(m_jobs.front());
    m_jobs.pop_front();
    if (succeeded)
        job.call.reply();
    else
        job.call.replyError("org.tilanux.Locales.Error.Failed", "The locales could not be generated");
    m_idleTimer.start();
    runNext();
}

std::string LocalesService::checkSystemLocale(const std::vector<std::string> &assignments) const
{
    std::set<std::string, std::less<>> seen;
    for (const std::string &assignment : assignments) {
        const size_t equals = assignment.find('=');
        if (equals == std::string::npos)
            return "Each locale setting must read \"VARIABLE=value\"";
        const std::string name = assignment.substr(0, equals);
        const std::string value = assignment.substr(equals + 1);
        if (std::find(kLocaleVariables.begin(), kLocaleVariables.end(), name) == kLocaleVariables.end())
            return "Not a locale category of the system locale: " + name;
        if (!seen.insert(name).second)
            return "The locale sets " + name + " twice";
        if (!isSupported(value) || !isGenerated(value))
            return "The locale " + value + " is not available on this system";
    }
    if (!seen.contains("LANG"))
        return "The system locale needs LANG";
    return {};
}

void LocalesService::setSystemLocale(dbus::MethodCall &call)
{
    m_idleTimer.start();

    std::vector<std::string> assignments;
    if (!call.read(assignments)) {
        call.replyError("org.freedesktop.DBus.Error.InvalidArgs", "Expected the locale assignments");
        return;
    }
    if (const std::string problem = checkSystemLocale(assignments); !problem.empty()) {
        call.replyError("org.freedesktop.DBus.Error.InvalidArgs", problem);
        return;
    }
    const bool interactive = call.message().allowsInteractiveAuthorization();
    authorize(call, kSetLocaleAction, interactive, [this, request = call, assignments](bool authorized) mutable {
        if (!authorized) {
            request.replyError("org.freedesktop.DBus.Error.AccessDenied", "Not authorized to set the system language");
            return;
        }
        m_localeWrites.emplace_back(request, assignments);
        if (m_localeWrites.size() == 1)
            runNextLocaleWrite();
    });
}

void LocalesService::runNextLocaleWrite()
{
    if (m_localeWrites.empty())
        return;
    // --reset: the assignments are the whole system locale; a category not
    // named follows LANG.
    std::vector<std::string> arguments {"--reset"};
    const std::vector<std::string> &assignments = m_localeWrites.front().second;
    arguments.insert(arguments.end(), assignments.begin(), assignments.end());

    auto errors = std::make_shared<std::string>();
    m_updateLocale = std::make_unique<tilanux::base::Process>();
    m_updateLocale->onStandardError = [errors](std::string_view text) { errors->append(text); };
    m_updateLocale->onFinished = [this, errors](int code, bool crashed) {
        tilanux::base::EventLoop::current()->post([this, errors, code, crashed] {
            m_updateLocale.reset();
            dbus::MethodCall request = std::move(m_localeWrites.front().first);
            m_localeWrites.pop_front();
            m_idleTimer.start();
            if (code != 0 || crashed) {
                const std::string reason(strings::trimmed(*errors));
                CF_WARNING(kLog) << "tilanux-locales: update-locale failed" << code << reason;
                request.replyError("org.tilanux.Locales.Error.Failed",
                                   reason.empty() ? "The system language could not be set" : reason);
            } else {
                configurationChanged();
                request.reply();
            }
            runNextLocaleWrite();
        });
    };
    if (!m_updateLocale->start(m_paths.updateLocale, arguments)) {
        m_updateLocale.reset();
        dbus::MethodCall request = std::move(m_localeWrites.front().first);
        m_localeWrites.pop_front();
        CF_WARNING(kLog) << "tilanux-locales: cannot run" << m_paths.updateLocale;
        request.replyError("org.tilanux.Locales.Error.Failed", "update-locale could not be started");
        runNextLocaleWrite();
    }
}

std::string LocalesService::checkSystemKeyboard(const std::string &layout, const std::string &variant) const
{
    if (!isXkbName(layout) || (!variant.empty() && !isXkbName(variant)))
        return "Not a keyboard layout name";
    const std::string id = variant.empty() ? layout : layout + '-' + variant;
    const std::vector<tilanux::locale::KeyboardLayout> layouts = tilanux::locale::readKeyboardLayouts(m_paths.xkbRules);
    const bool listed = std::any_of(layouts.begin(), layouts.end(),
                                    [&id](const tilanux::locale::KeyboardLayout &entry) { return entry.id == id; });
    return listed ? std::string() : "Not a keyboard layout of this system: " + id;
}

bool LocalesService::writeSystemKeyboard(const std::string &layout, const std::string &variant,
                                         std::string &error) const
{
    struct stat status = {};
    mode_t mode = 0644;
    std::vector<std::string> lines;
    if (::stat(m_paths.keyboard.c_str(), &status) == 0) {
        mode = status.st_mode & 07777;
        const std::optional<std::string> contents = tilanux::base::file::read(m_paths.keyboard);
        if (!contents) {
            error = "Cannot read " + m_paths.keyboard;
            return false;
        }
        lines = strings::split(*contents, '\n');
        if (!lines.empty() && lines.back().empty())
            lines.pop_back();
    } else if (errno != ENOENT) {
        error = "Cannot read " + m_paths.keyboard + ": " + std::strerror(errno);
        return false;
    }

    const std::pair<const char *, std::string> values[] = {{"XKBLAYOUT", layout}, {"XKBVARIANT", variant}};
    for (const auto &[name, value] : values) {
        const std::string assignment = std::string(name) + "=\"" + value + '"';
        const std::string prefix = std::string(name) + '=';
        bool replaced = false;
        for (std::string &line : lines) {
            if (strings::trimmed(line).starts_with(prefix)) {
                line = assignment;
                replaced = true;
            }
        }
        if (!replaced)
            lines.push_back(assignment);
    }

    // Replaced whole and synced with its directory, so a reader never sees
    // half of it and the next start finds it.
    const std::string temporary = m_paths.keyboard + ".tilanux-new";
    const int fd = ::open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0) {
        error = "Cannot write " + temporary + ": " + std::strerror(errno);
        return false;
    }
    const std::string text = strings::join(lines, "\n") + '\n';
    const bool written = ::write(fd, text.data(), text.size()) == ssize_t(text.size()) && ::fchmod(fd, mode) == 0
            && ::fsync(fd) == 0;
    const int savedErrno = errno;
    ::close(fd);
    if (!written || ::rename(temporary.c_str(), m_paths.keyboard.c_str()) != 0) {
        error = "Cannot replace " + m_paths.keyboard + ": " + std::strerror(written ? errno : savedErrno);
        ::unlink(temporary.c_str());
        return false;
    }
    const size_t slash = m_paths.keyboard.rfind('/');
    const std::string directory = slash == std::string::npos ? "." : m_paths.keyboard.substr(0, std::max<size_t>(slash, 1));
    const int directoryFd = ::open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (directoryFd < 0 || ::fsync(directoryFd) != 0) {
        error = "Cannot sync " + directory + ": " + std::strerror(errno);
        if (directoryFd >= 0)
            ::close(directoryFd);
        return false;
    }
    ::close(directoryFd);
    return true;
}

void LocalesService::setSystemKeyboard(dbus::MethodCall &call)
{
    m_idleTimer.start();

    std::string layout;
    std::string variant;
    if (!call.read(layout, variant)) {
        call.replyError("org.freedesktop.DBus.Error.InvalidArgs", "Expected a layout and a variant");
        return;
    }
    if (const std::string problem = checkSystemKeyboard(layout, variant); !problem.empty()) {
        call.replyError("org.freedesktop.DBus.Error.InvalidArgs", problem);
        return;
    }
    const bool interactive = call.message().allowsInteractiveAuthorization();
    authorize(call, kSetKeyboardAction, interactive,
              [this, request = call, layout, variant](bool authorized) mutable {
                  if (!authorized) {
                      request.replyError("org.freedesktop.DBus.Error.AccessDenied",
                                         "Not authorized to set the system keyboard");
                      return;
                  }
                  std::string error;
                  if (!writeSystemKeyboard(layout, variant, error)) {
                      CF_WARNING(kLog) << "tilanux-locales:" << error;
                      request.replyError("org.tilanux.Locales.Error.Failed", error);
                      return;
                  }
                  configurationChanged();
                  request.reply();
              });
}

// Before the reply, so a caller that reads locale1 once answered finds the
// new values and every other client hears of them.
void LocalesService::configurationChanged()
{
    if (m_object)
        m_object->emitSignal(kChanged);
}
