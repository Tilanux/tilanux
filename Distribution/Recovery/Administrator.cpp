// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Install.h"

#include <array>
#include <charconv>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <security/pam_appl.h>
#include <sstream>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

namespace tilanux::recovery {
namespace {
Path credentials()
{
    const Path root = "/sysroot/ostree/deploy/tilanux";
    const auto writer = root / "var/lib/tilanux/writer";
    require(fs::canonical(writer) == writer, "Missing machine state");
    const Path instance = line(writer);
    const auto serial = instance.extension().string();
    require(instance == instance.filename() && checksum(instance.stem().string())
            && serial.size() > 1 && serial.find_first_not_of("0123456789", 1) == std::string::npos,
            "Invalid machine state");
    const auto directory = root / "deploy" / instance / "etc";
    require(fs::canonical(directory) == directory, "Invalid account directory");
    for (const auto *file : {"passwd", "group", "shadow"}) {
        struct stat info{};
        require(!lstat((directory / file).c_str(), &info) && S_ISREG(info.st_mode) && info.st_uid == 0
                && !(info.st_mode & 0022) && info.st_size > 0 && info.st_size <= (1 << 20),
                "Unsafe account database");
    }
    return directory;
}

struct Secret {
    std::array<char, 4097> value{};
    bool used = false;
    ~Secret() { explicit_bzero(value.data(), value.size()); }
};

int password(int count, const pam_message **messages, pam_response **responses, void *data)
{
    auto &secret = *static_cast<Secret *>(data);
    if (count != 1 || !messages || !messages[0] || !responses || messages[0]->msg_style != PAM_PROMPT_ECHO_OFF
            || secret.used)
        return PAM_CONV_ERR;
    auto *response = static_cast<pam_response *>(calloc(1, sizeof(pam_response)));
    if (!response)
        return PAM_BUF_ERR;
    response->resp = strdup(secret.value.data());
    if (!response->resp) {
        free(response);
        return PAM_BUF_ERR;
    }
    secret.used = true;
    *responses = response;
    return PAM_SUCCESS;
}
} // namespace

bool needsAdministrator()
{
    std::istringstream input(read(credentials() / "passwd", 1 << 20));
    for (std::string row; std::getline(input, row);) {
        std::istringstream fields(row);
        std::string user, field, uid;
        require(std::getline(fields, user, ':') && std::getline(fields, field, ':') && std::getline(fields, uid, ':'),
                "Malformed account database");
        uint32_t id = 0;
        const auto end = uid.data() + uid.size();
        const auto result = std::from_chars(uid.data(), end, id);
        require(result.ec == std::errc{} && result.ptr == end, "Invalid local account ID");
        if (id >= 1000 && !(id == 65534 && user == "nobody"))
            return true;
    }
    return false;
}

// Only the three account databases come from the read-only pool. The PAM
// stack, modules, NSS configuration and executables remain recovery-owned.
void authenticateAdministrator(const std::string &user, int descriptor)
{
    require(!user.empty() && user.size() <= 32 && user.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")
            == std::string::npos, "Invalid administrator name");
    struct stat info{};
    require(!fstat(descriptor, &info) && S_ISFIFO(info.st_mode)
            && (fcntl(descriptor, F_GETFL) & O_NONBLOCK), "Invalid credential channel");
    Secret secret;
    const auto count = ::read(descriptor, secret.value.data(), secret.value.size());
    require(count > 0 && count <= 4096 && !memchr(secret.value.data(), 0, static_cast<size_t>(count)),
            "Missing administrator credential");
    const auto directory = credentials();
    // This thread owns a private mount namespace. Any failed validation
    // terminates it before there can be a writable target mount.
    for (const auto *file : {"passwd", "group", "shadow"}) {
        const Path target = Path("/etc") / file;
        require(!mount((directory / file).c_str(), target.c_str(), nullptr, MS_BIND, nullptr), "Account mount");
    }
    pam_conv conversation{password, &secret};
    pam_handle_t *pam = nullptr;
    int result = pam_start("tilanux-reinstall", user.c_str(), &conversation, &pam);
    if (result == PAM_SUCCESS) {
        result = pam_authenticate(pam, PAM_DISALLOW_NULL_AUTHTOK);
        if (result == PAM_SUCCESS)
            result = pam_acct_mgmt(pam, 0);
        require(pam_end(pam, result) == PAM_SUCCESS, "Authentication cleanup failed");
    }
    for (const auto *file : {"/etc/shadow", "/etc/group", "/etc/passwd"})
        require(!umount(file), "Account unmount");
    require(result == PAM_SUCCESS && secret.used, "Administrator authentication failed. No data was changed.");
}
} // namespace tilanux::recovery
