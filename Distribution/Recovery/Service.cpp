// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Install.h"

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
#include <unistd.h>

namespace tilanux::recovery {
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
    char *session = nullptr;
    require(sd_pid_get_session(pid, &session) >= 0, "Local session required");
    std::unique_ptr<char, decltype(&free)> owner(session, free);
    require(sd_session_is_active(session) == 1 && sd_session_is_remote(session) == 0, "Active recovery console required");
    uint32_t main = 0;
    auto bus = systemBus();
    require(sd_bus_get_property_trivial(bus.get(), "org.freedesktop.systemd1",
            "/org/freedesktop/systemd1/unit/tilanux_2drecovery_2eservice", "org.freedesktop.systemd1.Service",
            "MainPID", nullptr, 'u', &main) >= 0 && main == static_cast<uint32_t>(pid)
            && fs::read_symlink(Path("/proc") / std::to_string(pid) / "exe") == "/usr/bin/tilanux-installer",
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

std::string uuid()
{
    return line("/proc/sys/kernel/random/uuid");
}

class Service {
    Bus bus = systemBus();
    const int wake = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    std::mutex mutex;
    Stage stage = Stage::Idle;
    Source source = Source::Offline;
    std::string job;
    std::string releaseName;
    std::string message;
    std::string history;
    std::vector<Plan> plans;
    std::optional<Release> release;
    size_t selection = 0;
    std::jthread worker;

    void update(Stage next, std::string detail)
    {
        std::lock_guard lock(mutex);
        stage = next;
        message = std::move(detail);
        notify();
    }

    void notify()
    {
        // Only fixed event names reach the export, never device identifiers,
        // account information, network names, credentials or raw exceptions.
        static constexpr std::array events{"Idle", "Checking source", "Inspecting storage", "Destinations ready",
                                           "Review", "Preflight", "Deployment", "Verification", "Completed", "Stopped"};
        const std::string event = events.at(static_cast<size_t>(stage));
        std::clog << "Recovery " << event << std::endl;
        history += event + "\n";
        while (history.size() > 1024)
            history.erase(0, history.find('\n') + 1);
        const uint64_t one = 1;
        if (write(wake, &one, sizeof(one)) < 0 && errno != EAGAIN)
            perror("Installer notification");
    }

    bool idle() const
    {
        return stage == Stage::Idle || stage == Stage::Complete || stage == Stage::Failed;
    }

    void reset()
    {
        job.clear();
        release.reset();
        plans.clear();
        selection = 0;
        releaseName = "Tilanux Recovery " + line("/usr/lib/tilanux/sequence");
        stage = Stage::Idle;
        message = "Choose an installation source or a utility. Unencrypted UEFI/GPT only.";
        if (fs::exists(work / "installation")) {
            const auto last = line(work / "installation");
            message += last.ends_with(" unmounted") ? "\nLast installation verified and unmounted."
                                                   : "\nInterrupted installation. Inspect the target before retrying.";
        }
        if (!history.empty())
            message += "\nLast events\n" + history.substr(history.size() > 128 ? history.size() - 128 : 0);
    }

    void start(bool commit, std::string user = {}, int credential = -1)
    {
        worker = std::jthread([this, commit, user = std::move(user), credential](std::stop_token token) {
            struct Channel { int fd; ~Channel() { if (fd >= 0) close(fd); } } channel{credential};
            try {
                require(!unshare(CLONE_NEWNS) && !mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr),
                        "Private mounts unavailable");
                const auto progress = [this](Stage next, const std::string &text) { update(next, text); };
                if (commit) {
                    const auto guard = inhibit();
                    executePlan(plans.at(selection), release ? &*release : nullptr, source, job, progress, user, channel.fd);
                    update(Stage::Complete, release ? "System and offline recovery verified. Remove external media before restarting."
                                                    : "Operation verified.");
                    return;
                }
                std::optional<Release> candidate;
                if (source == Source::Network || source == Source::Offline)
                    candidate = acquire(source, token, progress);
                require(!token.stop_requested(), "Cancelled before writing");
                update(Stage::Inspect, "Reading disk identities and available space");
                std::string diagnostics;
                auto available = inspect(source, candidate ? &*candidate : nullptr, diagnostics);
                require(!available.empty(), "No eligible destination. " + diagnostics);
                std::lock_guard lock(mutex);
                require(!token.stop_requested(), "Cancelled before writing");
                release = std::move(candidate);
                if (release)
                    releaseName = release->id;
                plans = std::move(available);
                message = "No changes have been made. " + diagnostics;
                stage = Stage::Select;
                notify();
            } catch (const std::exception &error) {
                update(Stage::Failed, error.what());
            }
        });
    }

    int status(sd_bus_message *request)
    {
        sd_bus_message *raw = nullptr;
        require(sd_bus_message_new_method_return(request, &raw) >= 0, "Status reply");
        Message reply(raw, sd_bus_message_unref);
        require(sd_bus_message_append(raw, "suss", job.c_str(), static_cast<uint32_t>(stage), releaseName.c_str(),
                message.c_str()) >= 0 && sd_bus_message_open_container(raw, 'a', "s") >= 0, "Status fields");
        if (stage == Stage::Select) {
            for (const auto &plan : plans)
                require(sd_bus_message_append(raw, "s", plan.title.c_str()) >= 0, "Plan");
        }
        require(sd_bus_message_close_container(raw) >= 0 && sd_bus_message_append(raw, "sb",
                stage == Stage::Review ? plans.at(selection).challenge.c_str() : "",
                stage == Stage::Review && plans.at(selection).administrator) >= 0, "Confirmation");
        return sd_bus_send(bus.get(), raw, nullptr);
    }

    int dispatch(sd_bus_message *request)
    {
        authorize(request);
        const std::string_view method = sd_bus_message_get_member(request);
        std::lock_guard lock(mutex);
        if (method == "Status")
            return status(request);
        if (method == "Begin") {
            uint32_t value = 0;
            require(stage == Stage::Idle && sd_bus_message_read(request, "u", &value) > 0
                    && value <= static_cast<uint32_t>(Source::Export), "Finish the current operation first");
            source = static_cast<Source>(value);
            if (source == Source::Export)
                publish(work / "diagnostics", history.empty() ? "No completed operations\n" : history);
            job = uuid();
            stage = Stage::Acquire;
            message = "Checking the selected source";
            start(false);
        } else if (method == "Power") {
            int restart = 0;
            require(idle() && sd_bus_message_read(request, "b", &restart) > 0, "Recovery is busy");
            auto login = systemBus();
            require(sd_bus_call_method(login.get(), "org.freedesktop.login1", "/org/freedesktop/login1",
                    "org.freedesktop.login1.Manager", restart ? "Reboot" : "PowerOff", nullptr, nullptr, "b", 0) >= 0,
                    "Power request declined");
        } else {
            const char *id = nullptr;
            require(sd_bus_message_read(request, "s", &id) > 0 && id && !job.empty() && job == id, "Stale job");
            if (method == "Cancel") {
                require(stage < Stage::Prepare || idle(), "Cannot cancel critical writes");
                if (stage == Stage::Acquire || stage == Stage::Inspect)
                    worker.request_stop();
                else
                    reset();
            } else if (method == "Select") {
                uint32_t index = 0;
                require(stage == Stage::Select && sd_bus_message_read(request, "u", &index) > 0
                        && index < plans.size(), "Invalid plan");
                selection = index;
                const auto &plan = plans.at(index);
                stage = Stage::Review;
                message = plan.effects + "\nType " + plan.challenge + " to authorize this exact operation.";
            } else {
                const char *text = nullptr;
                require(stage == Stage::Review && sd_bus_message_read(request, "s", &text) > 0
                        && text && plans.at(selection).challenge == text, "Invalid confirmation");
                const char *user = "";
                int fd = -1;
                if (plans.at(selection).administrator) {
                    require(method == "Reinstall" && sd_bus_message_read(request, "sh", &user, &fd) > 0 && user
                            && strnlen(user, 33) <= 32 && fd >= 0, "Administrator required");
                } else {
                    require(method == "Confirm", "Unexpected credential");
                }
                stage = Stage::Prepare;
                message = "Rechecking the authorized plan";
                const int copy = fd < 0 ? -1 : fcntl(fd, F_DUPFD_CLOEXEC, 3);
                try {
                    require(fd < 0 || copy >= 0, "Credential channel unavailable");
                    start(true, user, copy);
                } catch (...) {
                    if (copy >= 0)
                        close(copy);
                    stage = Stage::Review;
                    throw;
                }
            }
        }
        notify();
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
        reset();
        static const sd_bus_vtable methods[] = {
            SD_BUS_VTABLE_START(0),
            SD_BUS_METHOD("Status", "", "sussassb", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Begin", "u", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Select", "su", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Confirm", "ss", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Reinstall", "sssh", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Cancel", "s", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_METHOD("Power", "b", "", call, SD_BUS_VTABLE_UNPRIVILEGED),
            SD_BUS_SIGNAL("Changed", "", 0),
            SD_BUS_VTABLE_END};
        require(wake >= 0 && sd_bus_add_object_vtable(bus.get(), nullptr, installer::kPath, installer::kService,
                methods, this) >= 0 && sd_bus_request_name(bus.get(), installer::kService, 0) >= 0, "Installer service");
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
                throw std::runtime_error("Installer poll");
            }
            if (fds[1].revents & POLLIN) {
                uint64_t count = 0;
                require(::read(wake, &count, sizeof(count)) == sizeof(count)
                        && sd_bus_emit_signal(bus.get(), installer::kPath, installer::kService, "Changed", "") >= 0,
                        "Installer notification");
            }
        }
    }
};
} // namespace
} // namespace tilanux::recovery

int main()
{
    using namespace tilanux::recovery;
    try {
        require(!geteuid() && checksum(line(work / "commit")) && line(work / "commit") == line(work / "recovery-session")
                && line("/sys/firmware/efi/fw_platform_size") == "64"
                && variable("LoaderEntrySelected") == "tilanux-recovery-" + line("/usr/lib/tilanux/sequence") + ".conf",
                "Verified recovery boot required");
        require(curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK, "TLS unavailable");
        Service{}.run();
        curl_global_cleanup();
    } catch (const std::exception &error) {
        std::cerr << "Recovery service: " << error.what() << '\n';
        return 1;
    }
}
