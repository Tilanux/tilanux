// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include "operations/operationmanager.h"

#include <algorithm>

#include "base/logging.h"

using namespace tilanux::base;

namespace store {

static LogCategory& operationsLog()
{
    static LogCategory category("store-operations");
    return category;
}

// The finished tasks the list keeps; the oldest beyond this many are
// pruned, never a queued or running one.
static constexpr size_t kFinishedKeepCount = 24;

OperationManager::OperationManager(Catalog* catalog, FlatpakWorker* flatpak)
    : m_catalog(catalog)
    , m_flatpak(flatpak)
{
}

uint64_t OperationManager::enqueue(Task task)
{
    // One operation per application at a time: a second request for the
    // same record replaces a queued one, and never duplicates a running
    // one.
    for (Task& queued : m_tasks) {
        if (queued.recordId == task.recordId && queued.state == Task::State::Queued
            && queued.kind == task.kind) {
            task.id = ++m_lastId;
            queued = std::move(task);
            queued.state = Task::State::Queued;
            changed.emit();
            runNext();
            return queued.id;
        }
    }
    task.id = ++m_lastId;
    m_tasks.push_back(std::move(task));
    const uint64_t id = m_tasks.back().id;
    changed.emit();
    runNext();
    return id;
}

size_t OperationManager::indexOf(uint64_t id) const
{
    for (size_t i = 0; i < m_tasks.size(); ++i) {
        if (m_tasks[i].id == id)
            return i;
    }
    return SIZE_MAX;
}

const OperationManager::Task* OperationManager::task(uint64_t id) const
{
    const size_t index = indexOf(id);
    return index == SIZE_MAX ? nullptr : &m_tasks[index];
}

void OperationManager::cancel(uint64_t id)
{
    const size_t index = indexOf(id);
    if (index == SIZE_MAX)
        return;
    Task& task = m_tasks[index];
    if (task.state == Task::State::Queued) {
        task.state = Task::State::Cancelled;
        task.status = "cancelled";
        changed.emit();
        finished.emit(id);
        return;
    }
    if (task.state != Task::State::Running)
        return;
    // The running task of a lane is cancelled through its backend; the
    // backend's answer ends the task, so nothing more happens here.
    if (id == m_nativeTaskId) {
        if (m_native)
            m_native->cancel();
        return;
    }
    if (id == m_flatpakTaskId) {
        m_flatpak->cancel();
        return;
    }
}

uint64_t OperationManager::retry(uint64_t id)
{
    const size_t index = indexOf(id);
    if (index == SIZE_MAX)
        return 0;
    const Task& ended = m_tasks[index];
    if (ended.state != Task::State::Failed && ended.state != Task::State::Cancelled)
        return 0;
    // A retry of a file the page no longer holds still names its path;
    // a backend that cannot run it says so honestly.
    Task again;
    again.kind = ended.kind;
    again.recordId = ended.recordId;
    again.name = ended.name;
    again.detail = ended.detail;
    again.ids = ended.ids;
    again.path = ended.path;
    again.system = ended.system;
    return enqueue(std::move(again));
}

bool OperationManager::isBusy(const std::string& recordId) const
{
    for (const Task& task : m_tasks) {
        if (task.recordId == recordId
            && (task.state == Task::State::Queued || task.state == Task::State::Running))
            return true;
    }
    return false;
}

void OperationManager::runNext()
{
    if (m_nativeTaskId == 0) {
        for (Task& task : m_tasks) {
            if (task.state != Task::State::Queued)
                continue;
            switch (task.kind) {
            case Kind::InstallNative:
            case Kind::UpdateNative:
            case Kind::RemoveNative:
            case Kind::InstallLocalDeb:
                runNative(task);
                return;
            default:
                break;
            }
        }
    }
    if (m_flatpakTaskId == 0) {
        for (Task& task : m_tasks) {
            if (task.state != Task::State::Queued)
                continue;
            switch (task.kind) {
            case Kind::InstallFlatpak:
            case Kind::UpdateFlatpak:
            case Kind::RemoveFlatpak:
            case Kind::InstallFlatpakRef:
            case Kind::InstallFlatpakBundle:
                runFlatpak(task);
                return;
            default:
                break;
            }
        }
    }
}

void OperationManager::runNative(Task& task)
{
    const uint64_t id = task.id;
    m_nativeTaskId = id;
    task.state = Task::State::Running;
    task.progress = -1;
    task.status = "preparing";
    changed.emit();

    m_native = std::make_unique<tilanux::packagekit::Operation>();
    m_native->onChanged = [this, id] {
        if (!m_native)
            return;
        const size_t index = indexOf(id);
        if (index == SIZE_MAX)
            return;
        Task& running = m_tasks[index];
        switch (m_native->state()) {
        case tilanux::packagekit::Operation::State::Preparing:
            running.status = "preparing";
            break;
        case tilanux::packagekit::Operation::State::Downloading:
            running.status = "downloading";
            break;
        case tilanux::packagekit::Operation::State::Committing:
            running.status = "installing";
            break;
        default:
            break;
        }
        running.progress = m_native->progress();
        changed.emit();
    };
    m_native->onFinished = [this, id](const tilanux::packagekit::Operation::Result& result) {
        // The operation that answered is over; the lane is free before the
        // answer is applied so a task the answer enqueues can start.
        m_native.reset();
        m_nativeTaskId = 0;
        const bool success = result.success;
        const bool cancelled = result.cancelled;
        // The updated packages' own ask, when they made one: a logout or a
        // restart completes the update.
        if (result.requiredRestart >= tilanux::packagekit::kRestartSession) {
            const size_t index = indexOf(id);
            if (index != SIZE_MAX)
                m_tasks[index].restartRecommended = true;
        }
        // The authorization the user dismissed is neither a failure nor a
        // completion: nothing was changed, by the user's own choice, so the
        // task ends as cancelled rather than claiming it was done.
        if (result.errorCode == tilanux::packagekit::Transaction::kErrorNotAuthorized)
            taskFinished(id, false, "cancelled");
        else
            taskFinished(id, success || cancelled, result.error);
        // What is installed changed; the catalog follows its own answer.
        m_catalog->packageKit().load();
        runNext();
    };

    switch (task.kind) {
    case Kind::InstallNative:
        m_native->installPackages(task.ids);
        break;
    case Kind::UpdateNative:
        m_native->updatePackages(task.ids);
        break;
    case Kind::RemoveNative:
        // The dependencies a removal needs stay: the store's removal
        // dialog answered for them, and PackageKit refuses the rest.
        m_native->removePackages(task.ids, true, false);
        break;
    case Kind::InstallLocalDeb:
        // The one untrusted path: the user chose the file, the page warned
        // and they confirmed, and the daemon asks for its own authorization.
        m_native->installFiles({task.path}, false);
        break;
    default:
        break;
    }
}

void OperationManager::runFlatpak(Task& task)
{
    const uint64_t id = task.id;
    m_flatpakTaskId = id;
    task.state = Task::State::Running;
    task.progress = -1;
    task.status = "preparing";
    changed.emit();

    // The flatpak worker marshals its answers onto this loop; the watch
    // keeps a task's answer from touching the manager after the manager is
    // gone.
    const AsyncGuard::Watch watch = m_guard.watch();
    const auto onProgress = [this, watch, id](const FlatpakProgress& progress) {
        if (!watch.alive())
            return;
        const size_t index = indexOf(id);
        if (index == SIZE_MAX)
            return;
        Task& running = m_tasks[index];
        running.status = progress.status.empty() ? "downloading" : progress.status;
        running.progress = progress.percent;
        changed.emit();
    };
    const auto done = [this, watch, id](const std::string& error) {
        if (!watch.alive())
            return;
        m_flatpakTaskId = 0;
        taskFinished(id, error.empty() || error == "cancelled",
                     error == "cancelled" ? std::string() : error);
        // The installed Flatpaks and the launcher's entries follow.
        m_catalog->refreshInstalled();
        runNext();
    };

    switch (task.kind) {
    case Kind::InstallFlatpak: {
        // ids: the remote, then the ref.
        const std::string remote = task.ids.empty() ? std::string() : task.ids.front();
        std::vector<std::string> rest(task.ids.begin() + (task.ids.empty() ? 0 : 1), task.ids.end());
        const std::string ref = rest.empty() ? std::string() : rest.front();
        if (remote.empty() || ref.empty()) {
            m_flatpakTaskId = 0;
            taskFinished(id, false, "no source to install from");
            runNext();
            return;
        }
        m_flatpak->install(remote, ref, task.system, onProgress, done);
        break;
    }
    case Kind::UpdateFlatpak: {
        const std::string ref = task.ids.empty() ? std::string() : task.ids.front();
        if (ref.empty()) {
            m_flatpakTaskId = 0;
            taskFinished(id, false, "nothing to update");
            runNext();
            return;
        }
        m_flatpak->update(ref, task.system, onProgress, done);
        break;
    }
    case Kind::RemoveFlatpak: {
        const std::string ref = task.ids.empty() ? std::string() : task.ids.front();
        if (ref.empty()) {
            m_flatpakTaskId = 0;
            taskFinished(id, false, "nothing to remove");
            runNext();
            return;
        }
        m_flatpak->uninstall(ref, task.system, done);
        break;
    }
    case Kind::InstallFlatpakRef:
        m_flatpak->installRefFile(
                task.path, onProgress,
                [done](const std::string& error, const std::string&) { done(error); });
        break;
    case Kind::InstallFlatpakBundle:
        m_flatpak->installBundle(task.path, onProgress, done);
        break;
    default:
        break;
    }
}

void OperationManager::taskChanged()
{
    changed.emit();
}

void OperationManager::taskFinished(uint64_t id, bool success, const std::string& error)
{
    const size_t index = indexOf(id);
    if (index != SIZE_MAX) {
        Task& task = m_tasks[index];
        if (task.state == Task::State::Cancelled) {
            // Already reported.
        } else if (success && error.empty()) {
            task.state = Task::State::Done;
            task.progress = 100;
            task.status = "done";
        } else if (error == "cancelled") {
            task.state = Task::State::Cancelled;
            task.status = "cancelled";
        } else {
            task.state = Task::State::Failed;
            task.status = error.empty() ? "failed" : error;
            CF_WARNING(operationsLog()) << task.name << ": " << task.status;
        }
    }
    changed.emit();
    finished.emit(id);
    pruneFinished();
}

void OperationManager::pruneFinished()
{
    // The finished tasks stay listed until the page or the next run of the
    // store clears them; the list keeps a bounded number of them, dropping
    // the oldest first. A queued or running task is never dropped, and the
    // stable ids mean nothing that holds one is moved by the pruning.
    size_t finishedCount = 0;
    for (const Task& task : m_tasks) {
        if (task.state != Task::State::Queued && task.state != Task::State::Running)
            ++finishedCount;
    }
    if (finishedCount <= kFinishedKeepCount)
        return;
    size_t toDrop = finishedCount - kFinishedKeepCount;
    for (auto it = m_tasks.begin(); it != m_tasks.end() && toDrop > 0;) {
        if (it->state != Task::State::Queued && it->state != Task::State::Running) {
            it = m_tasks.erase(it);
            --toDrop;
        } else {
            ++it;
        }
    }
    changed.emit();
}

} // namespace store
