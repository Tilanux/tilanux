// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "base/async_guard.h"
#include "base/signal.h"
#include "backends/flatpakworker.h"
#include "catalog/catalog.h"
#include "tilanux/packagekit/operation.h"

namespace store {

// The operations the user asked for, run one native package operation and
// one Flatpak operation at a time -- each package system serializes its own
// work -- and reported together on the downloads page however the pages are
// navigated or the store is closed and opened again. Nothing runs as root:
// the native operations go through PackageKit and the session's polkit
// agent, the Flatpak ones through the Flatpak system helper's own
// authorization, which the same agent answers.
//
// Every task carries a stable id, assigned when it is queued and valid for
// the task's whole life: the pages follow, cancel and retry by it, and no
// bookkeeping of the manager -- the replacement of a queued task, the
// bounded pruning of finished ones -- ever moves a task under a callback
// that holds its id.
class OperationManager
{
public:
    OperationManager(Catalog* catalog, FlatpakWorker* flatpak);

    enum class Kind {
        InstallNative,
        UpdateNative,
        RemoveNative,
        // A local .deb the user was warned about and confirmed.
        InstallLocalDeb,
        InstallFlatpak,
        UpdateFlatpak,
        RemoveFlatpak,
        // A .flatpakref file's application.
        InstallFlatpakRef,
        // A .flatpak bundle file.
        InstallFlatpakBundle,
    };

    struct Task
    {
        // The stable identity, assigned by enqueue().
        uint64_t id = 0;
        Kind kind;
        // The catalog record the page showed, where one was.
        std::string recordId;
        std::string name;
        // What the row says under the name: the source, the version.
        std::string detail;
        // Native: the PackageKit package ids. Flatpak: the ref, with the
        // remote first for an installation. Local: the file paths.
        std::vector<std::string> ids;
        std::string path;
        // The Flatpak installation the ref belongs to.
        bool system = true;

        // Runtime state.
        enum class State {
            Queued,
            Running,
            Done,
            Failed,
            Cancelled,
        };
        State state = State::Queued;
        // While running and queued: 0 to 100, -1 unknown.
        int progress = -1;
        // Running, done or failed: what the operation is doing or how it
        // ended, in the backend's own words where it said them.
        std::string status;
        // A finished native update whose packages asked for a logout or a
        // restart.
        bool restartRecommended = false;
    };

    // Adds the task to its lane's queue and returns the task's stable id,
    // the identity the pages follow it by. A second task for the same
    // record replaces a still-queued one of the same kind; a running one is
    // never duplicated.
    uint64_t enqueue(Task task);
    // Stops the task where it is still safe to stop: a queued one is
    // dropped, a running one is cancelled through its backend. The task
    // ends Cancelled.
    void cancel(uint64_t id);
    // Re-runs a task that ended -- failed or cancelled -- as a new task
    // with a fresh id. Returns 0 when there is nothing to retry.
    uint64_t retry(uint64_t id);

    const std::vector<Task>& tasks() const { return m_tasks; }
    // The task of that id, or null once it is gone.
    const Task* task(uint64_t id) const;
    bool isBusy(const std::string& recordId) const;

    // Any task changed, on the loop's thread: state, progress or status.
    tilanux::base::Signal<> changed;
    // One task ended; its stable id.
    tilanux::base::Signal<uint64_t> finished;

private:
    size_t indexOf(uint64_t id) const;
    void runNext();
    void runNative(Task& task);
    void runFlatpak(Task& task);
    void taskChanged();
    void taskFinished(uint64_t id, bool success, const std::string& error);
    void pruneFinished();

    Catalog* m_catalog;
    FlatpakWorker* m_flatpak;
    std::vector<Task> m_tasks;
    uint64_t m_lastId = 0;
    // The running task of each lane, by id.
    uint64_t m_nativeTaskId = 0;
    uint64_t m_flatpakTaskId = 0;
    std::unique_ptr<tilanux::packagekit::Operation> m_native;
    // Expires first in the destructor, before the lanes and the flatpak
    // worker's marshalled answers could touch a dying manager.
    AsyncGuard m_guard;
    std::vector<tilanux::base::Subscription> m_subscriptions;
};

} // namespace store
