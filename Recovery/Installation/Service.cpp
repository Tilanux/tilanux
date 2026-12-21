// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Transaction.h"
#include "Boot.h"
#include "Deploy.h"
#include <sys/file.h>
#include <sys/utsname.h>

#include <curl/curl.h>
#include <array>
#include <iostream>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <poll.h>
#include <pwd.h>
#include <sched.h>
#include <sys/eventfd.h>
#include <sys/mount.h>
#include <systemd/sd-bus.h>
#include <systemd/sd-login.h>
#include <thread>
#include <optional>
#include <sys/stat.h>
#include "Protocol.h"
#include <unistd.h>

namespace tilanux::installation {
namespace {
using Bus = std::unique_ptr<sd_bus, decltype(&sd_bus_unref)>;
using Message = std::unique_ptr<sd_bus_message, decltype(&sd_bus_message_unref)>;

Bus systemBus()
{
    sd_bus *bus = nullptr;
    require(sd_bus_open_system(&bus) >= 0, "System bus unavailable");
    return {bus, sd_bus_unref};
}

void authorize(sd_bus_message *request)
{
    const auto *user = getpwnam("tilanux-recovery");
    require(user && user->pw_uid != 0, "Recovery user unavailable");
    const auto uid = user->pw_uid;
    sd_bus_creds *raw = nullptr;
    require(sd_bus_query_sender_creds(request, SD_BUS_CREDS_EUID | SD_BUS_CREDS_PID, &raw) >= 0, "Caller identity");
    std::unique_ptr<sd_bus_creds, decltype(&sd_bus_creds_unref)> creds(raw, sd_bus_creds_unref);
    uid_t sender = 0;
    pid_t pid = 0;
    require(sd_bus_creds_get_euid(raw, &sender) >= 0 && sender == uid && sd_bus_creds_get_pid(raw, &pid) >= 0
            && pid > 1, "Recovery controller required");
    uint32_t main = 0;
    auto bus = systemBus();
    require(sd_bus_get_property_trivial(bus.get(), "org.freedesktop.systemd1",
            "/org/freedesktop/systemd1/unit/tilanux_2drecovery_2dshell_2eservice", "org.freedesktop.systemd1.Service",
            "MainPID", nullptr, 'u', &main) >= 0 && main == static_cast<uint32_t>(pid)
            && fs::read_symlink(Path("/proc") / std::to_string(pid) / "exe") == "/usr/libexec/tilanux-recovery-shell",
            "Only the supervised recovery window may authorize operations");
}

Message inhibit()
{
    auto bus = systemBus();
    sd_bus_message *reply = nullptr;
    require(sd_bus_call_method(bus.get(), "org.freedesktop.login1", "/org/freedesktop/login1",
            "org.freedesktop.login1.Manager", "Inhibit", nullptr, &reply, "ssss",
            "sleep:shutdown:idle:handle-lid-switch:handle-power-key", "Tilanux Recovery",
            "Writing the selected disk", "block") >= 0, "Cannot inhibit shutdown");
    Message held(reply, sd_bus_message_unref);
    int fd = -1;
    require(sd_bus_message_read(reply, "h", &fd) > 0 && fd >= 0, "Missing power inhibitor");
    return held;
}

class Service {
    Bus bus = systemBus();
    const int wake = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    std::mutex mutex;
    Inspection disks;
    std::optional<Plan> plan;
    std::string peer;
    Json status{{"stage", "idle"}, {"id", ""}};
    std::jthread worker;

    void notify()
    {
        const uint64_t one = 1;
        if (write(wake, &one, sizeof(one)) < 0 && errno != EAGAIN)
            perror("Installation notification");
    }

    void start(std::string stage, auto operation)
    {
        status["stage"] = stage;
        status["detail"] = "";
        notify();
        worker = std::jthread([this, stage, operation = std::move(operation)](std::stop_token stop) mutable {
            const auto begin = std::chrono::steady_clock::now();
            const auto progress = [&](const std::string &value) {
                const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - begin);
                std::lock_guard lock(mutex);
                status["detail"] = value;
                status["seconds"] = elapsed.count();
                std::clog << "Installation " << stage << " " << elapsed.count() << "s " << value << std::endl;
                notify();
            };
            Json result;
            try {
                result = operation(stop, progress);
                if (stop.stop_requested() && stage != "writing") {
                    if (plan && stage == "acquiring")
                        plan->cancel();
                    result = {{"stage", "idle"}, {"id", ""}};
                }
            } catch (const std::exception &error) {
                std::clog << "Installation " << stage << " stopped: " << error.what() << std::endl;
                result = {{"stage", "failed"}, {"id", ""}, {"detail", error.what()}, {"incomplete", stage == "writing"}};
            }
            std::lock_guard lock(mutex);
            status = std::move(result);
            notify();
        });
    }

    int dispatch(sd_bus_message *request)
    {
        authorize(request);
        const std::string_view method = sd_bus_message_get_member(request);
        const std::string caller = sd_bus_message_get_sender(request);
        std::lock_guard lock(mutex);
        const std::string stage = status.at("stage");
        if (method == "Status")
            return sd_bus_reply_method_return(request, "s", status.dump().c_str());
        if (method == "Inspect") {
            require(stage == "idle" || stage == "failed" || stage == "targets" || stage == "complete",
                    "Finish the current operation first");
            plan.reset();
            peer = caller;
            status["id"] = uuid();
            start("inspecting", [this, job = status.at("id")](auto, auto) {
                if (enrollmentRequired()) {
                    const auto cert = Path("/") / bootSource / "tilanux.der";
                    const Handle key(cert, O_RDONLY);
                    return Json{{"id", job}, {"stage", "targets"}, {"targets", Json::array()},
                                {"enroll", digest(key.fd, fs::file_size(cert))}};
                }
                disks = inspect();
                if (!disks.diagnostic.empty())
                    std::clog << "Installation discovery " << disks.diagnostic << std::endl;
                Json list = Json::array();
                for (const auto &target : disks.targets)
                    list.push_back(target.description());
                return Json{{"id", job}, {"stage", "targets"}, {"targets", list}, {"detail", disks.diagnostic}};
            });
        } else {
            const char *id = nullptr;
            require(sd_bus_message_read(request, "s", &id) > 0 && id && *id && status.at("id") == id, "Stale plan");
            if (method == "Cancel") {
                require(stage != "writing" && stage != "enrolling" && stage != "cancelling", "Critical writes in progress");
                if (stage == "planning" || stage == "acquiring" || stage == "inspecting")
                    worker.request_stop();
                else
                    start("cancelling", [this, stage](auto, auto) {
                        if (stage == "review" || stage == "erase")
                            plan->cancel();
                        plan.reset();
                        return Json{{"stage", "idle"}, {"id", ""}};
                    });
            } else {
                require(caller == peer, "Recovery controller changed. Cancel and inspect again.");
                if (method == "Enroll") {
                    const char *pin = nullptr;
                    require(stage == "targets" && status.contains("enroll")
                            && sd_bus_message_read(request, "s", &pin) > 0 && pin && strlen(pin) <= 16,
                            "Invalid enrollment request");
                    start("enrolling", [code = std::string(pin)](auto, auto) mutable {
                        requestEnrollment(std::move(code));
                        return Json{{"stage", "pending"}, {"id", ""}};
                    });
                } else if (method == "Plan") {
                    require(!status.contains("enroll"), "Secure Boot enrollment required");
                    uint32_t index = 0;
                    const char *policy = nullptr;
                    require(stage == "targets" && sd_bus_message_read(request, "us", &index, &policy) > 0
                            && index < disks.targets.size() && policy, "Invalid selection");
                    start("planning", [this, index, intent = policyFor(policy)](auto stop, auto) {
                        plan = prepare(disks, index, intent, stop);
                        return Json{{"stage", "planned"}, {"id", plan->id}, {"plan", plan->summary}};
                    });
                } else if (method == "Acquire") {
                    require(stage == "planned", "Review the selected staging plan");
                    start("acquiring", [this](auto stop, auto progress) {
                        plan->acquireFiles(stop, progress);
                        return Json{{"stage", "review"}, {"id", plan->id}, {"plan", plan->summary}, {"consent", uuid()}};
                    });
                } else {
                    const char *consent = nullptr;
                    require((((method == "Commit" || method == "CommitPackages") && stage == "review") || (method == "Erase" && stage == "erase"))
                            && sd_bus_message_read(request, "s", &consent) > 0 && consent
                            && status.at("consent") == consent && plan && plan->id == id, "Invalid confirmation");
                    if (method == "CommitPackages") {
                        const char *items = nullptr;
                        require(sd_bus_message_read(request, "s", &items) > 0 && items, "Package selection missing");
                        plan->selectPackages(items);
                    }
                    if (method == "Commit" && plan->policy == Policy::CleanInstallation) {
                        status["stage"] = "erase";
                        status["consent"] = uuid();
                        notify();
                    } else {
                        require((method == "Erase") == (plan->policy == Policy::CleanInstallation), "Wrong policy");
                        start("writing", [this](auto stop, auto progress) {
                            auto guard = inhibit();
                            plan->commit(stop, progress);
                            return Json{{"stage", "complete"}, {"id", ""},
                                        {"remaining", plan->summary.value("remaining", Json::array())}};
                        });
                    }
                }
            }
        }
        return sd_bus_reply_method_return(request, "");
    }

    static int call(sd_bus_message *request, void *data, sd_bus_error *error)
    {
        try {
            return static_cast<Service *>(data)->dispatch(request);
        } catch (const std::exception &failure) {
            std::cerr << "Recovery request " << sd_bus_message_get_member(request)
                      << " refused: " << failure.what() << '\n';
            return sd_bus_error_set(error, SD_BUS_ERROR_ACCESS_DENIED, failure.what());
        }
    }

public:
    ~Service()
    {
        worker.request_stop();
        if (worker.joinable())
            worker.join();
        if (wake >= 0)
            close(wake);
    }

    void run()
    {
        privateDirectory(work);
        static const sd_bus_vtable methods[] = {
            SD_BUS_VTABLE_START(0),
            SD_BUS_METHOD("Status", "", "s", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Inspect", "", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Enroll", "ss", "", call, SD_BUS_VTABLE_UNPRIVILEGED | SD_BUS_VTABLE_SENSITIVE),
            SD_BUS_METHOD("Plan", "sus", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Acquire", "s", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("CommitPackages", "sss", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Commit", "ss", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Erase", "ss", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Cancel", "s", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_SIGNAL("Changed", "", 0),
            SD_BUS_VTABLE_END};
        require(wake >= 0 && sd_bus_add_object_vtable(bus.get(), nullptr, servicePath, serviceName,
                methods, this) >= 0 && sd_bus_request_name(bus.get(), serviceName, 0) >= 0, "Installation service");
        for (;;) {
            const int processed = sd_bus_process(bus.get(), nullptr);
            require(processed >= 0, "System bus disconnected");
            if (processed)
                continue;
            const int events = sd_bus_get_events(bus.get());
            require(events >= 0, "Bus events");
            pollfd fds[] = {{sd_bus_get_fd(bus.get()), static_cast<short>(events), 0}, {wake, POLLIN, 0}};
            if (poll(fds, 2, -1) < 0) {
                if (errno == EINTR)
                    continue;
                throw std::runtime_error("Installation poll");
            }
            if (fds[1].revents & POLLIN) {
                uint64_t count = 0;
                require(::read(wake, &count, sizeof(count)) == sizeof(count)
                        && sd_bus_emit_signal(bus.get(), servicePath, serviceName, "Changed", "") >= 0,
                        "Installation notification");
            }
        }
    }
};

// systemd starts this operation only after the shell has presented its
// utilities and signalled READY, with the independent services running.
void recordStartup(const Source &source)
{
    require(!source.external, "External media cannot certify installed Recovery");
    const Image image(parse(readFile(medium / "metadata/prepared.json", 8192)));
    if (source.token != image.id)
        return; // The user selected the retained predecessor.
    struct utsname kernel{};
    require(!uname(&kernel) && kernel.release == image.abi
            && parse(readFile("/usr/lib/tilanux/release.json")).at("id") == image.id
            && fs::is_regular_file(Path("/usr/lib/modules") / image.abi / "modules.dep"), "Recovery version mismatch");
    const auto record = parse(readFile(medium / "metadata" / associationFile, 8192));
    const auto disks = inventory();
    const Disk *disk = nullptr;
    const Partition *role = nullptr;
    for (const auto &candidate : disks) {
        for (const auto &part : candidate.parts) {
            if (part.guid != source.partition && part.uuid != source.filesystem)
                continue;
            require(!disk && record.at("disk") == candidate.guid && part.guid == source.partition
                    && part.uuid == source.filesystem && part.type == linuxType && part.format == "ext4"
                    && source.device == node(candidate, part.number), "Ambiguous Recovery source");
            disk = &candidate;
            role = &part;
        }
    }
    require(disk && role, "Missing Recovery device");
    image.checkRuntime(medium);
    const Handle lock(medium, O_RDONLY | O_DIRECTORY);
    require(!flock(lock.fd, LOCK_EX | LOCK_NB) && runningSource() == source, "Recovery is in use");
    require(run({"/usr/bin/systemctl", "is-active", "tilanux-recovery-shell", "tilanux-installation",
                 "NetworkManager", "udisks2", "seatd", "polkit"}) == "active\nactive\nactive\nactive\nactive\nactive\n",
            "Recovery services are not ready");
    Mounts mounts;
    mounts.manageSource();
    checkVolume(*disk, *role, medium);
    require(parse(readFile(medium / "metadata/prepared.json", 8192)) == image.metadata, "Selection changed");
    image.recordReady(medium, *role);
    mounts.close();
    require(runningSource() == source, "Recovery source did not return to read-only");
    std::cout << "Recovery ready " << image.id << '\n';
}
} // namespace
} // namespace tilanux::installation

int main(int argc, char **argv)
{
    using namespace tilanux::installation;
    try {
        require(!geteuid() && line("/sys/firmware/efi/fw_platform_size") == "64", "Requires 64-bit UEFI");
        umask(0077);
        const auto source = runningSource();
        if (argc == 2 && std::string_view(argv[1]) == "--ready") {
            recordStartup(source);
            return 0;
        }
        require(argc == 1, "Unknown Recovery command");
        require(curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK, "TLS unavailable");
        Service{}.run();
        curl_global_cleanup();
    } catch (const std::exception &error) {
        std::cerr << "Recovery service: " << error.what() << '\n';
        return 1;
    }
}
