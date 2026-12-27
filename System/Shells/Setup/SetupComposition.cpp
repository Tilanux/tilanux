// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Shells/Setup/SetupComposition.h"

#include <utility>

#include "base/Logging.h"
#include "scene/WindowAnimation.h"
#include "Shells/Hosting/Shell.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

namespace tilanux::shell {

namespace {

const base::LogCategory cfSetup("tilanux.shell.setup");

constexpr char kServices[] = "org.tilanux.Services";
constexpr char kSession[] = "org.tilanux.Session";

} // namespace

SetupComposition::SetupComposition(Shell &shell, std::string greeterSocket)
    : m_handoff(std::move(greeterSocket))
    , m_session(shell.bus(), kSession, "/Session", kSession)
{
    if (wm::WindowManager *manager = shell.windowManager()) {
        m_windowManager = manager;
        m_subscriptions.push_back(manager->windowAdded.connect([this](wm::Window *window) { windowAdded(window); }));
        // The assistant may already be mapped when the composition is built.
        for (wm::Window *window : manager->windows())
            windowAdded(window);
        // Setup ends by completing, never by closing the assistant's window:
        // a restart or shut down asks the other applications to quit and
        // ends the assistant with the session, which resumes setup at the
        // next start (Requirement 13.6).
        manager->setSessionWindows([this](const wm::Window *window) {
            const std::optional<ProcessIdentity> &assistant = m_assistant.identity();
            return assistant && assistant->matches(window->processId());
        });
    }
    m_assistant.onHandoffRequested = [this](const std::string &userName, auth::Secret password,
                                            SetupAssistantProcess::Reply reply) {
        handOff(userName, std::move(password), std::move(reply));
    };
    // The assistant starts once the services daemon is up, and the session
    // manager restarts that one; without a session bus there is neither.
    if (base::dbus::Connection *bus = shell.bus()) {
        m_services = bus->watchName(kServices, [this](const std::string &owner) {
            if (owner.empty())
                return;
            m_services = {};
            m_assistant.start();
        });
    } else {
        CF_CRITICAL(cfSetup) << "No session bus; the Setup Assistant is not started";
    }
}

SetupComposition::~SetupComposition()
{
    if (m_windowManager)
        m_windowManager->setSessionWindows({});
    m_services = {};
    m_subscriptions.clear();
    m_assistant.onHandoffRequested = {};
}

void SetupComposition::windowAdded(wm::Window *window)
{
    if (m_ready || !window || window->isShellWindow() || window->isPopup() || window->transientParent()
        || window->role() != wm::WindowRole::Normal || !window->targetVisibility())
        return;
    // Only the assistant this composition started lifts the startup cover.
    const std::optional<ProcessIdentity> &assistant = m_assistant.identity();
    if (!assistant || !assistant->matches(window->processId()))
        return;
    // The startup cover fades in the whole scene; skip the window's own open
    // animation so a transparent frame is not snapshotted into it.
    if (auto *animation = dynamic_cast<scene::WindowAnimation *>(window->node()))
        animation->skip(scene::WindowAnimation::Type::Open);
    m_ready = true;
    readinessChanged();
}

void SetupComposition::handOff(const std::string &userName, auth::Secret password,
                               SetupAssistantProcess::Reply reply)
{
    // Whatever the outcome, the assistant is not started again: setup ends
    // with this request.
    m_assistant.setHandoffRequested();
    m_handoff.handOff(userName, std::move(password),
                      [this, reply = std::move(reply)](bool sessionStarted, const std::string &description) {
                          reply(sessionStarted, description);
                          if (!sessionStarted)
                              handoffFailed(description);
                      });
}

void SetupComposition::handoffFailed(const std::string &description)
{
    // The setup session ends, and the display manager decides what follows
    // it from the setup state, as at every start: the login screen once
    // CompleteSetup removed the state (Requirement 16.6), the setup session
    // again while setup is pending. A failure the display manager saw ends
    // the session from there as well; one it never saw, as when its greeter
    // socket cannot be reached, ends it only from here.
    CF_WARNING(cfSetup) << "The session handoff failed:" << description << "- ending the setup session";
    if (!m_session.send("logout"))
        CF_CRITICAL(cfSetup) << "Cannot ask the session manager to end the setup session";
}

} // namespace tilanux::shell
