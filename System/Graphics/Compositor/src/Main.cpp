// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <csignal>
#include <memory>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <unistd.h>

#include "base/EventLoop.h"
#include "base/I18n.h"
#include "base/Locale.h"
#include "CompositorOptions.h"
#include "CompositorShell.h"
#include "runtime/Logging.h"
#include "runtime/MainLoop.h"
#include "runtime/MallocPolicy.h"
#include "runtime/ScopedFd.h"
#include "scene/Motion.h"

namespace {

// SIGHUP comes when the session leader exits; dying of it would skip the
// teardown that leaves the last frame on screen.
int createSignalFd()
{
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    sigaddset(&mask, SIGHUP);

    if (sigprocmask(SIG_BLOCK, &mask, nullptr) != 0)
        return -1;

    return signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC);
}

} // namespace

int main(int argc, char *argv[])
{
    tilanux::core::applyMallocPolicy();
    signal(SIGPIPE, SIG_IGN);
    // Set now, not only once the embedded toolkit sets it for the lock screen.
    tilanux::base::Locale::setProcessLocale();
    tilanux::i18n::setDomain("tilanux-compositor");
    const tilanux::ScopedFd signalFdOwner(createSignalFd());
    const int signalFd = signalFdOwner.get();
    // Outlives the shell, whose objects may watch, time or post on it.
    const tilanux::core::MainLoop mainLoop;

    auto options = tilanux::core::CompositorOptions::parse(argc, argv);
    if (!options)
        return 1;
    // Before anything is started: no child inherits the greeter socket.
    options->greeterSocket = tilanux::core::takeGreeterSocket();
    if (!options->logRules.empty())
        tilanux::core::setLoggingRules(options->logRules);
    tilanux::scene::motion::setDurationScale(options->animationDurationScale);

    auto shell = std::make_unique<tilanux::core::CompositorShell>(*options);
    if (!shell->init())
        return 1;

    int signalWatch = 0;
    if (signalFd >= 0) {
        signalWatch = mainLoop.loop().watch(signalFd, EPOLLIN, [&](uint32_t) {
            signalfd_siginfo info;
            while (read(signalFd, &info, sizeof(info)) == sizeof(info))
                ;
            CF_INFO(cfWayland) << "Shutting down";
            shell->stop();
            mainLoop.loop().quit();
        });
    } else {
        CF_WARNING(cfWayland) << "Failed to create signalfd; Ctrl-C will not shut down cleanly";
    }

    CF_INFO(cfWayland) << "tilanux-compositor started, WAYLAND_DISPLAY=" + shell->socketName();

    if (!shell->notifyReady())
        return 1;

    const int result = mainLoop.loop().run();
    shell.reset();

    if (signalWatch)
        mainLoop.loop().unwatch(signalWatch);
    return result;
}
