// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "SetupCompletion.h"

#include "base/I18n.h"

#include <utility>

using tilanux::i18n::tr;

namespace tilanux::setup {

std::optional<SetupStep> stepBlockingCompletion(const SetupProgress& progress, const SetupWorkflow& workflow)
{
    const SetupStep resume = resumeStep(progress, workflow);
    if (resume != SetupStep::Final)
        return resume;
    // The progress file never records the account step without a uid; the
    // record is checked here as well, as completion rests on it.
    if (!progress.account || !progress.account->uid)
        return SetupStep::Account;
    return std::nullopt;
}

DisplayManagerCompletion::DisplayManagerCompletion(base::dbus::Connection* systemBus)
    : m_displayManager(systemBus, "org.tilanux.DisplayManager", "/org/tilanux/DisplayManager",
                       "org.tilanux.DisplayManager")
{
}

DisplayManagerCompletion::~DisplayManagerCompletion() = default;

void DisplayManagerCompletion::request(Done done)
{
    m_pending.reset();
    if (!m_displayManager.connection()) {
        done(tr("The system bus cannot be reached, so setup cannot be completed."));
        return;
    }
    // The reply comes from the event loop, or at once for a call that cannot
    // be sent; the pending call is dropped, and the reply with it, when this
    // goes or asks again.
    m_pending = m_displayManager.callAsync("CompleteSetup", [done = std::move(done)](const base::dbus::Reply& reply) {
        if (reply.isError())
            done(reply.error().message.empty() ? reply.error().name : reply.error().message);
        else
            done({});
    });
}

} // namespace tilanux::setup
