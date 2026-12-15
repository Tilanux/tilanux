// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "AppRuntime.h"
#include "Applicationscope.h"
#include "Chromiumswitches.h"

#include "base/ApplicationBundle.h"
#include "base/ApplicationRegistry.h"
#include "base/EventLoop.h"
#include "base/File.h"
#include "base/Logging.h"
#include "base/Paths.h"
#include "base/Process.h"
#include <memory>
#include "base/Strings.h"
#include "common/DetachedProcess.h"
#include "common/LanguageEnvironment.h"
#include "common/ProxySettings.h"

#include <algorithm>
#include <filesystem>

#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

namespace base = tilanux::base;
namespace strings = tilanux::base::strings;
using namespace std::chrono_literals;

static const base::LogCategory kLog("tilanux.appruntime");

static constexpr auto kTerminateTimeout = 5000ms;
// Taken at start: once the session is gone we belong to whatever adopted us.
static const uint32_t kSessionPid = static_cast<uint32_t>(::getppid());

AppRuntime::AppRuntime()
{
    // Instances run in sessions of their own; their ends are polled for here.
    m_reaper.setInterval(2000ms);
    m_reaper.onTimeout = [this] {
        reap();
    };
}

tilanux::core::Environment AppRuntime::applicationEnvironment()
{
    tilanux::core::Environment environment = tilanux::core::processEnvironment();
    tilanux::core::language::apply(environment);
    tilanux::core::proxy::apply(environment);
    environment.erase("XDG_ACTIVATION_TOKEN");
    return environment;
}

uint32_t AppRuntime::launchApplication(const std::string &appId, const std::vector<std::string> &arguments,
                                       const std::string &activationToken)
{
    if (appId.empty())
        return 0;

    // Callers know an application either by its entry id or by the path of
    // the desktop file they read.
    base::ApplicationRegistry &registry = base::ApplicationRegistry::instance();
    auto entry = registry.byId(appId);
    if (!entry && appId.find('/') != std::string::npos) {
        entry = registry.byPath(appId);
        if (!entry)
            entry = registry.readBundle(appId);

        if (!entry) {
            // The file name up to its last dot.
            std::string name = std::filesystem::path(appId).filename().string();
            const size_t dot = name.rfind('.');
            if (dot != std::string::npos)
                name.resize(dot);
            entry = registry.byId(name);
        }
    }

    // While nothing runs bundles, a bundle has no command, or no entry until read.
    const bool bundle = entry ? entry->bundle : !base::bundle::bundlePath(appId).empty();
    if (bundle && !registry.runsBundles()) {
        if (offerBundleRunner)
            offerBundleRunner(entry ? entry->path : appId, activationToken);
        return 0;
    }

    if (!entry) {
        CF_WARNING(kLog) << "AppRuntime: no desktop entry for" << appId;
        return 0;
    }

    std::vector<std::string> command = entry->commandForArguments(arguments);
    if (command.empty())
        return 0;

    if (entry->terminal) {
        std::string terminal = base::paths::findExecutable("x-terminal-emulator");
        if (terminal.empty())
            terminal = base::paths::findExecutable("xterm");

        if (terminal.empty()) {
            CF_WARNING(kLog) << "AppRuntime: no terminal emulator for" << appId;
        } else {
            command.insert(command.begin(), {terminal, "-e"});
        }
    }

    return startProcess(entry->id, command, entry->workingDirectory, activationToken);
}

uint32_t AppRuntime::launchCommand(const std::string &appId, const std::vector<std::string> &command,
                                   const std::string &workingDirectory, const std::string &activationToken)
{
    if (command.empty() || command.front().empty())
        return 0;

    std::string id = appId;
    if (id.empty())
        id = std::filesystem::path(command.front()).filename().string();

    return startProcess(id, command, workingDirectory, activationToken);
}

uint32_t AppRuntime::startProcess(const std::string &appId, const std::vector<std::string> &command,
                                  const std::string &workingDirectory, const std::string &activationToken)
{
    tilanux::core::Environment environment = applicationEnvironment();
    const std::vector<std::string> arguments = withChromiumSwitches(command);
    if (!activationToken.empty())
        environment["XDG_ACTIVATION_TOKEN"] = activationToken;

    const pid_t started = tilanux::core::startDetached(arguments, workingDirectory, environment);
    if (started <= 0) {
        CF_WARNING(kLog) << "AppRuntime: failed to start" << strings::join(arguments, " ");
        return 0;
    }
    const uint32_t pid = static_cast<uint32_t>(started);

    // Only an id the registry knows names the scope: portals read the app id
    // back from it, and a bare executable name would pass for one.
    if (const auto entry = base::ApplicationRegistry::instance().byId(appId))
        ApplicationScope::adopt(entry->id, pid);
    m_instances[pid] = Instance{appId, startTime(pid)};

    if (!m_reaper.isActive())
        m_reaper.start();

    applicationLaunched.emit(appId, pid);

    return pid;
}

bool AppRuntime::quitApplication(const std::string &appId)
{
    if (appId.empty())
        return false;

    bool result = false;
    for (const uint32_t pid : pidsForApplication(appId))
        result |= terminate(pid);

    return result;
}

// Logout path: one call instead of one per application.
bool AppRuntime::quitAll()
{
    std::vector<uint32_t> pids;
    for (const auto &[pid, instance] : m_instances)
        pids.push_back(pid);

    bool result = false;
    for (const uint32_t pid : pids)
        result |= terminate(pid);

    // An application that moved to a scope of its own is no longer tracked;
    // the user manager stops every application scope, those included.
    ApplicationScope::stopAll();
    return result;
}

bool AppRuntime::quitByPid(uint32_t pid)
{
    return terminate(pid);
}

// The compositor has already ended the process itself; what is left is the
// rest of its application, such as helpers it started.
bool AppRuntime::forceQuitByPid(uint32_t pid)
{
    if (!isSafeTarget(pid))
        return false;
    // By the scope's name, not m_instances: a restarted runtime has lost the
    // applications started before it.
    return ApplicationScope::killAllOf(pid);
}

bool AppRuntime::terminate(uint32_t pid)
{
    if (!isSafeTarget(pid))
        return false;

    const auto process = std::make_shared<base::ProcessHandle>(static_cast<pid_t>(pid));
    if (!process->valid() || !isOwnedByUser(pid) || !isSafeTarget(pid))
        return false;
    const auto instance = m_instances.find(pid);
    if (instance != m_instances.end()
        && (!instance->second.startTime || instance->second.startTime != startTime(pid)))
        return false;

    if (!process->sendSignal(SIGTERM))
        return false;
    // The timer can outlive both the application and the numeric PID assignment.
    base::EventLoop::current()->startTimer(kTerminateTimeout, false, [process] {
        process->sendSignal(SIGKILL);
    });

    if (!m_reaper.isActive())
        m_reaper.start();

    return true;
}

bool AppRuntime::isRunning(const std::string &appId) const
{
    return !pidsForApplication(appId).empty();
}

std::vector<std::string> AppRuntime::runningApplications() const
{
    std::vector<std::string> result;
    for (const auto &[pid, instance] : m_instances) {
        if (!instance.startTime || startTime(pid) != instance.startTime)
            continue;
        if (std::find(result.begin(), result.end(), instance.appId) == result.end())
            result.push_back(instance.appId);
    }
    return result;
}

std::vector<uint32_t> AppRuntime::pidsForApplication(const std::string &appId) const
{
    std::vector<uint32_t> result;
    for (const auto &[pid, instance] : m_instances) {
        if (instance.appId == appId && instance.startTime && startTime(pid) == instance.startTime)
            result.push_back(pid);
    }
    return result;
}

void AppRuntime::reap()
{
    std::vector<uint32_t> pids;
    for (const auto &[pid, instance] : m_instances)
        pids.push_back(pid);

    for (const uint32_t pid : pids) {
        const Instance instance = m_instances[pid];

        // A live pid that no longer belongs to the process we started has
        // been recycled: the instance is gone all the same. An unknown start
        // time only leaves liveness to go by.
        if (isAlive(pid) && (instance.startTime == 0 || startTime(pid) == instance.startTime))
            continue;

        m_instances.erase(pid);
        applicationQuit.emit(instance.appId, pid);
    }

    if (m_instances.empty())
        m_reaper.stop();
}

bool AppRuntime::isAlive(uint32_t pid)
{
    if (pid == 0)
        return false;

    // The runtime collects its children as they end, so a live pid is never
    // a zombie here.
    return ::kill(static_cast<pid_t>(pid), 0) == 0 || errno == EPERM;
}

bool AppRuntime::isSafeTarget(uint32_t pid)
{
    if (pid <= 1)
        return false;

    // Refuse anything that would take the session down with the application,
    // including the session's own components: they are its children, as we are.
    return pid != static_cast<uint32_t>(::getpid())
        && pid != static_cast<uint32_t>(::getpgrp())
        && pid != static_cast<uint32_t>(::getsid(0))
        && parentPid(pid) != kSessionPid;
}

// The fields after comm, which is parenthesised and may itself contain spaces;
// index 0 is field 3.
static std::vector<std::string> statFields(uint32_t pid)
{
    const auto stat = base::file::read("/proc/" + std::to_string(pid) + "/stat");
    if (!stat)
        return {};

    const std::string line = stat->substr(0, stat->find('\n'));
    const size_t commEnd = line.rfind(')');
    if (commEnd == std::string::npos || commEnd + 2 > line.size())
        return {};

    return strings::splitWhitespace(line.substr(commEnd + 2));
}

// Field 4 of /proc/pid/stat.
uint32_t AppRuntime::parentPid(uint32_t pid)
{
    const std::vector<std::string> fields = statFields(pid);
    return fields.size() < 2 ? 0 : strings::toNumber<uint32_t>(fields.at(1)).value_or(0);
}

// Field 22 of /proc/pid/stat, in clock ticks since boot.
uint64_t AppRuntime::startTime(uint32_t pid)
{
    const std::vector<std::string> fields = statFields(pid);
    // stat field 22 is the 20th one after comm.
    if (fields.size() < 20)
        return 0;

    return strings::toNumber<uint64_t>(fields.at(19)).value_or(0);
}

bool AppRuntime::isOwnedByUser(uint32_t pid)
{
    struct stat info {};
    return ::stat(("/proc/" + std::to_string(pid)).c_str(), &info) == 0 && info.st_uid == ::getuid();
}
