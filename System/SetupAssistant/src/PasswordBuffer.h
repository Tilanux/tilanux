// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace tilanux::setup {

// The password entered for the account setup creates, kept only in memory
// for the session handoff and never written or logged (Requirement 16.7).
//
// The bytes live in one allocation of exactly their size that is never
// reallocated or copied: the buffer cannot be copied, and moving hands the
// allocation over and leaves the source empty. Every way the bytes stop
// being needed overwrites them with explicit_bzero(3) first: wipe(),
// assigning another buffer over this one, and destruction, which covers
// the assistant's exit through its window.
//
// For the handoff (task 7.3): read the password with view() only for the
// greeter's authentication request, which must not keep the view or a copy
// past the call, then wipe() the buffer whether the handoff succeeded or
// not. The buffer is empty after a restart of the assistant: the password
// was never stored, so the handoff then has to ask for it again.
class PasswordBuffer
{
public:
    PasswordBuffer() = default;
    ~PasswordBuffer();

    PasswordBuffer(PasswordBuffer&& other) noexcept;
    PasswordBuffer& operator=(PasswordBuffer&& other) noexcept;
    PasswordBuffer(const PasswordBuffer&) = delete;
    PasswordBuffer& operator=(const PasswordBuffer&) = delete;

    // Takes the text over and wipes `text`, which is left empty.
    static PasswordBuffer take(std::string& text);

    bool empty() const { return m_size == 0; }
    size_t size() const { return m_size; }
    // Valid until the buffer is wiped, assigned to, moved from or destroyed.
    std::string_view view() const { return {m_data.get(), m_size}; }

    // Overwrites the bytes and empties the buffer. The allocation stays,
    // zeroed, until the buffer is assigned to or destroyed.
    void wipe();

private:
    std::unique_ptr<char[]> m_data;
    size_t m_size = 0;
    size_t m_capacity = 0;
};

// Overwrites the characters of a transient copy of a password, such as the
// one a text field hands out, and leaves the string empty.
void wipeString(std::string& text);

} // namespace tilanux::setup
