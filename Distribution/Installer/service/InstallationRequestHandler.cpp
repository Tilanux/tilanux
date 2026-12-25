// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationRequestHandler.h"

#include "AccountCreation.h"
#include "DiskLayoutReading.h"
#include "PartitionCreation.h"

#include "base/BlockDeviceLock.h"
#include "base/EventLoop.h"
#include "base/File.h"
#include "base/InstallationSessionReservation.h"
#include "base/Logging.h"
#include "base/Strings.h"
#include "tilanux/accounts/AccountValidation.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <map>
#include <tuple>
#include <unistd.h>

namespace dbus = tilanux::base::dbus;
namespace strings = tilanux::base::strings;

static const tilanux::base::LogCategory kLog("tilanux.installer");

static constexpr char kAction[] = "org.tilanux.installer.install";

// polkit's Subject: a kind and its details.
using PolkitSubject = std::tuple<std::string, dbus::VariantMap>;

static constexpr char kInterrupted[] = "An earlier installation was interrupted and the state of its disk is unknown. "
                                       "Restart the computer from the installation medium, then install again.";

InstallationRequestHandler::InstallationRequestHandler(Settings settings)
    : m_settings(std::move(settings))
{
    // A service that ended during an installation leaves its record behind:
    // the outcome of that job is unknown, and no new one may start.
    if (interrupted()) {
        m_phase = "failed";
        m_error = kInterrupted;
    }
    m_idleTimer.setSingleShot(true);
    m_idleTimer.setInterval(std::chrono::seconds(60));
    m_idleTimer.onTimeout = [this] {
        if (!active() && onIdle)
            onIdle();
    };
    m_idleTimer.start();
}

InstallationRequestHandler::~InstallationRequestHandler()
{
    if (m_thread.joinable())
        m_thread.join();
}

bool InstallationRequestHandler::exportTo(dbus::Connection* bus)
{
    m_bus = bus;
    m_powerInhibition = std::make_unique<PowerInhibition>(bus);
    m_object = std::make_unique<dbus::Object>(bus, installer::kPath, installer::kInterface);
    m_object->addMethod(
            "GetDisks",
            [this] {
                m_idleTimer.start();
                std::vector<dbus::VariantMap> list;
                for (const Disk& disk : disks()) {
                    const auto layout = readLayout(disk.path);
                    list.push_back({
                            {"snapshot", dbus::Variant(layout && layout->size == disk.size ? layout->snapshot : std::string())},
                            {"path", dbus::Variant(disk.path)},
                            {"model", dbus::Variant(disk.model)},
                            {"size", dbus::Variant(disk.size)},
                            {"removable", dbus::Variant(disk.removable)},
                    });
                }
                return list;
            },
            {{}, {"disks"}});
    m_object->addMethod(
            "GetLayout", "s", "a{sv}", [this](dbus::MethodCall& call) { getLayout(call); }, {{"disk"}, {"layout"}});
    m_object->addMethod(
            "GetFileSystems",
            [this] {
                m_idleTimer.start();
                return availableFileSystems();
            },
            {{}, {"types"}});
    m_object->addMethod(
            "Install", "a{sv}", "", [this](dbus::MethodCall& call) { install(call); }, {{"options"}, {}});
    m_object->addMethod("GetState", [this] {
        return std::make_tuple(m_phase, m_destination, m_stage, m_fraction, m_error);
    }, {{}, {"phase", "destination", "stage", "fraction", "error"}});
    m_object->addProperty("Running", [this] { return active(); });
    m_object->addSignal("Progress", "sd", {"stage", "fraction"});
    m_object->addSignal("Finished", "bs", {"success", "error"});
    return m_object->publish();
}

std::vector<Disk> InstallationRequestHandler::disks() const
{
    if (m_settings.testDisks.empty())
        return listDisks("/sys", diskOfMount(m_settings.paths.medium));
    std::vector<Disk> disks;
    for (const std::string& path : m_settings.testDisks) {
        Disk disk;
        disk.path = path;
        disk.model = "Test disk";
        const std::string name = path.substr(path.rfind('/') + 1);
        const std::optional<uint64_t> sectors = strings::toNumber<uint64_t>(
                tilanux::base::file::read("/sys/block/" + name + "/size").value_or(""));
        disk.size = sectors.value_or(0) * 512;
        disks.push_back(disk);
    }
    return disks;
}

void InstallationRequestHandler::getLayout(dbus::MethodCall& call)
{
    m_idleTimer.start();
    std::string disk;
    call.read(disk);
    const std::vector<Disk> disks = this->disks();
    const bool offered = std::any_of(disks.begin(), disks.end(), [&disk](const Disk& entry) { return entry.path == disk; });
    const std::optional<installer::DiskLayout> layout = offered ? readLayout(disk) : std::nullopt;
    if (!layout) {
        call.replyError("org.freedesktop.DBus.Error.InvalidArgs", "Not a disk the system can be installed on: " + disk);
        return;
    }
    call.reply(installer::toMap(*layout));
}

// A UDisks job may outlive the client that originally held the utility
// lock. Check the service after reserving the disk, including after polkit.
static bool storageIdle(dbus::Connection* bus, const std::string& disk)
{
    dbus::Proxy manager(bus, "org.freedesktop.UDisks2", "/org/freedesktop/UDisks2",
                        "org.freedesktop.DBus.ObjectManager");
    manager.setTimeout(std::chrono::seconds(5));
    const auto objects = manager.call("GetManagedObjects").value<InstallationRequestHandler::StorageObjects>();
    return objects && InstallationRequestHandler::jobsAllowInstallation(*objects, disk);
}

bool InstallationRequestHandler::jobsAllowInstallation(const StorageObjects& objects, const std::string& disk)
{
    for (const auto& [path, interfaces] : objects) {
        const auto job = interfaces.find("org.freedesktop.UDisks2.Job");
        if (job == interfaces.end())
            continue;
        const auto targets = job->second.find("Objects");
        if (targets == job->second.end())
            return false;
        const auto paths = targets->second.value<std::vector<dbus::ObjectPath>>();
        if (paths.empty())
            return false;
        for (const auto& target : paths) {
            const auto object = objects.find(target);
            if (object == objects.end())
                return false;
            const auto block = object->second.find("org.freedesktop.UDisks2.Block");
            if (block == object->second.end())
                return false;
            const auto device = block->second.find("Device");
            if (device == block->second.end())
                return false;
            const auto bytes = device->second.value<std::vector<uint8_t>>();
            const std::string node(bytes.begin(), std::find(bytes.begin(), bytes.end(), 0));
            if (!node.starts_with("/dev/") || node.starts_with("/dev/dm-") || isOnDisk(node, disk))
                return false;
        }
    }
    return true;
}

void InstallationRequestHandler::install(dbus::MethodCall& call)
{
    m_idleTimer.start();

    dbus::VariantMap map;
    call.read(map);
    std::optional<installer::Options> options = installer::optionsFromMap(map);
    if (!options) {
        call.replyError("org.freedesktop.DBus.Error.InvalidArgs", "Incomplete options");
        return;
    }
    if (active()) {
        call.replyError("org.tilanux.Installer.Error.Busy", "An installation is running");
        return;
    }
    if (interrupted()) {
        m_phase = "failed";
        m_error = kInterrupted;
        call.replyError("org.tilanux.Installer.Error.Interrupted", kInterrupted);
        return;
    }
    if (m_settings.testDisks.empty()) {
        // Hold the installation session open across authorization and writes,
        // and run only from the installation medium; the medium path comes
        // from the configured payload location, not a desktop assumption.
        m_session = tilanux::base::reserveInstallationSession(false);
        if (!m_session.isValid() || !std::filesystem::exists(m_settings.paths.medium)) {
            m_session = {};
            call.replyError("org.tilanux.Installer.Error.Busy", "The installation environment is required.");
            return;
        }
    }
    m_phase = "authorizing";
    m_stage.clear();
    m_error.clear();
    m_fraction = 0;
    m_destination = options->disk;
    m_powerInhibition->hold();
    m_object->emitPropertiesChanged({"Running"});
    if (const std::string problem = checkOptions(*options, nullptr); !problem.empty()) {
        call.replyError("org.freedesktop.DBus.Error.InvalidArgs", problem);
        finished(problem);
        return;
    }

    m_diskLock = tilanux::base::lockDisk(options->disk, tilanux::base::DiskAccess::Installation);
    if (!m_diskLock.isValid() || !storageIdle(m_bus, options->disk)) {
        const std::string error = "Finish disk operations and select the destination again.";
        call.replyError("org.tilanux.Installer.Error.Busy", error);
        finished(error);
        return;
    }
    dbus::Message check = m_bus->newMethodCall("org.freedesktop.PolicyKit1", "/org/freedesktop/PolicyKit1/Authority",
                                               "org.freedesktop.PolicyKit1.Authority", "CheckAuthorization");
    const PolkitSubject subject {"system-bus-name", {{"name", dbus::Variant(call.message().sender())}}};
    // 1: the user may be asked, where the policy wants a password.
    check.append(subject, std::string(kAction), std::map<std::string, std::string>(), uint32_t(1), std::string());

    dbus::MethodCall request = call;
    m_authorization = m_bus->callAsync(
            check,
            [this, request, options = std::move(*options)](const dbus::Reply& reply) mutable {
                dbus::PendingCall completed = std::move(m_authorization);

                bool authorized = false;
                std::tuple<bool, bool, std::map<std::string, std::string>> result;
                if (reply.read(result))
                    authorized = std::get<0>(result);
                else
                    CF_WARNING(kLog) << "tilanux-installer: polkit check failed:" << reply.error().message;

                if (!authorized) {
                    finished("Authorization denied. Try again and authorize the installation.");
                    request.replyError("org.freedesktop.DBus.Error.AccessDenied", "Not authorized to install");
                    return;
                }
                request.reply();
                start(std::move(options));
            },
            std::chrono::minutes(5));
}

std::string InstallationRequestHandler::checkOptions(const installer::Options& options, installer::PartitionPlan* planned) const
{
    const std::vector<Disk> disks = this->disks();
    const auto disk = std::find_if(disks.begin(), disks.end(),
                                   [&options](const Disk& disk) { return disk.path == options.disk; });
    if (disk == disks.end())
        return "Not a disk the system can be installed on: " + options.disk;
    if (options.manual == options.partitioning.empty() || options.snapshot.empty())
        return "Select the disk and review the installation mode again.";
    const bool erase = !options.manual;
    if (disk->size < installer::kMinimumRootSize
        || (erase && disk->size < installer::kMinimumDiskSize && m_settings.testDisks.empty()))
        return "The disk is too small";
    std::optional<installer::DiskLayout> layout = readLayout(options.disk);
    if (!layout)
        return "The disk cannot be read: " + options.disk;
    if (layout->snapshot != options.snapshot || layout->size != disk->size)
        return "The disk or its partitions changed. Select the destination again.";
    const bool uefi = std::filesystem::exists("/sys/firmware/efi");
    std::optional<installer::PartitionPlan> plan = erase
            ? installer::PartitionPlan::eraseDisk(std::move(*layout), uefi)
            : installer::PartitionPlan::fromMap(options.partitioning, std::move(*layout));
    if (!plan)
        return "The partitions on the disk changed; look at them again";
    if (const std::string problem = plan->problem(uefi); !problem.empty())
        return problem;
    if (planned)
        *planned = std::move(*plan);
    if (const std::string problem = accountProblem(options); !problem.empty())
        return problem;
    if (!tilanux::accounts::isValidHostName(options.hostName))
        return "Not a valid computer name: " + options.hostName;
    if (!installer::isValidTimeZone(options.timeZone))
        return "Not a time zone: " + options.timeZone;
    if (!options.language.empty() && !installer::isValidLocale(options.language))
        return "Not a locale the system can use: " + options.language;
    if (!options.picture.empty() && !installer::isValidPictureName(options.picture))
        return "Not an account picture: " + options.picture;
    return {};
}

void InstallationRequestHandler::start(installer::Options options)
{
    if (!storageIdle(m_bus, options.disk)) {
        finished("Check Disk Utility for unfinished operations and retry.");
        return;
    }
    // Again now that it is authorized: the disk may have changed meanwhile.
    installer::PartitionPlan plan;
    if (const std::string problem = checkOptions(options, &plan); !problem.empty()) {
        finished(problem);
        return;
    }
    if (const std::string problem = recordJob(); !problem.empty()) {
        finished(problem);
        return;
    }
    m_phase = "running";
    m_stage = installer::kStagePrepare;
    m_object->emitPropertiesChanged({"Running"});
    if (m_thread.joinable())
        m_thread.join();

    const tilanux::base::LoopHandle loop = tilanux::base::EventLoop::current()->handle();
    m_thread = std::thread([this, loop, paths = m_settings.paths, options = std::move(options),
                            plan = std::move(plan)]() mutable {
        InstallationExecution job(std::move(paths), std::move(options), std::move(plan));
        job.onProgress = [this, loop](const std::string& stage, double fraction) {
            loop.post([this, stage, fraction] {
                m_stage = stage;
                m_fraction = fraction;
                m_object->emitSignal("Progress", stage, fraction);
            });
        };
        const std::string error = job.run();
        loop.post([this, error] { finished(error); });
    });
}

bool InstallationRequestHandler::interrupted() const
{
    std::error_code error;
    const bool recorded = std::filesystem::exists(m_settings.paths.jobRecord, error);
    // A record that cannot be looked at may be there.
    return !active() && (recorded || error);
}

std::string InstallationRequestHandler::recordJob()
{
    const std::filesystem::path record(m_settings.paths.jobRecord);
    std::error_code error;
    std::filesystem::create_directories(record.parent_path(), error);
    const int fd = ::open(record.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0)
        return std::string("Cannot record the installation in ") + record.string() + ": " + std::strerror(errno);
    ::close(fd);
    return {};
}

void InstallationRequestHandler::finished(const std::string& error)
{
    const bool dispatched = m_phase == "running";
    if (m_thread.joinable())
        m_thread.join();
    // The job's outcome is known now; without the record a later request is
    // refused as after an interruption.
    std::error_code removal;
    if (dispatched && !std::filesystem::remove(m_settings.paths.jobRecord, removal)) {
        CF_WARNING(kLog) << "tilanux-installer: cannot remove the installation record:" << removal.message();
    }
    m_diskLock = {};
    m_session = {};
    m_phase = error.empty() ? "succeeded" : "failed";
    m_error = error;
    m_powerInhibition->release();
    if (!error.empty())
        CF_WARNING(kLog) << "tilanux-installer: installation failed:" << error;
    m_object->emitPropertiesChanged({"Running"});
    m_object->emitSignal("Finished", error.empty(), error);
    m_idleTimer.start();
}
