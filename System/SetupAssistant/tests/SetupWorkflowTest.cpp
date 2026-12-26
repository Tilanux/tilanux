// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Unit tests for the step order of first-boot setup: the order of the steps,
// the network step's condition, continuing without a network, and Back.

#include <gtest/gtest.h>

#include <vector>

#include "SetupWorkflow.h"

using namespace tilanux::setup;

namespace {

// The steps Continue visits from the first, each ending as applied, or, on
// the network step, without a connection.
std::vector<SetupStep> walk(SetupWorkflow workflow, StepOutcome networkOutcome)
{
    std::vector<SetupStep> steps {workflow.step()};
    while (workflow.advance(workflow.step() == SetupStep::Network ? networkOutcome : StepOutcome::Applied))
        steps.push_back(workflow.step());
    return steps;
}

} // namespace

TEST(SetupWorkflowTest, WithANetworkDeviceEveryStepIsPresentedInOrder)
{
    const std::vector<SetupStep> expected {SetupStep::Language, SetupStep::Region,     SetupStep::Network,
                                           SetupStep::Account,  SetupStep::DateTime,   SetupStep::Appearance,
                                           SetupStep::Final};
    EXPECT_EQ(walk(SetupWorkflow(NetworkDevices::Present), StepOutcome::Applied), expected);
    EXPECT_EQ(SetupWorkflow(NetworkDevices::Present).count(), 7);
}

TEST(SetupWorkflowTest, WithoutANetworkDeviceTheNetworkStepIsOmitted)
{
    const std::vector<SetupStep> expected {SetupStep::Language, SetupStep::Region,     SetupStep::Account,
                                           SetupStep::DateTime, SetupStep::Appearance, SetupStep::Final};
    SetupWorkflow workflow(NetworkDevices::Absent);
    EXPECT_FALSE(workflow.shows(SetupStep::Network));
    EXPECT_EQ(walk(workflow, StepOutcome::Applied), expected);
    EXPECT_EQ(workflow.count(), 6);
}

TEST(SetupWorkflowTest, ContinuingWithoutANetworkProceedsToTheAccount)
{
    SetupWorkflow workflow(NetworkDevices::Present);
    ASSERT_TRUE(workflow.advance(StepOutcome::Applied));
    ASSERT_TRUE(workflow.advance(StepOutcome::Applied));
    ASSERT_EQ(workflow.step(), SetupStep::Network);
    EXPECT_TRUE(workflow.advance(StepOutcome::ContinuedWithoutNetwork));
    EXPECT_EQ(workflow.step(), SetupStep::Account);
}

TEST(SetupWorkflowTest, OnlyTheNetworkStepCanBeLeftWithoutAConnection)
{
    SetupWorkflow workflow(NetworkDevices::Present);
    EXPECT_FALSE(workflow.advance(StepOutcome::ContinuedWithoutNetwork));
    EXPECT_EQ(workflow.step(), SetupStep::Language);
}

TEST(SetupWorkflowTest, TheFinalStepDoesNotMoveOn)
{
    SetupWorkflow workflow(NetworkDevices::Absent);
    while (workflow.advance(StepOutcome::Applied)) {
    }
    EXPECT_EQ(workflow.step(), SetupStep::Final);
    EXPECT_FALSE(workflow.next());
    EXPECT_FALSE(workflow.advance(StepOutcome::Applied));
    EXPECT_EQ(workflow.step(), SetupStep::Final);
    EXPECT_EQ(workflow.position(), workflow.count() - 1);
}

TEST(SetupWorkflowTest, BackReturnsThroughTheShownStepsOnly)
{
    SetupWorkflow workflow(NetworkDevices::Absent);
    EXPECT_FALSE(workflow.back());
    EXPECT_EQ(workflow.step(), SetupStep::Language);
    ASSERT_TRUE(workflow.advance(StepOutcome::Applied));
    ASSERT_TRUE(workflow.advance(StepOutcome::Applied));
    ASSERT_EQ(workflow.step(), SetupStep::Account);
    EXPECT_EQ(workflow.position(), 2);
    EXPECT_EQ(workflow.previous(), SetupStep::Region);
    EXPECT_TRUE(workflow.back());
    EXPECT_EQ(workflow.step(), SetupStep::Region);
    EXPECT_TRUE(workflow.back());
    EXPECT_EQ(workflow.step(), SetupStep::Language);
    EXPECT_EQ(workflow.position(), 0);
}

TEST(SetupWorkflowTest, ADeviceThatAppearsAddsTheNetworkStep)
{
    SetupWorkflow workflow(NetworkDevices::Absent);
    ASSERT_TRUE(workflow.advance(StepOutcome::Applied));
    EXPECT_EQ(workflow.next(), SetupStep::Account);
    workflow.setNetworkDevices(NetworkDevices::Present);
    EXPECT_EQ(workflow.next(), SetupStep::Network);
    EXPECT_TRUE(workflow.advance(StepOutcome::Applied));
    EXPECT_EQ(workflow.step(), SetupStep::Network);
}

TEST(SetupWorkflowTest, ANetworkStepThatLosesItsDeviceStaysUntilLeft)
{
    SetupWorkflow workflow(NetworkDevices::Present);
    ASSERT_TRUE(workflow.advance(StepOutcome::Applied));
    ASSERT_TRUE(workflow.advance(StepOutcome::Applied));
    ASSERT_EQ(workflow.step(), SetupStep::Network);
    workflow.setNetworkDevices(NetworkDevices::Absent);
    EXPECT_EQ(workflow.step(), SetupStep::Network);
    EXPECT_TRUE(workflow.advance(StepOutcome::ContinuedWithoutNetwork));
    EXPECT_EQ(workflow.step(), SetupStep::Account);
    // Once left, the omitted step is not returned to.
    EXPECT_TRUE(workflow.back());
    EXPECT_EQ(workflow.step(), SetupStep::Region);
}
