// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "tilanux/packagekit/transaction.h"

#include <algorithm>
#include <tuple>
#include <utility>

using namespace tilanux::base::dbus;

namespace tilanux::packagekit {

static constexpr const char* kService = "org.freedesktop.PackageKit";
static constexpr const char* kPath = "/org/freedesktop/PackageKit";
static constexpr const char* kTransactionInterface = "org.freedesktop.PackageKit.Transaction";

// PK_EXIT_ENUM_SUCCESS and PK_EXIT_ENUM_CANCELLED.
static constexpr uint32_t kExitSuccess = 1;
static constexpr uint32_t kExitCancelled = 3;
// PK_STATUS_ENUM_UNKNOWN and PK_STATUS_ENUM_WAITING_FOR_AUTH. Verified
// against packagekit 1.3.1's pk-enum.h: WAITING_FOR_AUTH is 31 -- 28 is
// SCAN_APPLICATIONS, and guarding the cancel on the wrong status would let
// the very cancel through that crashes the waiting transaction.
static constexpr uint32_t kStatusUnknown = 0;
static constexpr uint32_t kStatusWaitingForAuth = 31;
// The Percentage property's value while the progress is unknown.
static constexpr uint32_t kPercentageUnknown = 101;

static std::string idField(const std::string& id, int index)
{
    size_t start = 0;
    for (int i = 0; i < index; ++i) {
        start = id.find(';', start);
        if (start == std::string::npos)
            return {};
        ++start;
    }
    return id.substr(start, id.find(';', start) - start);
}

std::string Package::name() const
{
    return idField(id, 0);
}

std::string Package::version() const
{
    return idField(id, 1);
}

Transaction::Transaction(Connection* bus, bool interactive)
    : m_bus(bus)
    , m_interactive(interactive)
{
}

Transaction::~Transaction() = default;

void Transaction::run(std::string method, Variant::Items arguments)
{
    m_method = std::move(method);
    m_arguments = std::move(arguments);
    if (!m_bus) {
        finish({});
        return;
    }

    Message create = m_bus->newMethodCall(kService, kPath, kService, "CreateTransaction");
    m_createCall = m_bus->callAsync(create, [this](const Reply& reply) {
        const std::optional<ObjectPath> path = reply.value<ObjectPath>();
        if (!path) {
            finish({false, false, reply.error().message, 0});
            return;
        }
        start(path->path);
    });
}

void Transaction::attach(const std::string& path)
{
    m_attached = true;
    if (!m_bus) {
        finish({});
        return;
    }
    start(path);
    m_propertiesCall = m_transaction.getAllAsync([this](const Reply& reply) {
        // Gone already: it finished before we listened, and how is unknown.
        if (reply.isError()) {
            finish({false, true, {}, 0});
            return;
        }
        if (const auto properties = reply.value<VariantMap>())
            update(*properties);
    });
}

void Transaction::start(const std::string& path)
{
    m_transaction = Proxy(m_bus, kService, path, kTransactionInterface);

    // PackageKit 1.3 sends the results in one Packages signal, every entry
    // carrying its severity in its own field; versions before it sent a
    // Package signal per package, with the severity packed into the info.
    m_matches.push_back(m_transaction.onSignal("Packages", [this](const Message& message) {
        std::vector<std::tuple<uint32_t, uint32_t, std::string, std::string>> entries;
        if (!message.read(entries) || !onPackages)
            return;
        std::vector<Package> packages;
        for (auto& [info, severity, id, summary] : entries) {
            Package package;
            package.id = std::move(id);
            package.summary = std::move(summary);
            package.info = (info & 0xffff) | (severity << 16);
            packages.push_back(std::move(package));
        }
        onPackages(packages);
    }));
    m_matches.push_back(m_transaction.onSignal("Package", [this](const Message& message) {
        Package package;
        if (message.read(package.info, package.id, package.summary) && onPackages)
            onPackages({package});
    }));
    m_matches.push_back(m_transaction.onSignal("Details", [this](const Message& message) {
        VariantMap data;
        if (!message.read(data))
            return;
        Details details;
        const auto string = [&data](const char* key) {
            const auto it = data.find(key);
            return it != data.end() ? it->second.value<std::string>() : std::string();
        };
        details.id = string("package-id");
        details.summary = string("summary");
        details.description = string("description");
        details.license = string("license");
        details.url = string("url");
        if (const auto it = data.find("group"); it != data.end())
            details.group = it->second.value<uint32_t>();
        if (const auto it = data.find("size"); it != data.end())
            details.size = it->second.value<uint64_t>();
        if (const auto it = data.find("download-size"); it != data.end())
            details.downloadSize = it->second.value<uint64_t>();
        if (onDetails)
            onDetails(details);
    }));
    m_matches.push_back(m_transaction.onSignal("ItemProgress", [this](const Message& message) {
        ItemProgress item;
        if (message.read(item.id, item.status, item.percentage) && onItemProgress)
            onItemProgress(item);
    }));
    m_matches.push_back(m_transaction.onSignal("RepoDetail", [this](const Message& message) {
        Repository repository;
        if (message.read(repository.id, repository.description, repository.enabled) && onRepository)
            onRepository(repository);
    }));
    m_matches.push_back(m_transaction.onSignal("RequireRestart", [this](const Message& message) {
        uint32_t type = kRestartNone;
        std::string packageId;
        if (!message.read(type, packageId))
            return;
        // The severest ask stands: one package saying the system restarts
        // is the transaction's answer.
        m_requiredRestart = std::max(m_requiredRestart, type);
        if (onRequireRestart)
            onRequireRestart(type, packageId);
    }));
    m_matches.push_back(m_transaction.onSignal("ErrorCode", [this](const Message& message) {
        uint32_t code = 0;
        std::string details;
        if (message.read(code, details)) {
            m_errorCode = code;
            m_error = details;
        }
    }));
    m_matches.push_back(m_transaction.onSignal("Finished", [this](const Message& message) {
        uint32_t exit = 0;
        message.read(exit);
        const bool success = exit == kExitSuccess;
        const bool cancelled = exit == kExitCancelled;
        if (success || cancelled)
            finish({success, cancelled, {}, 0});
        else
            finish({false, false, m_error, m_errorCode});
    }));
    m_matches.push_back(m_transaction.onPropertiesChanged([this](const VariantMap& changed,
                                                                 const std::vector<std::string>&) {
        update(changed);
    }));
    if (m_attached)
        return;

    const std::vector<std::string> hints = m_interactive
            ? std::vector<std::string>{"interactive=true"}
            : std::vector<std::string>{"interactive=false", "background=true"};
    m_hintsCall = m_transaction.callAsync("SetHints", [this, path](const Reply&) {
        if (m_cancelled) {
            finish({false, true, {}, 0});
            return;
        }
        Message call = m_bus->newMethodCall(kService, path, kTransactionInterface, m_method);
        for (const Variant& argument : m_arguments)
            call.appendAs(argument);
        call.setAllowInteractiveAuthorization(m_interactive);
        m_runCall = m_bus->callAsync(call, [this](const Reply& reply) {
            if (reply.isError())
                finish({false, false, reply.error().message, 0});
        });
    }, hints);
}

void Transaction::update(const VariantMap& properties)
{
    bool changed = false;
    if (const auto it = properties.find("Percentage"); it != properties.end()) {
        const uint32_t value = it->second.value<uint32_t>();
        const int percentage = value >= kPercentageUnknown ? -1 : int(value);
        changed |= std::exchange(m_percentage, percentage) != percentage;
    }
    if (const auto it = properties.find("Status"); it != properties.end()) {
        const uint32_t status = it->second.value<uint32_t>();
        changed |= std::exchange(m_status, status) != status;
    }
    if (const auto it = properties.find("AllowCancel"); it != properties.end()) {
        const bool canCancel = it->second.value<bool>();
        changed |= std::exchange(m_canCancel, canCancel) != canCancel;
    }
    if (changed && onChanged)
        onChanged();
}

// PK_STATUS_ENUM values: remove, install, update, cleanup, obsolete,
// test-commit, commit.
bool Transaction::changesTheSystem() const
{
    switch (m_status) {
    case 6:
    case 9:
    case 10:
    case 11:
    case 12:
    case 15:
    case 16:
        return true;
    default:
        return false;
    }
}

// PackageKit 1.3.1 aborts on a cancel while polkit asks for the password.
bool Transaction::canCancel() const
{
    if (m_status == kStatusWaitingForAuth)
        return false;
    if (m_status == kStatusUnknown && !m_runCall.isNull())
        return false;
    return m_canCancel;
}

void Transaction::cancel()
{
    if (m_finished || m_cancelled)
        return;
    // Until the method runs there is nothing on the daemon to stop.
    if (!m_attached && m_runCall.isNull()) {
        m_cancelled = true;
        return;
    }
    if (!canCancel())
        return;
    m_cancelled = true;
    m_cancelCall = m_transaction.callAsync("Cancel", [this](const Reply& reply) {
        if (reply.isError())
            m_cancelled = false;
    });
}

void Transaction::finish(Result result)
{
    if (m_finished)
        return;
    m_finished = true;
    m_matches.clear();
    // Held here, so the transaction may be destroyed while it runs.
    const std::function<void(const Result&)> done = std::move(onFinished);
    if (done)
        done(result);
}

} // namespace tilanux::packagekit
