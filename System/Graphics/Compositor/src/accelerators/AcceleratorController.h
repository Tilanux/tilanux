// Copyright 2012 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE.chromium file.
//
// Upstream: chromium/src/ash/accelerators/accelerator_controller_impl.h
// Revision: 8abbac30b9cf2fe976422c58c000c94685648b65
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_ACCELERATORS_ACCELERATOR_CONTROLLER_H_
#define TILANUX_ACCELERATORS_ACCELERATOR_CONTROLLER_H_

#include <functional>
#include <memory>
#include <set>
#include <vector>

#include "accelerators/Accelerator.h"
#include "accelerators/AcceleratorActions.h"
#include "accelerators/AcceleratorCommands.h"
#include "accelerators/AcceleratorLaunchpadStateMachine.h"
#include "accelerators/AcceleratorManager.h"
#include "accelerators/AcceleratorHistory.h"
#include "base/Signal.h"

namespace tilanux::accelerators {

class AcceleratorConfiguration;

class AcceleratorController : public AcceleratorTarget
{

public:
    // `anyKeysPressed` feeds the launchpad state machine.
    AcceleratorController(AcceleratorConfiguration *configuration, const CommandContext &context,
                          std::function<bool()> anyKeysPressed);
    ~AcceleratorController() override;

    enum class Restriction {
        None,
        PreventProcessing,
        PreventProcessingAndPropagation,
    };

    // True once a target handled it.
    bool process(const Accelerator &accelerator);

    bool isReserved(const Accelerator &accelerator) const;

    bool isPreferred(const Accelerator &accelerator) const;

    bool isRepeatable(const Accelerator &accelerator) const;

    bool performActionIfEnabled(AcceleratorAction action, const Accelerator &accelerator);

    // Under the same restrictions as a key bound to `action`.
    bool performActionWithoutKey(AcceleratorAction action);

    bool doesAcceleratorMatchAction(const Accelerator &accelerator,
                                    AcceleratorAction action) const;

    // Punctuation keys are looked up by position on non-US layouts.
    void setUsePositionalLookup(bool use);

    // While set, nothing is processed.
    void setPreventProcessingAccelerators(bool prevent);
    bool shouldPreventProcessingAccelerators() const { return m_preventProcessing; }

    // Notification banners belong to the desktop: taken only while the
    // delegate reports it available.
    std::function<void()> focusNotification;
    std::function<void()> focusMenu;
    // Null takes F10 whenever focusMenu is set; false leaves it to the window.
    std::function<bool()> canFocusMenu;

    AcceleratorHistory *history() { return &m_history; }

    AcceleratorLaunchpadStateMachine *launchpadStateMachine() { return &m_launchpadStateMachine; }

    bool acceleratorPressed(const Accelerator &accelerator) override;
    bool canHandleAccelerators() const override { return true; }

private:
    void init();
    void registerAccelerators(std::vector<Accelerator> accelerators);
    void onAcceleratorsUpdated();

    bool canPerformAction(AcceleratorAction action, const Accelerator &accelerator) const;
    void performAction(AcceleratorAction action, const Accelerator &accelerator);
    Restriction acceleratorProcessingRestriction(AcceleratorAction action) const;

    AcceleratorManager m_manager;
    AcceleratorHistory m_history;
    AcceleratorLaunchpadStateMachine m_launchpadStateMachine;
    AcceleratorConfiguration *m_configuration = nullptr;
    CommandContext m_context;

    std::set<AcceleratorAction> m_actionsAllowedAtLockScreen;
    std::set<AcceleratorAction> m_preferredActions;
    std::set<AcceleratorAction> m_reservedActions;
    std::set<AcceleratorAction> m_actionsNeedingWindow;
    std::set<AcceleratorAction> m_actionsBlockedInOverview;
    std::set<AcceleratorAction> m_repeatableActions;

    bool m_preventProcessing = false;
    base::Subscription m_configurationUpdates;
};

} // namespace tilanux::accelerators

#endif // TILANUX_ACCELERATORS_ACCELERATOR_CONTROLLER_H_
