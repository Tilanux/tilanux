// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallerService.h"

#include "Layout.h"

#include "base/BlockDeviceLock.h"
#include "base/EventLoop.h"
#include "base/File.h"
#include "base/Logging.h"
#include "base/Strings.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <tuple>

namespace dbus = tilanux::base::dbus;
namespace strings = tilanux::base::strings;

static const tilanux::base::LogCategory kLog("tilanux.installer");

static constexpr char kAction[] = "org.tilanux.installer.install";

// polkit's Subject: a kind and its details.
using PolkitSubject = std::tuple<std::string, dbus::VariantMap>;

// A name the live image's system accounts already take.
static bool isSystemAccount(const std::string& name)
{
    const std::optional<std::string> passwd = tilanux::base::file::read("/etc/passwd");
    if (!passwd)
        return false;
    for (const std::string& line : strings::split(*passwd, '\n')) {
        const std::vector<std::string> fields = strings::split(line, ':');
        if (fields.size() < 3 || fields[0] != name)
            continue;
        const std::optional<unsigned> uid = strings::toNumber<unsigned>(fields[2]);
        return !uid || *uid < 1000 || *uid == 65534;
    }
    return false;
}

InstallerService::InstallerService(Settings settings)
    : m_settings(std::move(settings))
{
    m_idleTimer.setSingleShot(true);
    m_idleTimer.setInterval(std::chrono::seconds(60));
    m_idleTimer.onTimeout = [this] {
        if (!m_running && !m_authorizing && onIdle)
            onIdle();
    };
    m_idleTimer.start();
}

InstallerService::~InstallerService()
{
    if (m_thread.joinable())
        m_thread.join();
}

bool InstallerService::exportTo(dbus::Connection* bus)
{
    m_bus = bus;
    m_keepAwake = std::make_unique<KeepAwake>(bus);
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
    m_object->addProperty("Running", [this] { return m_running || m_authorizing; });
    m_object->addSignal("Progress", "sd", {"stage", "fraction"});
    m_object->addSignal("Finished", "bs", {"success", "error"});
    return m_object->publish();
}

std::vector<Disk> InstallerService::disks() const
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

void InstallerService::getLayout(dbus::MethodCall& call)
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
    const auto objects = manager.call("GetManagedObjects").value<InstallerService::StorageObjects>();
    return objects && InstallerService::jobsAllowInstallation(*objects, disk);
}

bool InstallerService::jobsAllowInstallation(const StorageObjects& objects, const std::string& disk)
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

void InstallerService::install(dbus::MethodCall& call)
{
    m_idleTimer.start();

    dbus::VariantMap map;
    call.read(map);
    const std::optional<installer::Options> options = installer::optionsFromMap(map);
    if (!options) {
        call.replyError("org.freedesktop.DBus.Error.InvalidArgs", "Incomplete options");
        return;
    }
    if (m_running || m_authorizing) {
        call.replyError("org.tilanux.Installer.Error.Busy", "An installation is running");
        return;
    }
    if (const std::string problem = checkOptions(*options, nullptr); !problem.empty()) {
        call.replyError("org.freedesktop.DBus.Error.InvalidArgs", problem);
        return;
    }

    auto lock = tilanux::base::lockDisk(options->disk, tilanux::base::DiskAccess::Installation);
    if (!lock.isValid() || !storageIdle(m_bus, options->disk)) {
        call.replyError("org.tilanux.Installer.Error.Busy", "Finish disk operations and select the destination again.");
        return;
    }
    m_diskLock = std::move(lock);
    dbus::Message check = m_bus->newMethodCall("org.freedesktop.PolicyKit1", "/org/freedesktop/PolicyKit1/Authority",
                                               "org.freedesktop.PolicyKit1.Authority", "CheckAuthorization");
    const PolkitSubject subject {"system-bus-name", {{"name", dbus::Variant(call.message().sender())}}};
    // 1: the user may be asked, where the policy wants a password.
    check.append(subject, std::string(kAction), std::map<std::string, std::string>(), uint32_t(1), std::string());

    m_authorizing = true;
    m_object->emitPropertiesChanged({"Running"});
    dbus::MethodCall request = call;
    m_authorization = m_bus->callAsync(
            check,
            [this, request, options = *options](const dbus::Reply& reply) mutable {
                m_authorizing = false;
                m_idleTimer.start();

                bool authorized = false;
                std::tuple<bool, bool, std::map<std::string, std::string>> result;
                if (reply.read(result))
                    authorized = std::get<0>(result);
                else
                    CF_WARNING(kLog) << "tilanux-installer: polkit check failed:" << reply.error().message;

                if (!authorized) {
                    m_diskLock = {};
                    m_object->emitPropertiesChanged({"Running"});
                    request.replyError("org.freedesktop.DBus.Error.AccessDenied", "Not authorized to install");
                    return;
                }
                request.reply();
                start(options);
            },
            std::chrono::minutes(5));
}

std::string InstallerService::checkOptions(const installer::Options& options, installer::PartitionPlan* planned) const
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
    if (!installer::isValidUserName(options.userName) || isSystemAccount(options.userName))
        return "Not a user name that can be used: " + options.userName;
    if (options.password.empty() || options.password.find_first_of(":\n") != std::string::npos)
        return "Not a password that can be set";
    if (!strings::isValidUtf8(options.fullName))
        return "Not a valid full name";
    if (!installer::isValidHostName(options.hostName))
        return "Not a valid computer name: " + options.hostName;
    if (!installer::isValidTimeZone(options.timeZone))
        return "Not a time zone: " + options.timeZone;
    if (!options.language.empty() && !installer::isValidLocale(options.language))
        return "Not a locale the system can use: " + options.language;
    if (!options.picture.empty() && !installer::isValidPictureName(options.picture))
        return "Not an account picture: " + options.picture;
    return {};
}

void InstallerService::start(const installer::Options& options)
{
    if (!storageIdle(m_bus, options.disk)) {
        m_diskLock = {};
        m_object->emitPropertiesChanged({"Running"});
        m_object->emitSignal("Finished", false, std::string("Check Disk Utility for unfinished operations and retry."));
        return;
    }
    // Again now that it is authorized: the disk may have changed meanwhile.
    installer::PartitionPlan plan;
    if (const std::string problem = checkOptions(options, &plan); !problem.empty()) {
        m_object->emitPropertiesChanged({"Running"});
        m_diskLock = {};
        m_object->emitSignal("Finished", false, problem);
        return;
    }
    m_running = true;
    m_keepAwake->hold();
    m_object->emitPropertiesChanged({"Running"});
    if (m_thread.joinable())
        m_thread.join();

    const tilanux::base::LoopHandle loop = tilanux::base::EventLoop::current()->handle();
    m_thread = std::thread([this, loop, paths = m_settings.paths, options, plan = std::move(plan)] {
        InstallJob job(paths, options, plan);
        job.onProgress = [this, loop](const std::string& stage, double fraction) {
            loop.post([this, stage, fraction] { m_object->emitSignal("Progress", stage, fraction); });
        };
        const std::string error = job.run();
        loop.post([this, error] { finished(error); });
    });
}

void InstallerService::finished(const std::string& error)
{
    if (m_thread.joinable())
        m_thread.join();
    m_diskLock = {};
    m_running = false;
    m_keepAwake->release();
    if (!error.empty())
        CF_WARNING(kLog) << "tilanux-installer: installation failed:" << error;
    m_object->emitPropertiesChanged({"Running"});
    m_object->emitSignal("Finished", error.empty(), error);
    m_idleTimer.start();
}
