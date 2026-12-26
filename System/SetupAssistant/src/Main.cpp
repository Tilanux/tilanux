// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "OfferedLanguages.h"
#include "SessionHandoffClient.h"
#include "SetupAssistantWindow.h"
#include "SetupState.h"
#include "base/CommandLine.h"
#include "base/EventLoop.h"
#include "base/I18n.h"
#include "base/SetupHandoff.h"
#include "ui/Application.h"

#include <csignal>
#include <cstdio>
#include <optional>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <unistd.h>

using namespace tilanux;

int main(int argc, char** argv)
{
    base::CommandLineParser parser;
    parser.setApplicationDescription("Sets up Tilanux when it starts for the first time.");
    parser.setApplicationVersion(SETUP_ASSISTANT_VERSION);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({base::setup_handoff::kHandoffFdOption,
                      "The descriptor of the Setup shell's handoff channel.", "fd"});
    parser.process(argc, argv);

    // The Setup shell starts the assistant with its end of the channel. A
    // descriptor that is not one is a defect of whoever started this.
    int handoffFd = -1;
    if (parser.isSet(base::setup_handoff::kHandoffFdOption)) {
        const std::optional<int> fd =
                setup::SessionHandoffClient::adoptDescriptor(parser.value(base::setup_handoff::kHandoffFdOption));
        if (!fd) {
            std::fprintf(stderr, "tilanux-setup-assistant: --%s is not a handoff channel\n",
                         base::setup_handoff::kHandoffFdOption);
            return 1;
        }
        handoffFd = *fd;
    }

    // Ending the assistant with a signal quits the loop, so the window goes
    // and wipes the password it holds (Requirement 16.7). Blocked before any
    // thread starts, so the signals reach the descriptor.
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGTERM);
    sigaddset(&signals, SIGHUP);
    sigaddset(&signals, SIGINT);
    sigprocmask(SIG_BLOCK, &signals, nullptr);

    ui::Application app(argc, argv);
    // The Setup shell hosts this window; the id matches the executable and
    // the desktop entry.
    app.setApplicationId("tilanux-setup-assistant");
    i18n::setDomain("tilanux-setup-assistant");

    const int signalFd = signalfd(-1, &signals, SFD_NONBLOCK | SFD_CLOEXEC);
    if (signalFd < 0) {
        std::perror("tilanux-setup-assistant: signalfd");
        return 1;
    }
    const int signalWatch = app.loop().watch(signalFd, EPOLLIN, [&app, signalFd](uint32_t) {
        signalfd_siginfo info;
        while (::read(signalFd, &info, sizeof(info)) == ssize_t(sizeof(info))) {
        }
        app.quit(1);
    });

    int result = 0;
    {
        // The display manager, which alone can read the root-only setup
        // state, passes the installer's hints in the setup session's
        // environment.
        setup::SetupAssistantWindow window(setup::readOfferedLanguages(), setup::hintsFromEnvironment(), handoffFd);
        window.activateWindow();
        result = app.run();
    }
    app.loop().unwatch(signalWatch);
    ::close(signalFd);
    return result;
}
