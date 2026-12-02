// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include "titanium/packagekit/catalog.h"

#include <algorithm>
#include <fcntl.h>
#include <utility>

using namespace titanium::base::dbus;

namespace titanium::packagekit {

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
    std::vector<UnixFd> files;
    files.reserve(paths.size());
    for (const std::string& path : paths)
        files.push_back(UnixFd::duplicate(::open(path.c_str(), O_RDONLY | O_CLOEXEC)));
    // A path that cannot be opened is not answered for; the caller asked for
    // files it has, so an unreadable one is a failure of the whole request.
    for (const UnixFd& file : files) {
        if (file.fd() < 0) {
            done({}, {false, false, "cannot read the package file", 0});
            return;
        }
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
    request->transaction->run("GetDetailsLocal", {Variant(files)});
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

} // namespace titanium::packagekit
