// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "tilanux/udisks/Backend.h"

#include "base/DBus.h"
#include "base/WeakPtr.h"

#include <cstdint>
#include <map>
#include <vector>

namespace udisks {

class Model;

// UDisks2 on the system bus: mirrors its objects into the model from
// GetManagedObjects and the ObjectManager and property signals, starts over
// when the service restarts, and makes the calls. Every call may ask the
// user for authorization through polkit.
class BusClient : public Backend
{
public:
    BusClient(Model& model, tilanux::base::dbus::Connection* bus);
    ~BusClient() override;

    BusClient(const BusClient&) = delete;
    BusClient& operator=(const BusClient&) = delete;

    void call(const Call& call, Done done) override;

private:
    void load();
    void loadManager();
    // Drops a finished call's slot once its callback has returned.
    void release(uint64_t call);

    Model& m_model;
    tilanux::base::dbus::Connection* m_bus;
    uint64_t m_generation = 0;
    uint64_t m_nextCall = 1;
    bool m_ownerKnown = false;
    std::map<uint64_t, tilanux::base::dbus::PendingCall> m_calls;
    std::vector<tilanux::base::dbus::Match> m_matches;
    tilanux::base::dbus::NameWatch m_ownerWatch;
    tilanux::base::WeakPtrFactory<BusClient> m_weakFactory{this};
};

} // namespace udisks
