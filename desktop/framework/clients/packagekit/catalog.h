// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/dbus.h"
#include "titanium/packagekit/transaction.h"

namespace titanium::packagekit {

// PK_FILTER_ENUM values, as the bit the D-Bus filter field carries.
namespace filter {
constexpr uint64_t none = uint64_t(1) << 1;
constexpr uint64_t installed = uint64_t(1) << 2;
constexpr uint64_t notInstalled = uint64_t(1) << 3;
constexpr uint64_t newest = uint64_t(1) << 4;
constexpr uint64_t application = uint64_t(1) << 8;
constexpr uint64_t arch = uint64_t(1) << 16;
} // namespace filter

// Read-only requests to PackageKit: package searches, listings, details and
// repositories. Every method runs one transaction and answers once, however
// many results the daemon sends; the requests of one Catalog run alongside
// each other, and all of them die with it. Nothing here changes the system.
class Catalog
{
public:
    explicit Catalog(base::dbus::Connection* bus = base::dbus::Connection::system());

    Catalog(const Catalog&) = delete;
    Catalog& operator=(const Catalog&) = delete;

    // Searches package names for every term; a package matches when its name
    // contains them all.
    void search(const std::string& terms, uint64_t filters,
                std::function<void(const std::vector<Package>&, const Transaction::Result&)> done);

    // Lists the packages the filter selects; installed, for instance, or the
    // newest ones each source carries.
    void packages(uint64_t filters,
                  std::function<void(const std::vector<Package>&, const Transaction::Result&)> done);

    // Resolves package names to their candidates, one result per name and
    // source, in the daemon's order.
    void resolve(const std::vector<std::string>& names, uint64_t filters,
                 std::function<void(const std::vector<Package>&, const Transaction::Result&)> done);

    // The details of package ids, one request for all of them.
    void details(const std::vector<std::string>& ids,
                 std::function<void(const std::vector<Details>&, const Transaction::Result&)> done);

    // The details of local .deb files, read from the files alone: nothing is
    // run from them and nothing is installed. The paths are opened here and
    // handed to the daemon as file descriptors, so the files cannot change
    // under the daemon between this call and its answer.
    void localDetails(const std::vector<std::string>& paths,
                      std::function<void(const std::vector<Details>&, const Transaction::Result&)> done);

    // The configured repositories. The filter selects, for instance, only the
    // enabled ones.
    void repositories(uint64_t filters,
                      std::function<void(const std::vector<Repository>&, const Transaction::Result&)> done);

    // Enables or disables a repository. Refused without authorization.
    void setRepositoryEnabled(const std::string& id, bool enabled,
                              std::function<void(const Transaction::Result&)> done);

private:
    struct Request
    {
        std::unique_ptr<Transaction> transaction;
    };

    void finishRequest(Request* request);

    base::dbus::Connection* m_bus;
    std::vector<std::unique_ptr<Request>> m_requests;
};

} // namespace titanium::packagekit
