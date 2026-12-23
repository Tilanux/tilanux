// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include "tilanux/packagekit/Operation.h"

#include <algorithm>
#include <fcntl.h>
#include <utility>

using namespace tilanux::base::dbus;

namespace tilanux::packagekit {

// PK_TRANSACTION_FLAG_ENUM values, as the bits the D-Bus flags field
// carries: PackageKit's bitfields hold 1 << the enum's value
// (pk_bitfield_value in pk-bitfield.h), verified against packagekit 1.3.1's
// pk-enum.h -- the enum's own members are not the wire bits.
// PK_TRANSACTION_FLAG_ENUM_ONLY_TRUSTED is 1, so its wire bit is 1 << 1;
// PK_TRANSACTION_FLAG_ENUM_SIMULATE is 2, so its wire bit is 1 << 2. A
// simulation without its own bit does not simulate at all: bit 0 is the
// NONE value, and a "simulation" that carries it would commit the change
// it was only asked to plan.
static constexpr uint64_t kFlagOnlyTrusted = uint64_t(1) << 1;
static constexpr uint64_t kFlagSimulate = uint64_t(1) << 2;
// PK_STATUS_ENUM_DOWNLOAD.
static constexpr uint32_t kStatusDownload = 8;

// InstallFiles takes the files' own absolute paths ("as" in the daemon's
// own interface definition): the daemon opens each itself, checks it
// exists and has a supported content type. The paths are validated here
// the same way -- absolute, and readable -- so an unusable one fails with
// its own reason before the round trip.
static bool validLocalPaths(const std::vector<std::string>& paths, std::string* error)
{
    for (const std::string& path : paths) {
        if (path.empty() || path.front() != '/') {
            *error = "the package file's path is not absolute";
            return false;
        }
        const int readable = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
        if (readable < 0) {
            *error = "cannot read the package file";
            return false;
        }
        ::close(readable);
    }
    return true;
}

Operation::Operation(Connection* bus)
    : m_bus(bus)
{
}

Operation::~Operation() = default;

void Operation::installPackages(const std::vector<std::string>& ids)
{
    start("InstallPackages", {Variant(kFlagOnlyTrusted), Variant(ids)});
}

void Operation::updatePackages(const std::vector<std::string>& ids)
{
    start("UpdatePackages", {Variant(kFlagOnlyTrusted), Variant(ids)});
}

void Operation::removePackages(const std::vector<std::string>& ids, bool allowDeps, bool autoremove)
{
    start("RemovePackages", {Variant(uint64_t(0)), Variant(ids), Variant(allowDeps), Variant(autoremove)});
}

void Operation::installFiles(const std::vector<std::string>& paths, bool onlyTrusted)
{
    std::string error;
    if (!validLocalPaths(paths, &error)) {
        fail({false, false, error, 0});
        return;
    }
    start("InstallFiles", {Variant(onlyTrusted ? kFlagOnlyTrusted : uint64_t(0)), Variant(paths)});
}

void Operation::simulateInstallFiles(const std::vector<std::string>& paths)
{
    std::string error;
    if (!validLocalPaths(paths, &error)) {
        fail({false, false, error, 0});
        return;
    }
    start("InstallFiles", {Variant(kFlagSimulate), Variant(paths)});
}

void Operation::simulateRemoval(const std::vector<std::string>& ids, bool allowDeps)
{
    start("RemovePackages", {Variant(kFlagSimulate), Variant(ids), Variant(allowDeps), false});
}

void Operation::cancel()
{
    if (m_done)
        return;
    if (!m_transaction || !m_transaction->canCancel()) {
        fail({false, true, {}, 0});
        return;
    }
    m_transaction->cancel();
}

void Operation::start(const std::string& method, Variant::Items arguments)
{
    if (m_done || m_transaction)
        return;
    if (!m_bus) {
        fail({false, false, {}, 0});
        return;
    }

    m_state = State::Preparing;
    m_progress = -1;
    m_status = 0;
    m_transaction = std::make_unique<Transaction>(m_bus, true);
    m_transaction->onPackages = [this](const std::vector<Package>& packages) {
        if (onPackages)
            onPackages(packages);
    };
    m_transaction->onItemProgress = [this](const ItemProgress& item) {
        if (onItemProgress)
            onItemProgress(item);
    };
    m_transaction->onChanged = [this] {
        const bool downloading = m_transaction->status() == kStatusDownload;
        m_status = m_transaction->status();
        if (m_transaction->changesTheSystem() && m_state != State::Committing)
            setState(State::Committing);
        else if (downloading && m_state == State::Preparing)
            setState(State::Downloading);

        // The daemon's percentage goes back and forth between its steps, so
        // each half of the whole counts only its own step's percentages.
        const int percentage = m_transaction->percentage();
        if (percentage >= 0 && m_state == State::Committing)
            m_progress = std::max(m_progress, 50 + percentage / 2);
        else if (percentage >= 0 && m_state == State::Downloading)
            m_progress = std::max(m_progress, percentage / 2);
        if (onChanged)
            onChanged();
    };
    m_transaction->onFinished = [this](const Transaction::Result& result) {
        const std::unique_ptr<Transaction> finished = std::move(m_transaction);
        // The restart the packages asked for is read before the transaction
        // goes; the finished one still answers it.
        const uint32_t restart = finished ? finished->requiredRestart() : kRestartNone;
        if (result.success)
            finish({true, false, {}, 0, restart});
        else if (result.cancelled)
            finish({false, true, {}, 0, restart});
        else
            fail({false, false, result.error, result.errorCode, restart});
    };
    if (onChanged)
        onChanged();
    m_transaction->run(method, std::move(arguments));
}

void Operation::setState(State state)
{
    m_state = state;
    if (onChanged)
        onChanged();
}

void Operation::fail(const Result& result)
{
    m_done = true;
    m_state = State::Failed;
    if (onChanged)
        onChanged();
    if (onFinished)
        onFinished(result);
}

void Operation::finish(const Result& result)
{
    m_done = true;
    m_state = State::Finished;
    m_progress = 100;
    if (onChanged)
        onChanged();
    if (onFinished)
        onFinished(result);
}

} // namespace tilanux::packagekit
