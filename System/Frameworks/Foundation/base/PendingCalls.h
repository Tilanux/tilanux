// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_BASE_PENDING_CALLS_H_
#define TILANUX_BASE_PENDING_CALLS_H_

#include <functional>
#include <list>
#include <memory>
#include <utility>

#include "base/DBus.h"

namespace tilanux::base {

// Pending replies are dropped with the owner, so none reaches a destroyed
// object.
class PendingCalls
{
public:
    // A failed send can complete inline. The callback may destroy the owner.
    using Start = std::function<base::dbus::PendingCall(std::function<void()> finished)>;

    PendingCalls() = default;
    PendingCalls(const PendingCalls&) = delete;
    PendingCalls& operator=(const PendingCalls&) = delete;

    void track(const Start &start)
    {
        auto calls = m_calls;
        const auto call = calls->emplace(calls->end());
        auto pending = start([weak = std::weak_ptr<Calls>(calls), call] {
            if (auto active = weak.lock()) {
                if (call->kept)
                    active->erase(call);
                else
                    call->finished = true;
            }
        });
        if (call->finished) {
            calls->erase(call);
            return;
        }
        call->pending = std::move(pending);
        call->kept = true;
    }

private:
    struct Call {
        base::dbus::PendingCall pending;
        bool kept = false;
        bool finished = false;
    };

    using Calls = std::list<Call>;
    std::shared_ptr<Calls> m_calls = std::make_shared<Calls>();
};

} // namespace tilanux::base

#endif // TILANUX_BASE_PENDING_CALLS_H_
