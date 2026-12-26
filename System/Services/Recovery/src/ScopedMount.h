// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <string>
#include <utility>

namespace tilanux::recovery {

// Moves this process into a mount namespace of its own whose mounts are
// slaves of the system's: changes to the system's mounts still reach it,
// and nothing it or its children mount propagates back. Every temporary
// mount below therefore ends with the process, even one that is killed
// before its destructor runs. Done once; later calls do nothing. Needs
// root. It is entered only right before something is mounted, so a
// command that mounts nothing also runs where namespaces are unavailable.
Status enterPrivateMountNamespace();

// An empty directory of its own, mode 0700, removed when the object goes.
// Whatever was mounted on it must have been unmounted first, which the
// declaration order of its owner ensures.
class ScopedDirectory
{
public:
    // Creates `<parent>/<prefix>XXXXXX`.
    static Outcome<ScopedDirectory> create(const std::string& parent, const std::string& prefix);

    ScopedDirectory(ScopedDirectory&& other) noexcept;
    ScopedDirectory& operator=(ScopedDirectory&& other) noexcept;
    ScopedDirectory(const ScopedDirectory&) = delete;
    ScopedDirectory& operator=(const ScopedDirectory&) = delete;
    ~ScopedDirectory();

    const std::string& path() const { return m_path; }

private:
    explicit ScopedDirectory(std::string path) : m_path(std::move(path)) {}
    std::string m_path; // empty once moved from
};

// A mount, detached when the object goes. MNT_DETACH also detaches the
// mounts beneath it, which a recursive bind brings along; in the private
// namespace nothing else can be using them.
class ScopedMount
{
public:
    // mount(2) of `source` on `target`.
    static Outcome<ScopedMount> mount(const std::string& source, const std::string& target, const std::string& type,
                                      unsigned long flags, const std::string& options);
    // A recursive bind of `source` on `target`: `source` with every mount
    // beneath it.
    static Outcome<ScopedMount> bind(const std::string& source, const std::string& target);

    ScopedMount(ScopedMount&& other) noexcept;
    ScopedMount& operator=(ScopedMount&& other) noexcept;
    ScopedMount(const ScopedMount&) = delete;
    ScopedMount& operator=(const ScopedMount&) = delete;
    ~ScopedMount();

    const std::string& target() const { return m_target; }

private:
    explicit ScopedMount(std::string target) : m_target(std::move(target)) {}
    void release();
    std::string m_target; // empty once moved from
};

} // namespace tilanux::recovery
