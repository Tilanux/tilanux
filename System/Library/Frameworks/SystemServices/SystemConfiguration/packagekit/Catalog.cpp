// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include "tilanux/packagekit/Catalog.h"

#include <algorithm>
#include <fcntl.h>
#include <utility>

using namespace tilanux::base::dbus;

namespace tilanux::packagekit {

Catalog::Catalog(Connection* bus)
    : m_bus(bus)
{
}

void Catalog::finishRequest(Request* request)
{
    const auto found = std::find_if(m_requests.begin(), m_requests.end(),
                                    [request](const std::unique_ptr<Request>& other) {
                                        return other.get() == request;
                                    });
    if (found != m_requests.end())
        m_requests.erase(found);
}

void Catalog::search(const std::string& terms, uint64_t filters,
                     std::function<void(const std::vector<Package>&, const Transaction::Result&)> done)
{
    auto request = std::make_unique<Request>();
    auto found = std::make_shared<std::vector<Package>>();
    request->transaction = std::make_unique<Transaction>(m_bus, false);
    request->transaction->onPackages = [found](const std::vector<Package>& packages) {
        found->insert(found->end(), packages.begin(), packages.end());
    };
    request->transaction->onFinished = [this, request = request.get(), found, done](const Transaction::Result& result) {
        done(*found, result);
        finishRequest(request);
    };
    request->transaction->run("SearchNames", {Variant(filters), Variant(std::vector<std::string>{terms})});
    m_requests.push_back(std::move(request));
}

void Catalog::packages(uint64_t filters,
                       std::function<void(const std::vector<Package>&, const Transaction::Result&)> done)
{
    auto request = std::make_unique<Request>();
    auto found = std::make_shared<std::vector<Package>>();
    request->transaction = std::make_unique<Transaction>(m_bus, false);
    request->transaction->onPackages = [found](const std::vector<Package>& packages) {
        found->insert(found->end(), packages.begin(), packages.end());
    };
    request->transaction->onFinished = [this, request = request.get(), found, done](const Transaction::Result& result) {
        done(*found, result);
        finishRequest(request);
    };
    request->transaction->run("GetPackages", {Variant(filters)});
    m_requests.push_back(std::move(request));
}

void Catalog::resolve(const std::vector<std::string>& names, uint64_t filters,
                      std::function<void(const std::vector<Package>&, const Transaction::Result&)> done)
{
    auto request = std::make_unique<Request>();
    auto found = std::make_shared<std::vector<Package>>();
    request->transaction = std::make_unique<Transaction>(m_bus, false);
    request->transaction->onPackages = [found](const std::vector<Package>& packages) {
        found->insert(found->end(), packages.begin(), packages.end());
    };
    request->transaction->onFinished = [this, request = request.get(), found, done](const Transaction::Result& result) {
        done(*found, result);
        finishRequest(request);
    };
    request->transaction->run("Resolve", {Variant(filters), Variant(names)});
    m_requests.push_back(std::move(request));
}

void Catalog::details(const std::vector<std::string>& ids,
                      std::function<void(const std::vector<Details>&, const Transaction::Result&)> done)
{
    auto request = std::make_unique<Request>();
    auto found = std::make_shared<std::vector<Details>>();
    request->transaction = std::make_unique<Transaction>(m_bus, false);
    request->transaction->onDetails = [found](const Details& details) {
        found->push_back(details);
    };
    request->transaction->onFinished = [this, request = request.get(), found, done](const Transaction::Result& result) {
        done(*found, result);
        finishRequest(request);
    };
    request->transaction->run("GetDetails", {Variant(ids)});
    m_requests.push_back(std::move(request));
}

void Catalog::localDetails(const std::vector<std::string>& paths,
                           std::function<void(const std::vector<Details>&, const Transaction::Result&)> done)
{
    // GetDetailsLocal takes the files' own paths -- "as" in the daemon's own
    // interface definition -- and opens each itself; the daemon reads the
    // metadata only, running nothing from the files. The paths must be
    // absolute for the daemon to reach, and are opened here first: one the
    // process cannot read would fail the request at the daemon after the
    // whole round trip, so it fails here instead, with its own reason.
    for (const std::string& path : paths) {
        if (path.empty() || path.front() != '/') {
            done({}, {false, false, "the package file's path is not absolute", 0});
            return;
        }
        const int readable = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
        if (readable < 0) {
            done({}, {false, false, "cannot read the package file", 0});
            return;
        }
        ::close(readable);
    }

    auto request = std::make_unique<Request>();
    auto found = std::make_shared<std::vector<Details>>();
    request->transaction = std::make_unique<Transaction>(m_bus, true);
    request->transaction->onDetails = [found](const Details& details) {
        found->push_back(details);
    };
    request->transaction->onFinished = [this, request = request.get(), found, done](const Transaction::Result& result) {
        done(*found, result);
        finishRequest(request);
    };
    request->transaction->run("GetDetailsLocal", {Variant(paths)});
    m_requests.push_back(std::move(request));
}

void Catalog::repositories(uint64_t filters,
                           std::function<void(const std::vector<Repository>&, const Transaction::Result&)> done)
{
    auto request = std::make_unique<Request>();
    auto found = std::make_shared<std::vector<Repository>>();
    request->transaction = std::make_unique<Transaction>(m_bus, false);
    request->transaction->onRepository = [found](const Repository& repository) {
        found->push_back(repository);
    };
    request->transaction->onFinished = [this, request = request.get(), found, done](const Transaction::Result& result) {
        done(*found, result);
        finishRequest(request);
    };
    request->transaction->run("GetRepoList", {Variant(filters)});
    m_requests.push_back(std::move(request));
}

void Catalog::setRepositoryEnabled(const std::string& id, bool enabled,
                                   std::function<void(const Transaction::Result&)> done)
{
    auto request = std::make_unique<Request>();
    request->transaction = std::make_unique<Transaction>(m_bus, true);
    request->transaction->onFinished = [this, request = request.get(), done](const Transaction::Result& result) {
        done(result);
        finishRequest(request);
    };
    request->transaction->run("RepoEnable", {Variant(id), Variant(enabled)});
    m_requests.push_back(std::move(request));
}

} // namespace tilanux::packagekit
