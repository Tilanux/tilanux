// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Backend.h"
#include "InstallerWindow.h"

#include "base/I18n.h"
#include "ui/Application.h"

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace tilanux;

namespace {
class Display
{
public:
    Display() = default;
    Display(const Display&) = delete;
    Display& operator=(const Display&) = delete;

    bool start()
    {
        int pipe[2];
        if (pipe2(pipe, O_CLOEXEC))
            return false;
        const auto parent = getpid();
        m_pid = fork();
        close(pipe[m_pid == 0 ? 0 : 1]);
        if (!m_pid) {
            if (prctl(PR_SET_PDEATHSIG, SIGTERM) || getppid() != parent || dup2(pipe[1], 3) < 0
                || fcntl(3, F_SETFD, 0) < 0)
                _exit(126);
            execl("/usr/bin/tilanux-compositor", "tilanux-compositor", "--recovery", "--socket",
                  "wayland-0", "--ready-fd", "3", nullptr);
            _exit(127);
        }
        pollfd ready{pipe[0], POLLIN, 0};
        char byte = 0;
        const bool ok = m_pid > 0 && poll(&ready, 1, 150000) == 1 && read(pipe[0], &byte, 1) == 1 && byte == 'R';
        close(pipe[0]);
        return ok;
    }

    ~Display()
    {
        if (m_pid > 0) {
            kill(m_pid, SIGTERM);
            while (waitpid(m_pid, nullptr, 0) < 0 && errno == EINTR) {}
        }
    }

private:
    pid_t m_pid = -1;
};
} // namespace

int main(int argc, char** argv)
{
    if (argc != 1 || getuid() == 0 || access("/run/tilanux/recovery-session", F_OK))
        return 1;
    Display display;
    if (!display.start())
        return 1;
    ui::Application app(argc, argv, "tilanux-installer");
    i18n::setDomain("tilanux-installer");
    auto* bus = app.sessionBus();
    auto* system = base::dbus::Connection::system();
    if (!bus || !system)
        return 1;
    Backend backend(system);
    InstallerWindow window(backend);
    constexpr auto service = "org.tilanux.Recovery";
    base::dbus::Object controller(bus, "/Recovery", service);
    controller.addMethod("Home", [&] { window.activate(); });
    controller.addMethod("DiskUtility", [&] { window.diskUtility(); });
    controller.addMethod("StartupDisk", [&] { window.startup(); });
    controller.addMethod("Terminal", [&] { window.terminal(); });
    controller.addMethod("Network", [&] { window.network(); });
    controller.addMethod("Diagnostics", [&] { window.diagnostics(); });
    controller.addMethod("Restart", [&] { window.power(true); });
    controller.addMethod("ShutDown", [&] { window.power(false); });
    if (!window.publishPreferences(bus) || !controller.publish() || !bus->requestName(service))
        return 1;
    window.activate();
    backend.refresh();
    return app.run();
}
