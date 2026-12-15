// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "device_session.h"

using namespace tilanux::base;

namespace tilanux::fprint {

Failure failureFromError(const dbus::Error& error)
{
    if (error.name.ends_with(".PermissionDenied"))
        return Failure::NotAuthorized;
    if (error.name.ends_with(".AlreadyInUse"))
        return Failure::InUse;
    return Failure::Failed;
}

void releaseDevice(const dbus::Proxy& device, bool enrolling)
{
    // Two calls whose replies nobody waits for. The bus delivers a
    // connection's messages to their destination in order, so the device
    // has stopped enrolling before it releases, and no reply ever needs to
    // be awaited: the answer of an awaited EnrollStop would only decide
    // whether Release is sent, and it is sent either way. The previous
    // form kept its own pending call alive for an answer that outlives its
    // caller -- a cycle of the slot holding the callback that holds the
    // slot, pinning the bus with it whenever the connection ended before
    // the answer came, which the sanitizer runs see as exactly that leak.
    if (enrolling)
        device.send("EnrollStop");
    device.send("Release");
}

} // namespace tilanux::fprint
