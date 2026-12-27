// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/DBus.h"
#include "base/Process.h"
#include "base/Timer.h"

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// Generates the locales a user's language needs, for every user; an active
// local session asks without a password. Only UTF-8 locales the C library
// supports are made, as directories that programs already running find too,
// and enabled in the system's list of locales where it keeps one, so that
// regenerating them keeps them.
//
// It also sets the system locale and the system keyboard, the one way they
// are set: Debian keeps org.freedesktop.locale1 read-only, so the locale is
// written with Debian's update-locale into /etc/locale.conf and the keyboard
// into /etc/default/keyboard, the files locale1 reports and the system reads
// at every start. Each needs its own polkit authorization and announces
// itself with systemConfigurationChanged.
class LocalesService
{
public:
    struct Paths
    {
        std::string supported = "/usr/share/i18n/SUPPORTED";
        std::string sources = "/usr/share/i18n/locales";
        std::string aliases = "/usr/share/locale/locale.alias";
        std::string localeGen = "/etc/locale.gen";
        std::string output = "/usr/lib/locale";
        std::string localedef = "/usr/bin/localedef";
        std::string updateLocale = "/usr/sbin/update-locale";
        std::string keyboard = "/etc/default/keyboard";
        std::string xkbRules = "/usr/share/X11/xkb/rules/evdev.xml";
    };

    LocalesService();
    explicit LocalesService(Paths paths, std::chrono::milliseconds idleTimeout = std::chrono::seconds(60));
    ~LocalesService();

    // Exports org.tilanux.Locales at /org/tilanux/Locales on the bus; false
    // when the object cannot be added.
    bool exportTo(tilanux::base::dbus::Connection *bus);

    // Names such as "ja_JP.UTF-8" that can be generated here.
    bool isSupported(const std::string &name) const;
    bool isGenerated(const std::string &name) const;
    // Adds "<name> UTF-8" to the list, or enables it there; true when the
    // list has it now or there is no list.
    bool enableInLocaleGen(const std::string &name) const;

    // Empty when the assignments can be the system locale: LANG and only
    // LANG or LC_ categories other than LC_ALL, each once, each a generated
    // locale; otherwise why not.
    std::string checkSystemLocale(const std::vector<std::string> &assignments) const;
    // Empty when the layout, with the variant unless that is empty, is one
    // the system's xkb rules list; otherwise why not.
    std::string checkSystemKeyboard(const std::string &layout, const std::string &variant) const;
    // Replaces XKBLAYOUT and XKBVARIANT in the keyboard file, keeping every
    // other line and the file's mode, through a new file beside it. False
    // with the reason in `error`.
    bool writeSystemKeyboard(const std::string &layout, const std::string &variant, std::string &error) const;

    // Nothing called for a while and nothing being generated or written.
    std::function<void()> onIdle;

private:
    struct Job
    {
        tilanux::base::dbus::MethodCall call;
        std::vector<std::string> names;
    };

    void generate(tilanux::base::dbus::MethodCall &call);
    void runNext();
    void finishJob(bool succeeded);

    void setSystemLocale(tilanux::base::dbus::MethodCall &call);
    void runNextLocaleWrite();
    void setSystemKeyboard(tilanux::base::dbus::MethodCall &call);
    void configurationChanged();

    // Asks polkit whether the caller may `action`; with a password dialog
    // when the call allows interactive authorization.
    void authorize(const tilanux::base::dbus::MethodCall &call, const char *action, bool interactive,
                   std::function<void(bool authorized)> done);
    bool isIdle() const;

    Paths m_paths;
    tilanux::base::Timer m_idleTimer;
    tilanux::base::dbus::Connection *m_bus = nullptr;
    std::unique_ptr<tilanux::base::dbus::Object> m_object;
    std::deque<Job> m_jobs;
    std::unique_ptr<tilanux::base::Process> m_localedef;
    // System locale writes, one update-locale at a time.
    std::deque<std::pair<tilanux::base::dbus::MethodCall, std::vector<std::string>>> m_localeWrites;
    std::unique_ptr<tilanux::base::Process> m_updateLocale;
    int m_pendingAuthorizations = 0;
};
