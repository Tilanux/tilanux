// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include "UsableAccounts.h"

#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <pwd.h>
#include <set>
#include <shadow.h>
#include <string_view>
#include <sys/types.h>

#include "base/File.h"
#include "base/Strings.h"

using namespace tilanux;

namespace dm {

namespace {

constexpr uid_t kFirstRegularUid = 1000;
// 65534 is nobody; it and everything above are never regular accounts.
constexpr uid_t kNobodyUid = 65534;

struct FileCloser {
    void operator()(FILE *file) const { fclose(file); }
};
using File = std::unique_ptr<FILE, FileCloser>;

bool isLoginShell(std::string_view shell, const std::set<std::string, std::less<>> &shells)
{
    const std::string_view name = shell.substr(shell.rfind('/') + 1);
    return !shell.empty() && name != "nologin" && name != "false" && shells.contains(shell);
}

// Empty means no password at all; "!" and "*" lead a locked or disabled one.
bool isUsablePassword(const char *password)
{
    return password && password[0] != '\0' && password[0] != '!' && password[0] != '*';
}

} // namespace

UsableAccount findUsableRegularAccount(const AccountDatabases &databases)
{
    const std::optional<std::string> shellList = base::file::read(databases.shells);
    if (!shellList)
        return UsableAccount::Unreadable;
    std::set<std::string, std::less<>> shells;
    for (const std::string_view line : base::strings::splitViews(*shellList, '\n')) {
        const std::string_view shell = base::strings::trimmed(line);
        if (!shell.empty() && shell.front() != '#')
            shells.emplace(shell);
    }

    const File passwdFile(fopen(databases.passwd.c_str(), "re"));
    if (!passwdFile)
        return UsableAccount::Unreadable;
    std::set<std::string, std::less<>> candidates;
    while (const passwd *entry = fgetpwent(passwdFile.get())) {
        if (entry->pw_name && entry->pw_uid >= kFirstRegularUid && entry->pw_uid < kNobodyUid
            && isLoginShell(entry->pw_shell ? entry->pw_shell : "", shells))
            candidates.emplace(entry->pw_name);
    }
    if (candidates.empty())
        return UsableAccount::None;

    const File shadowFile(fopen(databases.shadow.c_str(), "re"));
    if (!shadowFile)
        return UsableAccount::Unreadable;
    while (const spwd *entry = fgetspent(shadowFile.get())) {
        if (entry->sp_namp && candidates.contains(std::string_view(entry->sp_namp))
            && isUsablePassword(entry->sp_pwdp))
            return UsableAccount::Found;
    }
    return UsableAccount::None;
}

} // namespace dm
