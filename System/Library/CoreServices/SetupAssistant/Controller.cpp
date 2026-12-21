// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "State.h"

#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <shadow.h>
#include <sys/file.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>

namespace tilanux::setup {
namespace {
constexpr auto identity = "tilanux-setup";
constexpr auto runtime = "/run/tilanux-setup";
constexpr auto assistant = "/usr/libexec/tilanux-setup-assistant";

class Child
{
public:
    Child() : m_pid(fork()) { require(m_pid >= 0, Result::State); }
    Child(const Child &) = delete;
    Child &operator=(const Child &) = delete;
    ~Child()
    {
        if (m_pid > 0) {
            kill(m_pid, SIGTERM);
            wait();
        }
    }
    bool child() const { return m_pid == 0; }
    bool wait()
    {
        int status = 0;
        pid_t pid;
        do { pid = waitpid(m_pid, &status, 0); } while (pid < 0 && errno == EINTR);
        m_pid = -1;
        return pid > 0 && WIFEXITED(status) && !WEXITSTATUS(status);
    }
private:
    pid_t m_pid;
};

void run()
{
    const auto *pw = getpwnam(identity);
    require(pw && pw->pw_uid && pw->pw_uid < 1000 && pw->pw_gid && pw->pw_gid < 1000
            && std::string_view(pw->pw_shell) == "/usr/sbin/nologin" && std::string_view(pw->pw_dir) == runtime,
            Result::State);
    const uid_t uid = pw->pw_uid;
    const gid_t gid = pw->pw_gid;
    const auto *shadow = getspnam(identity);
    require(shadow && (shadow->sp_pwdp[0] == '!' || shadow->sp_pwdp[0] == '*'), Result::State);
    const auto *render = getgrnam("render");
    require(render && render->gr_gid, Result::State);
    const auto graphics = render->gr_gid;
    require(!mkdir(runtime, 0700) || errno == EEXIST, Result::State);
    ScopedFd directory(open(runtime, O_NOFOLLOW | O_DIRECTORY | O_CLOEXEC));
    require(directory.isValid() && !fchown(directory.get(), uid, gid) && !fchmod(directory.get(), 0700), Result::State);

    auto splashCommand = [](bool deactivate) {
        Child splash;
        if (splash.child()) {
            if (deactivate)
                execl("/usr/bin/plymouth", "plymouth", "deactivate", nullptr);
            else
                execl("/usr/bin/plymouth", "plymouth", "quit", "--retain-splash", nullptr);
            _exit(1);
        }
        require(splash.wait(), Result::State);
    };
    bool retained = !access("/run/plymouth/pid", F_OK);
    if (retained)
        splashCommand(true);
    int notify[2];
    require(!pipe2(notify, O_CLOEXEC), Result::State);
    ScopedFd ready(notify[0]), writer(notify[1]);
    Child seat;
    if (seat.child()) {
        if (!fcntl(writer.get(), F_SETFD, 0))
            execl("/usr/sbin/seatd", "seatd", "-g", identity, "-n", std::to_string(writer.get()).c_str(), nullptr);
        _exit(1);
    }
    writer.reset();
    char byte;
    require(read(ready.get(), &byte, 1) == 1, Result::State);

    // Only this child receives the other endpoint. No listening socket,
    // desktop session or public privileged service exists during setup.
    int pair[2];
    require(!socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, pair), Result::State);
    ScopedFd controller(pair[0]), display(pair[1]);
    Child ui;
    if (ui.child()) {
        if (setgroups(1, &graphics) || setgid(gid) || setuid(uid) || prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)
            || chdir(runtime) || clearenv() || setenv("HOME", runtime, 1) || setenv("XDG_RUNTIME_DIR", runtime, 1)
            || setenv("LIBSEAT_BACKEND", "seatd", 1) || setenv("LANG", "en_US.UTF-8", 1)
            || dup2(display.get(), STDIN_FILENO) < 0)
            _exit(1);
        execl(assistant, assistant, nullptr);
        _exit(1);
    }
    display.reset();
    while (true) {
        Request request{};
        if (recv(controller.get(), &request, sizeof request, MSG_TRUNC) != sizeof request)
            throw Result::Disconnected;
        // One-way notification on the same ordered packet socket as setup.
        if (request.operation == Operation::Presented) {
            request.clear();
            if (retained)
                splashCommand(false);
            retained = false;
            continue;
        }
        Reply reply{};
        try {
            reply = process(request);
        } catch (Result error) {
            reply.result = error;
        } catch (const std::exception &) {
            reply.result = Result::State;
        }
        request.clear();
        if (send(controller.get(), &reply, sizeof reply, MSG_NOSIGNAL) != sizeof reply)
            throw Result::Disconnected;
        if (reply.result == Result::Complete)
            break;
    }
    require(ui.wait(), Result::Disconnected);
}
} // namespace
} // namespace tilanux::setup

int main()
{
    using namespace tilanux;
    using namespace tilanux::setup;
    if (getuid() || geteuid())
        return 1;
    umask(0077);
    const rlimit limit{};
    if (setrlimit(RLIMIT_CORE, &limit) || prctl(PR_SET_DUMPABLE, 0))
        return 1;
    signal(SIGPIPE, SIG_IGN);
    ScopedFd lock(open("/run/tilanux-first-start.lock", O_CREAT | O_NOFOLLOW | O_RDWR | O_CLOEXEC, 0600));
    if (!lock.isValid() || flock(lock.get(), LOCK_EX | LOCK_NB))
        return 1;
    try {
        if (configured())
            return 0;
    } catch (...) {
        // Present an actionable storage or state error on the restricted seat.
    }
    try {
        run();
        if (configured())
            return 0;
    } catch (...) {
        std::fprintf(stderr, "Setup interrupted. Check Data and setup state, then restart tilanux-dm.service.\n");
    }
    return 1;
}
