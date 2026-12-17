// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Preservation.h"

#include <algorithm>
#include <cstring>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <regex>
#include <set>
#include <shadow.h>
#include <sys/stat.h>
#include <unistd.h>

namespace tilanux::installation {
namespace {
const auto old = work / "previous";

void records(const Path &path, auto read, auto visit)
{
    const Handle file(path, O_RDONLY);
    struct stat info{};
    require(!fstat(file.fd, &info) && S_ISREG(info.st_mode) && info.st_nlink == 1 && !info.st_uid
            && !(info.st_mode & 0022) && info.st_size <= 4 * static_cast<off_t>(MiB), "Unsafe account database");
    const auto closeFile = [](FILE *file) { fclose(file); };
    std::unique_ptr<FILE, decltype(closeFile)> stream(fdopen(dup(file.fd), "r"), closeFile);
    require(bool(stream), "Cannot read account records");
    while (const auto *entry = read(stream.get()))
        visit(*entry);
    require(feof(stream.get()) && !ferror(stream.get()), "Incomplete account records");
}

void captureUsers(Preservation &out)
{
    std::set<uid_t> ids;
    std::set<std::string> names;
    records(old / "etc/passwd", fgetpwent, [&](const passwd &pw) {
        require(names.insert(pw.pw_name).second && ids.insert(pw.pw_uid).second, "Duplicate local identity");
        if (pw.pw_uid < 1000 || pw.pw_uid > 60000)
            return;
        const std::string user = pw.pw_name;
        require(std::regex_match(user, std::regex("[a-z_][a-z0-9_-]{0,30}")) && pw.pw_gid >= 1000
                && pw.pw_gid <= 60000 && pw.pw_dir == "/home/" + user && std::string_view(pw.pw_passwd) == "x"
                && (std::string_view(pw.pw_shell) == "/bin/bash" || std::string_view(pw.pw_shell) == "/bin/sh"),
                "Unsupported account mapping");
        const Handle directory(home / user, O_RDONLY | O_DIRECTORY);
        struct stat info{};
        require(!fstat(directory.fd, &info) && info.st_uid == pw.pw_uid, "Home ownership mismatch");
        out.users.push_back({user, pw.pw_uid, pw.pw_gid, pw.pw_shell, {}, {}});
    });
    std::set<gid_t> gids;
    std::set<std::string> groups;
    std::set<std::string> privateGroups;
    records(old / "etc/group", fgetgrent, [&](const group &group) {
        const std::string name = group.gr_name;
        require(gids.insert(group.gr_gid).second && groups.insert(name).second, "Duplicate group");
        for (auto &user : out.users) {
            if (group.gr_gid == user.gid && name == user.name)
                privateGroups.insert(name);
            if (name != "sudo" && name != "audio" && name != "video" && name != "plugdev" && name != "netdev")
                continue;
            for (auto **member = group.gr_mem; *member; ++member)
                if (user.name == *member)
                    user.groups += (user.groups.empty() ? "" : ",") + name;
        }
    });
    require(privateGroups.size() == out.users.size(), "Unresolved primary group");
    bool admin = false;
    records(old / "etc/shadow", fgetspent, [&](const spwd &record) {
        for (auto &user : out.users) {
            if (user.name != record.sp_namp)
                continue;
            const std::string_view password(record.sp_pwdp);
            require(user.shadow.empty() && password.size() <= 512
                    && (password.starts_with("$y$") || password.starts_with("$6$") || password.starts_with('!'))
                    && password.find_first_not_of("!$./=0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") == password.npos,
                    "Unsupported authentication record");
            std::array<char, 2048> row{};
            FILE *stream = fmemopen(row.data(), row.size(), "w");
            require(stream, "Cannot encode authentication record");
            const auto status = putspent(&record, stream);
            require(!fclose(stream) && !status, "Invalid authentication state");
            user.shadow.assign(row.data());
            explicit_bzero(row.data(), row.size());
            if (user.groups.find("sudo") != std::string::npos && password.starts_with('$'))
                admin = true;
        }
    });
    for (const auto &user : out.users)
        require(!user.shadow.empty(), "Missing authentication record");
    out.complete = admin;
}

void inventoryPackages(Preservation &out, const Path &inputs)
{
    std::set<std::string> canonical;
    std::istringstream files(readFile(inputs / "installed.packages", 4 * MiB));
    for (std::string row; std::getline(files, row);)
        canonical.insert(row.substr(0, row.find_first_of(":\t")));
    const std::regex valid("[a-z0-9][a-z0-9+.-]{1,127}");
    std::istringstream status(readFile(old / "var/lib/dpkg/status", 32 * MiB));
    std::string package;
    for (std::string row; std::getline(status, row);) {
        if (row.starts_with("Package: "))
            package = row.substr(9);
        else if (row == "Status: install ok installed" && !canonical.contains(package)
                 && !package.starts_with("tilanux-recovery-image-") && std::regex_match(package, valid)) {
            require(out.additions.size() < 8192, "Package inventory too large");
            out.additions.push_back(package);
        }
    }
}
} // namespace

User::~User()
{
    explicit_bzero(shadow.data(), shadow.size());
}

Preservation capture(const Plan &plan, const Path &inputs)
{
    Preservation out;
    const auto &target = plan.inspection.targets.at(plan.selection);
    if (plan.policy != Policy::PreserveUserData || target.parts[1].format != "ext4")
        return out;
    Mounts mounts;
    try {
        mounts.attach(target.disk, target.parts[1], old, true);
    } catch (const std::exception &) {
        return out;
    }
    const auto state = old / "var/lib/tilanux/setup.json";
    if (fs::exists(state)) {
        const auto setup = parse(readFile(state, 4096));
        require(setup.at("installation") == target.association.at("installation"), "Conflicting installed setup identity");
        if (setup.at("state") == "complete") {
            try { captureUsers(out); }
            catch (const std::exception &) { out.users.clear(); out.complete = false; }
        }
    }
    try { inventoryPackages(out, inputs); }
    catch (const std::exception &) { out.additions.clear(); }
    for (const auto &[key, pattern] : std::map<std::string, std::string>{
            {"hostname", "[a-zA-Z0-9][a-zA-Z0-9.-]{0,62}\n?"},
            {"default/locale", "LANG=\"?[a-zA-Z_0-9.-]+\"?\n?"},
            {"default/keyboard", "(XKB(MODEL|LAYOUT|VARIANT|OPTIONS)=\"[a-zA-Z0-9_.,:-]*\"\n){1,4}"},
            {"timezone", "[A-Za-z0-9_+-]+(/[A-Za-z0-9_+-]+){0,2}\n?"}}) {
        try {
            const auto value = readFile(old / "etc" / key, 512);
            if (std::regex_match(value, std::regex(pattern)))
                out.settings[key] = value;
        } catch (const std::exception &) {
            // Missing or unsupported preferences retain the canonical defaults.
        }
    }
    mounts.close();
    return out;
}

std::string Preservation::summary() const
{
    Json usersSummary = Json::array();
    for (const auto &user : users)
        usersSummary.push_back({user.name, user.uid, user.gid, user.groups, user.shell});
    return Json{{"complete", complete}, {"users", usersSummary}, {"settings", settings}, {"packages", additions}}.dump();
}

void Preservation::reconcile(const std::vector<std::string> &requested, const Progress &progress) const
{
    if (requested.empty())
        return;
    // Only the newly authenticated root supplies APT configuration, keys
    // and tools. Keep Data, Recovery, EFI and host devices outside it.
    const auto state = systemRoot / "var/lib/tilanux";
    const auto dns = systemRoot / "run/NetworkManager";
    require(fs::create_directory(dns), "Unexpected runtime network state");
    fs::permissions(dns, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec
                         | fs::perms::others_read | fs::perms::others_exec);
    const auto resolver = dns / "resolv.conf";
    const auto policy = systemRoot / "usr/sbin/policy-rc.d";
    const auto null = systemRoot / "dev/null";
    require(!fs::exists(policy) && !fs::exists(null), "Unexpected service or device state");
    publish(policy, "#!/bin/sh\nexit 101\n", 0755);
    publish(null, "");
    Mounts mounts;
    mounts.bind("/dev/null", null);
    auto remaining = additions;
    const auto apt = [&](const std::string &action, const std::string &package) {
        std::vector<std::string> command{"/usr/bin/timeout", "300", "/usr/sbin/chroot", systemRoot,
                                          "/usr/bin/apt-get", "-q", "-y", "--no-remove", "--no-upgrade",
                                          "--no-install-recommends", "-o", "Acquire::Retries=1",
                                          "-o", "Acquire::https::Timeout=20", "-o", "Dpkg::Use-Pty=0", action};
        if (!package.empty())
            command.push_back(package);
        run(std::move(command), 16 * MiB);
    };
    bool available = false;
    try {
        publish(resolver, readFile("/run/NetworkManager/resolv.conf", 16384), 0644);
        progress("Checking authorized package repositories");
        apt("update", {});
        available = true;
    } catch (const std::exception &) {
        progress("Package indexes unavailable");
    }
    if (available) {
        for (const auto &package : requested) {
            progress("Installing additional package " + package);
            try {
                apt("install", package);
            } catch (const std::exception &) {
                progress("Package not available " + package);
            }
            // An unavailable package can be reported. A broken dpkg
            // transaction must stop installation before activation.
            const auto database = "--admindir=" + (systemRoot / "var/lib/dpkg").string();
            require(run({"/usr/bin/dpkg", database, "--audit"}).empty(), "Additional package configuration failed");
            const auto installed = run({"/usr/bin/dpkg-query", database, "-W", "-f=${Package} ${Status}\n"}, 4 * MiB);
            std::istringstream rows(installed);
            for (std::string row; std::getline(rows, row);)
                if (row.ends_with(" install ok installed"))
                    std::erase(remaining, row.substr(0, row.find(' ')));
        }
    }
    mounts.close();
    fs::remove(null);
    fs::remove(resolver);
    fs::remove(dns);
    fs::remove(policy);
    publish(state / "previous-packages.json", Json(remaining).dump() + "\n");
}

void Preservation::restore() const
{
    for (const auto &user : users) {
        const auto root = systemRoot.string();
        run({"/usr/sbin/groupadd", "-R", root, "-g", std::to_string(user.gid), user.name});
        std::vector<std::string> args{"/usr/sbin/useradd", "-R", root, "-M", "-N", "-u", std::to_string(user.uid),
                                      "-g", user.name, "-s", user.shell, "-d", "/home/" + user.name};
        if (!user.groups.empty())
            args.insert(args.end(), {"-G", user.groups});
        args.push_back(user.name);
        run(args);
    }
    if (!users.empty()) {
        // Replace only the newly created locked entries. Never put a hash
        // in argv, a transaction record or the Data staging area.
        const auto file = systemRoot / "etc/shadow";
        std::string content = readFile(file);
        for (const auto &user : users) {
            const auto at = content.find("\n" + user.name + ":!");
            require(at != std::string::npos, "New account not locked");
            const auto end = content.find('\n', at + 1);
            require(end != std::string::npos, "Malformed shadow");
            content.replace(at + 1, end - at, user.shadow);
        }
        struct stat info{};
        require(!lstat(file.c_str(), &info) && !info.st_uid, "Invalid shadow file");
        publish(file, content);
        explicit_bzero(content.data(), content.size());
        require(!chown(file.c_str(), 0, info.st_gid) && !chmod(file.c_str(), info.st_mode & 0640), "Shadow permissions");
        flush(file);
    }
    for (const auto &[key, value] : settings) {
        publish(systemRoot / "etc" / key, value, 0644);
        if (key == "timezone") {
            const auto zone = Path("/usr/share/zoneinfo") / line(systemRoot / "etc/timezone");
            require(fs::exists(systemRoot / zone.relative_path()), "Unsupported timezone");
            fs::remove(systemRoot / "etc/localtime");
            fs::create_symlink(zone, systemRoot / "etc/localtime");
        }
    }
}
} // namespace tilanux::installation
