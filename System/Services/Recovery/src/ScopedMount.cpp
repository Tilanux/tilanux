// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "ScopedMount.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <sched.h>
#include <sys/mount.h>
#include <unistd.h>
#include <vector>

namespace tilanux::recovery {

Status enterPrivateMountNamespace()
{
    // Process state: once moved, this process stays in its namespace.
    static bool entered = false;
    if (entered)
        return Done{};
    if (::unshare(CLONE_NEWNS) != 0)
        return Failure{std::string("cannot enter a private mount namespace: ") + std::strerror(errno)};
    // The copied mounts keep the system's propagation, so without this a
    // mount made here would appear in the system's namespace too.
    if (::mount(nullptr, "/", nullptr, MS_REC | MS_SLAVE, nullptr) != 0)
        return Failure{std::string("cannot keep this process's mounts private: ") + std::strerror(errno)};
    entered = true;
    return Done{};
}

Outcome<ScopedDirectory> ScopedDirectory::create(const std::string& parent, const std::string& prefix)
{
    std::string pattern = parent + "/" + prefix + "XXXXXX";
    std::vector<char> buffer(pattern.begin(), pattern.end());
    buffer.push_back('\0');
    if (!::mkdtemp(buffer.data()))
        return Failure{"cannot create a directory in " + parent + ": " + std::strerror(errno)};
    return ScopedDirectory(std::string(buffer.data()));
}

ScopedDirectory::ScopedDirectory(ScopedDirectory&& other) noexcept : m_path(std::exchange(other.m_path, {})) {}

ScopedDirectory& ScopedDirectory::operator=(ScopedDirectory&& other) noexcept
{
    if (this != &other) {
        if (!m_path.empty())
            ::rmdir(m_path.c_str());
        m_path = std::exchange(other.m_path, {});
    }
    return *this;
}

ScopedDirectory::~ScopedDirectory()
{
    // Empty, so rmdir is all it takes; a directory left behind in /run is
    // empty and gone at the next boot.
    if (!m_path.empty())
        ::rmdir(m_path.c_str());
}

Outcome<ScopedMount> ScopedMount::mount(const std::string& source, const std::string& target, const std::string& type,
                                        unsigned long flags, const std::string& options)
{
    if (::mount(source.c_str(), target.c_str(), type.c_str(), flags, options.empty() ? nullptr : options.c_str()) != 0)
        return Failure{"cannot mount " + source + " (" + type + ") on " + target + ": " + std::strerror(errno)};
    return ScopedMount(target);
}

Outcome<ScopedMount> ScopedMount::bind(const std::string& source, const std::string& target)
{
    if (::mount(source.c_str(), target.c_str(), nullptr, MS_BIND | MS_REC, nullptr) != 0)
        return Failure{"cannot bind " + source + " on " + target + ": " + std::strerror(errno)};
    return ScopedMount(target);
}

ScopedMount::ScopedMount(ScopedMount&& other) noexcept : m_target(std::exchange(other.m_target, {})) {}

ScopedMount& ScopedMount::operator=(ScopedMount&& other) noexcept
{
    if (this != &other) {
        release();
        m_target = std::exchange(other.m_target, {});
    }
    return *this;
}

ScopedMount::~ScopedMount()
{
    release();
}

void ScopedMount::release()
{
    // A destructor cannot report; a mount whose detach failed stays in the
    // private namespace and ends with it.
    if (!m_target.empty())
        ::umount2(m_target.c_str(), MNT_DETACH);
    m_target.clear();
}

} // namespace tilanux::recovery
