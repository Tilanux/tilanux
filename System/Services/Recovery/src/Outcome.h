// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include <optional>
#include <string>
#include <utility>

namespace tilanux::recovery {

// Why an operation did not produce its result, worded for the
// administrator's terminal or a log line.
struct Failure
{
    std::string message;
};

// The result of an operation that does not return a value.
struct Done
{
};

// A value or the failure that explains its absence. Every recovery
// operation reports through it, so no caller can mistake a failed step for
// a successful one.
template <typename T>
class [[nodiscard]] Outcome
{
public:
    Outcome(T value) : m_value(std::move(value)) {}
    Outcome(Failure failure) : m_failure(std::move(failure.message)) {}

    bool ok() const { return m_value.has_value(); }
    explicit operator bool() const { return ok(); }

    // Only valid when ok().
    const T& value() const& { return *m_value; }
    T& value() & { return *m_value; }
    T&& value() && { return std::move(*m_value); }

    // Only meaningful when !ok().
    const std::string& error() const { return m_failure; }

private:
    std::optional<T> m_value;
    std::string m_failure;
};

using Status = Outcome<Done>;

} // namespace tilanux::recovery
