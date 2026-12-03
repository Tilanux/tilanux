// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <atomic>
#include <memory>
#include <utility>

namespace store {

// The guard of an object whose asynchronous answers must never touch it
// after it is gone. The owner holds the guard; every callback an owner's
// request started captures a watch on it and returns early when the owner
// is dead. The watches keep the state alive themselves, so an answer that
// arrives after the owner's destruction reads a valid, expired flag and
// never dereferences the captured owner pointer.
//
// The flag is atomic because the answer is marshalled from another thread
// (the Flatpak worker posts to the loop) even though it is always read and
// expired on the loop's thread.
class AsyncGuard
{
public:
    AsyncGuard() = default;
    AsyncGuard(const AsyncGuard&) = delete;
    AsyncGuard& operator=(const AsyncGuard&) = delete;

    ~AsyncGuard() { expire(); }

    // Marks every outstanding watch dead. Called by the destructor; an
    // owner may also call it directly, at the start of a destructor that
    // tears down what its callbacks would touch.
    void expire() const
    {
        if (m_state)
            m_state->store(true, std::memory_order_release);
    }

    // The handle a callback holds. Cheap to copy; valid after the guard
    // itself is gone.
    class Watch
    {
    public:
        bool alive() const
        {
            return m_state && !m_state->load(std::memory_order_acquire);
        }

    private:
        friend class AsyncGuard;
        explicit Watch(std::shared_ptr<const std::atomic<bool>> state)
            : m_state(std::move(state))
        {
        }
        std::shared_ptr<const std::atomic<bool>> m_state;
    };

    Watch watch() const { return Watch(m_state); }

private:
    // Shared between the guard and every watch; made once so a default-
    // moved guard still expires the watches already handed out.
    std::shared_ptr<std::atomic<bool>> m_state = std::make_shared<std::atomic<bool>>(false);
};

} // namespace store
