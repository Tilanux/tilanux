// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <set>
#include <vector>

#include "backends/flatpakworker.h"
#include "catalog/catalog.h"
#include "operations/operationmanager.h"
#include "ui/application.h"
#include "ui/test_driver.h"

using namespace store;
using tilanux::ui::TestDriver;

namespace {

// One installable task of the Flatpak lane, against a remote no machine
// has: it ends quickly and honestly -- a failure that says the remote is
// not known -- which is exactly what these tests need: real answers
// through the real worker, without depending on any machine's remotes.
OperationManager::Task flatpakTask(const std::string& record, const std::string& suffix)
{
    OperationManager::Task task;
    task.kind = OperationManager::Kind::InstallFlatpak;
    task.recordId = record;
    task.name = "Test " + suffix;
    task.ids = {"no-such-remote", "app/org.example.Nothing/x86_64/stable"};
    task.system = true;
    return task;
}

// Waits until every task the manager holds has ended.
bool allEnded(OperationManager& operations)
{
    return TestDriver::waitFor([&] {
        for (const OperationManager::Task& task : operations.tasks()) {
            if (task.state == OperationManager::Task::State::Queued
                || task.state == OperationManager::Task::State::Running)
                return false;
        }
        return true;
    }, std::chrono::milliseconds(15000));
}

} // namespace

// The stable identity: every task the manager queued keeps its id for its
// whole life, whatever the manager does underneath -- the replacement of a
// queued request, the bounded pruning of finished tasks. This is the
// identity the pages cancel and retry by; before it existed, the pages
// followed vector positions that the pruning moved, and a cancel could
// land on the wrong task.
TEST(OperationManagerTest, IdsStayValidAcrossTheTasksLife)
{
    auto flatpak = std::make_unique<FlatpakWorker>(&tilanux::ui::Application::instance()->loop());
    auto catalog = std::make_unique<Catalog>(&tilanux::ui::Application::instance()->loop(),
                                             tilanux::base::dbus::Connection::system(), flatpak.get());
    auto operations = std::make_unique<OperationManager>(catalog.get(), flatpak.get());

    std::vector<uint64_t> ids;
    for (int i = 0; i < 30; ++i)
        ids.push_back(operations->enqueue(flatpakTask("record-" + std::to_string(i),
                                                      std::to_string(i))));

    // Every id unique; every task resolvable by it while it lives.
    std::set<uint64_t> unique(ids.begin(), ids.end());
    EXPECT_EQ(unique.size(), ids.size());
    for (const uint64_t id : ids)
        ASSERT_TRUE(operations->task(id)) << "a queued task was not found by its id";

    ASSERT_TRUE(allEnded(*operations)) << "the tasks did not end";

    // The finished list is bounded: the oldest beyond the bound are gone,
    // the newest are still found by the ids the pages hold.
    EXPECT_LE(operations->tasks().size(), 24u);
    for (size_t i = 6; i < ids.size(); ++i) {
        const OperationManager::Task* task = operations->task(ids[i]);
        ASSERT_TRUE(task) << "a retained task was not found by its id";
        EXPECT_EQ(task->id, ids[i]);
    }
    for (size_t i = 0; i < 6 && i < ids.size(); ++i)
        EXPECT_FALSE(operations->task(ids[i])) << "a pruned task answered by its id";
}

// A queued task the user cancels ends cancelled, without disturbing the
// running one of its lane.
TEST(OperationManagerTest, CancelledQueuedTaskEndsCancelled)
{
    auto flatpak = std::make_unique<FlatpakWorker>(&tilanux::ui::Application::instance()->loop());
    auto catalog = std::make_unique<Catalog>(&tilanux::ui::Application::instance()->loop(),
                                             tilanux::base::dbus::Connection::system(), flatpak.get());
    auto operations = std::make_unique<OperationManager>(catalog.get(), flatpak.get());

    const uint64_t first = operations->enqueue(flatpakTask("first", "first"));
    // The lane runs one at a time; the second waits its turn.
    const uint64_t second = operations->enqueue(flatpakTask("second", "second"));
    const OperationManager::Task* queued = operations->task(second);
    ASSERT_TRUE(queued);
    if (queued->state == OperationManager::Task::State::Queued) {
        operations->cancel(second);
        const OperationManager::Task* cancelled = operations->task(second);
        ASSERT_TRUE(cancelled);
        EXPECT_EQ(cancelled->state, OperationManager::Task::State::Cancelled);
        // Cancelling the queued one leaves the running one alone.
        const OperationManager::Task* running = operations->task(first);
        ASSERT_TRUE(running);
        EXPECT_NE(running->state, OperationManager::Task::State::Cancelled);
    }

    ASSERT_TRUE(allEnded(*operations)) << "the tasks did not end";
    const OperationManager::Task* ended = operations->task(second);
    ASSERT_TRUE(ended);
    EXPECT_EQ(ended->state, OperationManager::Task::State::Cancelled);
}

// A failed task retries as a new task with its own id.
TEST(OperationManagerTest, RetryEndsAsANewTask)
{
    auto flatpak = std::make_unique<FlatpakWorker>(&tilanux::ui::Application::instance()->loop());
    auto catalog = std::make_unique<Catalog>(&tilanux::ui::Application::instance()->loop(),
                                             tilanux::base::dbus::Connection::system(), flatpak.get());
    auto operations = std::make_unique<OperationManager>(catalog.get(), flatpak.get());

    const uint64_t failed = operations->enqueue(flatpakTask("retry-me", "retry"));
    ASSERT_TRUE(allEnded(*operations)) << "the task did not end";
    // The fields read before the retry: the task pointer the manager hands
    // out is valid until the next enqueue, and the retry adds a task.
    const OperationManager::Task* ended = operations->task(failed);
    ASSERT_TRUE(ended);
    ASSERT_EQ(ended->state, OperationManager::Task::State::Failed);
    const std::string endedRecord = ended->recordId;

    const uint64_t again = operations->retry(failed);
    EXPECT_NE(again, 0u);
    EXPECT_NE(again, failed);
    const OperationManager::Task* retried = operations->task(again);
    ASSERT_TRUE(retried);
    EXPECT_EQ(retried->recordId, endedRecord);
    ASSERT_TRUE(allEnded(*operations)) << "the retried task did not end";
    EXPECT_EQ(operations->task(again)->state, OperationManager::Task::State::Failed);
}

// A second request for the same record replaces the queued one; the busy
// state of the record is one task, never two.
TEST(OperationManagerTest, SecondRequestReplacesTheQueuedTask)
{
    auto flatpak = std::make_unique<FlatpakWorker>(&tilanux::ui::Application::instance()->loop());
    auto catalog = std::make_unique<Catalog>(&tilanux::ui::Application::instance()->loop(),
                                             tilanux::base::dbus::Connection::system(), flatpak.get());
    auto operations = std::make_unique<OperationManager>(catalog.get(), flatpak.get());

    // The lane's first occupant holds the lane; the record's task waits.
    operations->enqueue(flatpakTask("occupant", "occupant"));
    const uint64_t first = operations->enqueue(flatpakTask("record", "one"));
    const OperationManager::Task* queued = operations->task(first);
    ASSERT_TRUE(queued);
    if (queued->state != OperationManager::Task::State::Queued)
        GTEST_SKIP() << "the lane answered before the replacement could be observed";

    const uint64_t second = operations->enqueue(flatpakTask("record", "two"));
    EXPECT_EQ(operations->tasks().size(), 2u);
    EXPECT_NE(second, first);
    // The replaced request is gone; the new one is what the record has.
    EXPECT_FALSE(operations->task(first));
    const OperationManager::Task* replacement = operations->task(second);
    ASSERT_TRUE(replacement);
    EXPECT_EQ(replacement->recordId, "record");
    EXPECT_EQ(replacement->name, "Test two");

    ASSERT_TRUE(allEnded(*operations)) << "the tasks did not end";
    // The record is busy no more.
    EXPECT_FALSE(operations->isBusy("record"));
}

// The shutdown itself: tasks running, answers on their way from the worker
// thread, and the whole store torn down underneath them. The answers that
// arrive after the teardown must be dropped, not delivered into freed
// objects -- under the sanitizers this is the test that proves it.
TEST(OperationManagerTest, ShutdownWithAnswersInFlightHurtsNothing)
{
    for (int round = 0; round < 3; ++round) {
        auto flatpak = std::make_unique<FlatpakWorker>(&tilanux::ui::Application::instance()->loop());
        auto catalog = std::make_unique<Catalog>(&tilanux::ui::Application::instance()->loop(),
                                                 tilanux::base::dbus::Connection::system(),
                                                 flatpak.get());
        auto operations = std::make_unique<OperationManager>(catalog.get(), flatpak.get());
        for (int i = 0; i < 8; ++i)
            operations->enqueue(flatpakTask("shutdown-" + std::to_string(round) + "-"
                                                + std::to_string(i),
                                            std::to_string(i)));
        // No waiting: the teardown happens with the lane occupied and the
        // answers in flight.
        operations.reset();
        catalog.reset();
        flatpak.reset();
        // The loop keeps turning: whatever the workers posted before their
        // threads ended is dispatched here, into a world without the
        // objects the answers were addressed to.
        for (int turn = 0; turn < 3; ++turn) {
            bool pumped = false;
            tilanux::ui::Application::instance()->loop().post([&] { pumped = true; });
            ASSERT_TRUE(TestDriver::waitFor([&] { return pumped; }, std::chrono::milliseconds(1000)))
                    << "the loop would not turn";
        }
    }
}
