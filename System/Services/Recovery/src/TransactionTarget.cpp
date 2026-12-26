// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "TransactionTarget.h"

#include "RecoveryConfiguration.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <sys/stat.h>

namespace tilanux::recovery {
namespace {

constexpr char kRoot[] = "/";
// The kernel resolves this link to PID 1's root directory, the running
// system's, whatever root this process has.
constexpr char kInitRoot[] = "/proc/1/root";
constexpr char kDpkgStatusDatabase[] = "/var/lib/dpkg/status";
constexpr char kDpkgAdminDirectory[] = "/var/lib/dpkg";

TargetAssessment otherRoot(std::string reason)
{
    return {TransactionTarget::OtherRoot, std::move(reason)};
}

// Whether `path` is the same file as `reference`.
Outcome<bool> sameFile(const IdentifyFile& identify, const std::string& path, const std::string& reference)
{
    if (path.empty() || path.front() != '/')
        return Failure{"'" + singleLine(path) + "' is not an absolute path"};
    auto identity = identify(path);
    if (!identity)
        return Failure{identity.error()};
    auto referenceIdentity = identify(reference);
    if (!referenceIdentity)
        return Failure{referenceIdentity.error()};
    return identity.value() == referenceIdentity.value();
}

// Where Configuration::FindFile("Dir::State::status") resolves (APT 3.0.4,
// apt-pkg/contrib/configuration.cc): a relative value is taken relative to
// each ancestor option with a value, Dir::State then Dir, until it is
// absolute or starts with "./", "~/" or "../"; RootDir, when set, is
// prefixed to the result. debSystem::GetDpkgBaseCommand passes dpkg this
// file's directory as --admindir when it is not /var/lib/dpkg/.
// debSystem::Initialize always sets the option, so APT's information
// without it is not APT's.
Outcome<std::string> aptStatusDatabase(const AptHookPayload& payload)
{
    std::string value = payload.option("Dir::State::status").value_or("");
    if (value.empty())
        return Failure{"APT passed no Dir::State::status"};
    for (const char* ancestor : {"Dir::State", "Dir"}) {
        const std::string parent = payload.option(ancestor).value_or("");
        if (parent.empty())
            continue;
        if (value.starts_with('/') || value.starts_with("./") || value.starts_with("~/") || value.starts_with("../"))
            break;
        if (!parent.ends_with('/'))
            value.insert(0, "/");
        value.insert(0, parent);
    }
    // APT joins RootDir and the value with one '/' (after flNormalize).
    std::string root = payload.option("RootDir").value_or("");
    if (!root.empty()) {
        if (!root.ends_with('/'))
            root.push_back('/');
        if (value.starts_with('/'))
            value.erase(0, 1);
    }
    return root + value;
}

struct DpkgPathOption
{
    std::string_view name;      // "--root"
    std::string_view reference; // the path it must name
};

constexpr DpkgPathOption kDpkgPathOptions[] = {
    {"--root", kRoot},
    {"--instdir", kRoot},
    {"--admindir", kDpkgAdminDirectory},
};

} // namespace

Outcome<FileIdentity> identifyFile(const std::string& path)
{
    struct stat status{};
    if (::stat(path.c_str(), &status) != 0)
        return Failure{"cannot identify " + singleLine(path) + ": " + std::strerror(errno)};
    return FileIdentity{status.st_dev, status.st_ino};
}

DpkgEnvironment dpkgEnvironment()
{
    DpkgEnvironment environment;
    if (const char* adminDirectory = std::getenv("DPKG_ADMINDIR"))
        environment.adminDirectory = std::string(adminDirectory);
    return environment;
}

Outcome<TargetAssessment> assessTransactionTarget(const AptHookPayload& payload, const DpkgEnvironment& environment,
                                                  const IdentifyFile& identify)
{
    auto initRoot = sameFile(identify, kRoot, kInitRoot);
    if (!initRoot)
        return Failure{"cannot compare this root directory with the running system's (is /proc mounted?): "
                       + initRoot.error()};
    if (!initRoot.value())
        return otherRoot("APT runs in a chroot, not in the running system's root directory.");

    for (const char* name : {"RootDir", "Dir", "DPkg::Chroot-Directory"}) {
        const std::optional<std::string> value = payload.option(name);
        if (!value || value->empty())
            continue;
        auto same = sameFile(identify, *value, kRoot);
        if (!same)
            return Failure{std::string("cannot resolve APT's ") + name + ": " + same.error()};
        if (!same.value())
            return otherRoot(std::string("APT's ") + name + " is " + singleLine(*value) + ", not /.");
    }

    const auto database = aptStatusDatabase(payload);
    if (!database)
        return Failure{"cannot tell which dpkg database APT uses: " + database.error()};
    auto sameDatabase = sameFile(identify, database.value(), kDpkgStatusDatabase);
    if (!sameDatabase)
        return Failure{"cannot resolve the dpkg database APT uses: " + sameDatabase.error()};
    if (!sameDatabase.value())
        return otherRoot("APT uses the dpkg database " + singleLine(database.value()) + ", not "
                         + kDpkgStatusDatabase + ".");

    // dpkg accepts "--option=path" and "--option path"; each list item is
    // one argument.
    const std::vector<std::string> options = payload.listItems("DPkg::Options");
    bool optionsSetDatabase = false;
    for (size_t i = 0; i < options.size(); ++i) {
        for (const DpkgPathOption& known : kDpkgPathOptions) {
            const std::string_view option = options[i];
            std::optional<std::string> path;
            if (option.size() > known.name.size() && option.starts_with(known.name)
                && option[known.name.size()] == '=')
                path = std::string(option.substr(known.name.size() + 1));
            else if (option == known.name)
                path = i + 1 < options.size() ? options[i + 1] : std::string();
            if (!path)
                continue;
            if (known.name == "--root" || known.name == "--admindir")
                optionsSetDatabase = true;
            auto same = sameFile(identify, *path, std::string(known.reference));
            if (!same)
                return Failure{"cannot resolve the dpkg option " + std::string(known.name) + ": " + same.error()};
            if (!same.value())
                return otherRoot("APT passes dpkg " + std::string(known.name) + " " + singleLine(*path) + ".");
        }
    }

    if (environment.adminDirectory && !optionsSetDatabase) {
        auto same = sameFile(identify, *environment.adminDirectory, kDpkgAdminDirectory);
        if (!same)
            return Failure{"cannot resolve DPKG_ADMINDIR: " + same.error()};
        if (!same.value())
            return otherRoot("DPKG_ADMINDIR points dpkg at " + singleLine(*environment.adminDirectory) + ".");
    }

    return TargetAssessment{TransactionTarget::RunningSystem, {}};
}

} // namespace tilanux::recovery
