// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "backend/DisplaySeat.h"

#include "backend/drm/DRMBackend.h"
#include "backend/input/LibinputBackend.h"
#include "backend/session/LibseatSession.h"

namespace tilanux::backend {

DisplaySeat::DisplaySeat() = default;
DisplaySeat::~DisplaySeat() = default;

bool DisplaySeat::open(const std::string &device)
{
    if (m_session)
        return false;
    auto session = LibseatSession::create();
    if (!session)
        return false;
    auto drm = std::make_unique<DrmBackend>(session.get());
    if (!drm->open(device) || !drm->createOutputs() || !drm->initRenderer() || !drm->refreshDevices())
        return false;
    m_session = std::move(session);
    m_drm = std::move(drm);
    return true;
}

bool DisplaySeat::startInput(input::InputManager &manager)
{
    if (!m_session || m_input)
        return false;
    m_input = LibinputBackend::create(m_session.get(), &manager);
    return m_input != nullptr;
}

void DisplaySeat::setInputActive(bool active)
{
    if (m_input)
        m_input->setActive(active);
}

void DisplaySeat::stopInput()
{
    m_input.reset();
}

} // namespace tilanux::backend
