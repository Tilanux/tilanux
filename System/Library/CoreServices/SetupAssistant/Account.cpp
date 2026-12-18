// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "State.h"

#include <acl/libacl.h>
#include <algorithm>
#include <fcntl.h>
#include <fstream>
#include <grp.h>
#include <memory>
#include <pwd.h>
#include <regex>
#include <set>
#include <shadow.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "base/Paths.h"
#include "base/Settings.h"

namespace tilanux::setup {
namespace {
namespace fs = std::filesystem;
using Args = std::vector<std::string>;

bool waitFor(pid_t child)
{
    int status = 0;
    pid_t result;
    do { result = waitpid(child, &status, 0); } while (result < 0 && errno == EINTR);
    return result == child && WIFEXITED(status) && !WEXITSTATUS(status);
}

// No shell. chpasswd consumes the one credential through a private pipe.
void command(Result error, const Args &args, std::string_view input = {})
{
    int pipe[2];
    require(!pipe2(pipe, O_CLOEXEC), error);
    ScopedFd source(pipe[0]), sink(pipe[1]);
    std::vector<char *> argv;
    for (const auto &argument : args)
        argv.push_back(const_cast<char *>(argument.c_str()));
    argv.push_back(nullptr);
    const pid_t child = fork();
    require(child >= 0, error);
    if (!child) {
        if (dup2(source.get(), STDIN_FILENO) >= 0)
            execv(argv[0], argv.data());
        _exit(127);
    }
    source.reset();
    const bool sent = input.empty() || write(sink.get(), input.data(), input.size()) == ssize_t(input.size());
    sink.reset();
    require(waitFor(child) && sent, error);
}

std::string_view field(const auto &value, Result error)
{
    const auto size = strnlen(value, sizeof value);
    require(size < sizeof value && size > 0, error);
    return {value, size};
}

void reserveAcl(const Path &path, acl_type_t type, std::set<unsigned> &ids)
{
    const std::unique_ptr<struct __acl_ext, decltype(&acl_free)> acl(acl_get_file(path.c_str(), type), acl_free);
    require(bool(acl), Result::Storage);
    acl_entry_t entry;
    int next = ACL_FIRST_ENTRY;
    for (;;) {
        const int result = acl_get_entry(acl.get(), next, &entry);
        require(result >= 0, Result::Storage);
        if (!result)
            break;
        next = ACL_NEXT_ENTRY;
        acl_tag_t tag;
        require(!acl_get_tag_type(entry, &tag), Result::Storage);
        if (tag != ACL_USER && tag != ACL_GROUP)
            continue;
        const std::unique_ptr<void, decltype(&acl_free)> id(acl_get_qualifier(entry), acl_free);
        require(bool(id), Result::Storage);
        const auto number = *static_cast<unsigned *>(id.get());
        if (number >= 1000 && number <= 60000)
            ids.insert(number);
    }
}

unsigned availableId()
{
    std::set<unsigned> ids;
    for (const auto &entry : fs::recursive_directory_iterator("/home")) {
        struct stat file{};
        require(!lstat(entry.path().c_str(), &file), Result::Storage);
        for (auto id : {file.st_uid, file.st_gid})
            if (id >= 1000 && id <= 60000)
                ids.insert(id);
        if (!S_ISLNK(file.st_mode))
            reserveAcl(entry.path(), ACL_TYPE_ACCESS, ids);
        if (S_ISDIR(file.st_mode))
            reserveAcl(entry.path(), ACL_TYPE_DEFAULT, ids);
    }
    for (unsigned id = 1000; id <= 60000; ++id) {
        if (ids.contains(id))
            continue;
        errno = 0;
        if (!getpwuid(id) && !errno && !getgrgid(id) && !errno)
            return id;
    }
    throw Result::Conflict;
}

void validate(const Json &record)
{
    const auto name = record.at("user").get<std::string>();
    require(std::regex_match(name, std::regex("[a-z][a-z0-9_-]{0,30}")), Result::Name);
    const auto host = record.at("host").get<std::string>();
    require(host != "localhost" && std::regex_match(host, std::regex("[a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?")),
            Result::Computer);
    const auto zone = record.at("zone").get<std::string>();
    require(zone.size() < 96 && std::regex_match(zone, std::regex("UTC|[A-Za-z_+-]+(/[A-Za-z_0-9+-]+){1,2}"))
            && !zone.starts_with("right/") && !zone.starts_with("posix/")
            && fs::is_regular_file(Path("/usr/share/zoneinfo") / zone), Result::Zone);
    require(record.at("locale").get<unsigned>() < locales.size() && record.at("keyboard").get<unsigned>() < layouts.size()
            && record.at("dark").get<unsigned>() <= 1, Result::Configuration);
    require(record.at("id") >= 1000 && record.at("id") <= 60000
            && std::regex_match(record.at("token").get<std::string>(), std::regex("[0-9a-f-]{36}")), Result::State);
    const auto *root = getspnam("root");
    require(root && (root->sp_pwdp[0] == '!' || root->sp_pwdp[0] == '*'), Result::Account);
}

void configure(const Json &record)
{
    const auto zone = record.at("zone").get<std::string>();
    const auto host = record.at("host").get<std::string>();
    const auto lang = std::string(locales.at(record.at("locale").get<unsigned>()));
    const auto layout = std::string(layouts.at(record.at("keyboard").get<unsigned>()));
    const auto error = Result::Configuration;
    command(error, {"/usr/bin/hostnamectl", "set-hostname", host});
    command(error, {"/usr/bin/timedatectl", "set-timezone", zone});
    command(error, {"/usr/bin/timedatectl", "set-ntp", "true"});
    command(error, {"/usr/bin/systemctl", "is-active", "--quiet", "systemd-timesyncd.service"});
    command(error, {"/usr/sbin/update-locale", "--reset", "LANG=" + lang});
    require(readFile("/etc/locale.conf").find("LANG=" + lang) != std::string::npos, error);
    publish("/etc/locale.conf", "LANG=" + lang + "\n", 0644);
    publish("/etc/timezone", zone + "\n", 0644);
    publish("/etc/default/keyboard", "XKBMODEL=\"pc105\"\nXKBLAYOUT=\"" + layout
            + "\"\nXKBVARIANT=\"\"\nXKBOPTIONS=\"\"\n", 0644);
    char current[256]{};
    require(!gethostname(current, sizeof current) && current == host && readFile("/etc/hostname") == host + "\n"
            && fs::equivalent("/etc/localtime", Path("/usr/share/zoneinfo") / zone)
            && readFile(fs::canonical("/etc/default/locale")).find(lang) != std::string::npos, error);
}

bool member(const std::string &name, const char *group)
{
    const auto *entry = getgrnam(group);
    require(entry, Result::Account);
    for (auto **user = entry->gr_mem; *user; ++user)
        if (*user == name)
            return true;
    return false;
}

void checkHome(const Json &record, int dataFd)
{
    const auto name = record.at("user").get<std::string>();
    struct stat home{}, volume{};
    require(!fstat(dataFd, &volume) && !fstatat(dataFd, name.c_str(), &home, AT_SYMLINK_NOFOLLOW)
            && S_ISDIR(home.st_mode) && home.st_dev == volume.st_dev && home.st_ino == record.at("inode")
            && (home.st_mode & 0777) == 0700 && home.st_uid == record.at("id") && home.st_gid == home.st_uid,
            Result::Conflict);
}

void prepareHome(Json &record, int dataFd)
{
    const auto name = record.at("user").get<std::string>();
    const auto id = record.at("id").get<unsigned>();
    const auto staging = ".tilanux/setup-" + record.at("token").get<std::string>();
    if (!record.contains("inode")) {
        require(!mkdirat(dataFd, staging.c_str(), 0700) || errno == EEXIST, Result::Storage);
        ScopedFd directory(openat(dataFd, staging.c_str(), O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
        struct stat info{};
        require(directory.isValid() && !fstat(directory.get(), &info) && !info.st_uid
                && !fchmod(directory.get(), 0700) && !syncfs(dataFd), Result::Storage);
        record["inode"] = info.st_ino;
        save(record);
    }
    struct stat info{};
    if (!fstatat(dataFd, staging.c_str(), &info, AT_SYMLINK_NOFOLLOW)) {
        require(S_ISDIR(info.st_mode) && info.st_ino == record.at("inode")
                && !fchownat(dataFd, staging.c_str(), id, id, AT_SYMLINK_NOFOLLOW)
                && !renameat2(dataFd, staging.c_str(), dataFd, name.c_str(), RENAME_NOREPLACE)
                && !syncfs(dataFd), Result::Conflict);
    }
    checkHome(record, dataFd);
}

bool verifyAccount(const Json &record, bool final)
{
    const auto name = record.at("user").get<std::string>();
    const auto id = record.at("id").get<unsigned>();
    const auto *pw = getpwnam(name.c_str());
    require(pw && pw->pw_uid == id && pw->pw_gid == id && pw->pw_dir == "/home/" + name, Result::Conflict);
    const bool active = std::string_view(pw->pw_shell) == "/bin/bash" && pw->pw_gecos == name;
    require((active && record.value("activating", false)) || (!final && std::string_view(pw->pw_shell) == "/usr/sbin/nologin"
            && pw->pw_gecos == record.at("token").get<std::string>()), Result::Conflict);
    const auto *group = getgrgid(id);
    require(group && group->gr_name == name && member(name, "sudo"), Result::Account);
    const auto *entry = getspnam(name.c_str());
    require(entry && entry->sp_expire == -1, Result::Account);
    const std::string_view hash(entry->sp_pwdp);
    const bool set = hash.starts_with("$y$") || hash.starts_with("$6$");
    require(set || (!active && hash == "!"), Result::Credentials);
    return set;
}

void createAccount(const Json &record)
{
    const auto name = record.at("user").get<std::string>();
    const auto id = record.at("id").get<unsigned>();
    const auto number = std::to_string(id);
    if (!getpwnam(name.c_str())) {
        require(!getpwuid(id) && !member(name, "sudo"), Result::Conflict);
        if (!getgrnam(name.c_str()))
            command(Result::Account, {"/usr/sbin/groupadd", "-g", number, name});
        const auto *group = getgrnam(name.c_str());
        require(group && group->gr_gid == id && !*group->gr_mem, Result::Conflict);
        command(Result::Account, {"/usr/sbin/useradd", "-M", "-N", "-u", number, "-g", name, "-G", "sudo",
                                  "-c", record.at("token"), "-s", "/usr/sbin/nologin", "-d", "/home/" + name, name});
    }
    verifyAccount(record, false);
}

// Write only the new user's own native settings, with their permissions.
// No privileged traversal of user-controlled preference paths.
void preferences(const Json &record)
{
    const auto id = record.at("id").get<unsigned>();
    const auto home = "/home/" + record.at("user").get<std::string>();
    const auto layout = layouts.at(record.at("keyboard").get<unsigned>());
    const bool dark = record.at("dark") == 1;
    const auto child = fork();
    require(child >= 0, Result::Preferences);
    if (!child) {
        if (setgroups(0, nullptr) || setgid(id) || setuid(id) || setenv("HOME", home.c_str(), 1) || chdir(home.c_str()))
            _exit(1);
        try {
            umask(0077);
            for (const auto &entry : fs::directory_iterator("/etc/skel")) {
                if (entry.is_regular_file())
                    fs::copy_file(entry.path(), entry.path().filename(), fs::copy_options::skip_existing);
            }
            base::Settings appearance(base::paths::tilanuxConfig("services"));
            base::Settings keyboard(base::paths::tilanuxConfig("compositor"));
            appearance.setValue("Appearance/DarkMode", dark);
            keyboard.setValue("Keyboard/layout", layout);
            if (!appearance.sync() || !keyboard.sync())
                _exit(1);
            _exit(base::Settings(appearance.path()).boolValue("Appearance/DarkMode", !dark) == dark
                  && base::Settings(keyboard.path()).stringValue("Keyboard/layout") == layout ? 0 : 1);
        } catch (...) {
            _exit(1);
        }
    }
    require(waitFor(child), Result::Preferences);
}

void persist(int home)
{
    ScopedFd system(open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    require(!syncfs(home) && system.isValid() && !syncfs(system.get()), Result::State);
}
} // namespace

Reply process(const Request &request)
{
    auto record = state();
    const auto home = data(record);
    const auto phase = record.at("state").get<std::string>();
    if (phase == "complete")
        return {Result::Complete};
    if (phase != "in-progress") {
        if (request.operation == Operation::Inspect)
            return {phase == "reconcile" ? Result::Reconcile : Result::Welcome};
        require(request.operation == Operation::Prepare, Result::State);
        const std::string name(field(request.name, Result::Name));
        struct stat info{};
        require(!getpwnam(name.c_str()) && !getgrnam(name.c_str()) && !member(name, "sudo")
                && fstatat(home.get(), name.c_str(), &info, AT_SYMLINK_NOFOLLOW) && errno == ENOENT, Result::Conflict);
        std::ifstream entropy("/proc/sys/kernel/random/uuid");
        std::string token;
        require(bool(entropy >> token), Result::State);
        record.update({{"state", "in-progress"}, {"user", name}, {"token", token}, {"id", availableId()},
                       {"host", field(request.host, Result::Computer)}, {"zone", field(request.zone, Result::Zone)},
                       {"locale", request.locale}, {"keyboard", request.keyboard}, {"dark", request.dark}});
        validate(record);
        save(record);
    }
    validate(record);
    if (!record.contains("ready")) {
        configure(record);
        data(record);
        prepareHome(record, home.get());
        createAccount(record);
        preferences(record);
        persist(home.get());
        record["ready"] = true;
        save(record);
    }
    checkHome(record, home.get());
    bool credential = verifyAccount(record, false);
    const auto name = record.at("user").get<std::string>();
    if (request.operation != Operation::Finish) {
        Reply reply{credential ? Result::Resume : Result::Password, record.at("locale"), record.at("keyboard"), record.at("dark")};
        require(copy(reply.name, name), Result::State);
        return reply;
    }
    if (!credential) {
        const auto secret = field(request.password, Result::Credentials);
        require(secret.size() >= 10 && secret.find_first_of(":\r\n") == secret.npos && secret != name, Result::Credentials);
        std::string line;
        line.reserve(320);
        line.append(name).append(":").append(secret).append("\n");
        try {
            command(Result::Credentials, {"/usr/sbin/chpasswd"}, line);
        } catch (...) {
            explicit_bzero(line.data(), line.size());
            throw;
        }
        explicit_bzero(line.data(), line.size());
        require(verifyAccount(record, false), Result::Credentials);
    }
    data(record);
    checkHome(record, home.get());
    if (!record.value("activating", false)) {
        persist(home.get());
        record["activating"] = true;
        save(record);
    }
    const auto *account = getpwnam(name.c_str());
    require(account && account->pw_uid == record.at("id"), Result::Conflict);
    if (std::string_view(account->pw_shell) != "/bin/bash")
        command(Result::Account, {"/usr/sbin/usermod", "-s", "/bin/bash", "-c", name, name});
    require(verifyAccount(record, true), Result::Account);
    persist(home.get());
    save({{"installation", record.at("installation")}, {"schema", 1}, {"state", "complete"}});
    return {Result::Complete};
}
} // namespace tilanux::setup
