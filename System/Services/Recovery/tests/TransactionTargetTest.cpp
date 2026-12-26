// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// Whether a transaction APT describes changes the running system. The file
// identities come from a fixed table instead of stat(2), so the chroot and
// other-root cases need no chroot.
#include "TransactionTarget.h"

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace tilanux::recovery;

namespace {

// The running system: "/" is PID 1's root, and APT's database is dpkg's.
std::map<std::string, FileIdentity> runningSystemFiles()
{
    return {
        {"/", {1, 2}},
        {"/proc/1/root", {1, 2}},
        {"/var/lib/dpkg", {1, 9}},
        {"/var/lib/dpkg/status", {1, 10}},
        {"/srv/target", {1, 50}},
        {"/srv/target/", {1, 50}},
        {"/srv/target/var/lib/dpkg/status", {1, 60}},
        {"/srv/db", {1, 70}},
        {"/srv/db/status", {1, 71}},
    };
}

IdentifyFile identifyFrom(std::map<std::string, FileIdentity> files)
{
    return [files = std::move(files)](const std::string& path) -> Outcome<FileIdentity> {
        const auto found = files.find(path);
        if (found == files.end())
            return Failure{"cannot identify " + path};
        return found->second;
    };
}

AptHookPayload payloadWith(std::vector<std::pair<std::string, std::string>> extra)
{
    AptHookPayload payload;
    payload.configuration = {{"Dir", "/"}, {"Dir::State", "var/lib/apt/"},
                             {"Dir::State::status", "/var/lib/dpkg/status"}};
    for (auto& option : extra) {
        // A named option replaces APT's; list items add to it.
        bool replaced = false;
        for (auto& [key, value] : payload.configuration) {
            if (key == option.first && !key.ends_with("::")) {
                value = option.second;
                replaced = true;
            }
        }
        if (!replaced)
            payload.configuration.push_back(std::move(option));
    }
    return payload;
}

TransactionTarget targetOf(const AptHookPayload& payload, const DpkgEnvironment& environment = {},
                           std::map<std::string, FileIdentity> files = runningSystemFiles())
{
    const auto assessed = assessTransactionTarget(payload, environment, identifyFrom(std::move(files)));
    EXPECT_TRUE(assessed.ok()) << assessed.error();
    return assessed.ok() ? assessed.value().target : TransactionTarget::OtherRoot;
}

} // namespace

TEST(TransactionTarget, APlainTransactionChangesTheRunningSystem)
{
    EXPECT_EQ(targetOf(payloadWith({})), TransactionTarget::RunningSystem);
    // Options that do not move dpkg change nothing.
    EXPECT_EQ(targetOf(payloadWith({{"DPkg::Options::", "--force-confold"}, {"RootDir", "/"}})),
              TransactionTarget::RunningSystem);
}

TEST(TransactionTarget, AChrootIsAnotherRoot)
{
    // Inside a chroot (including DPkg::Chroot-Directory, which APT enters
    // before it starts the hook), "/" is not PID 1's root.
    auto files = runningSystemFiles();
    files["/proc/1/root"] = {1, 99};
    const auto assessed = assessTransactionTarget(payloadWith({}), {}, identifyFrom(files));
    ASSERT_TRUE(assessed.ok()) << assessed.error();
    EXPECT_EQ(assessed.value().target, TransactionTarget::OtherRoot);
    EXPECT_FALSE(assessed.value().reason.empty());
}

TEST(TransactionTarget, AnotherRootDirectoryIsAnotherRoot)
{
    EXPECT_EQ(targetOf(payloadWith({{"RootDir", "/srv/target/"}})), TransactionTarget::OtherRoot);
    EXPECT_EQ(targetOf(payloadWith({{"Dir", "/srv/target/"}})), TransactionTarget::OtherRoot);
    EXPECT_EQ(targetOf(payloadWith({{"DPkg::Chroot-Directory", "/srv/target"}})), TransactionTarget::OtherRoot);
}

TEST(TransactionTarget, TheDatabaseResolvesAsAptResolvesIt)
{
    // Relative to Dir::State, then Dir, as Configuration::FindFile does.
    EXPECT_EQ(targetOf(payloadWith({{"Dir::State", "var/lib/dpkg/"}, {"Dir::State::status", "status"}})),
              TransactionTarget::RunningSystem);
    EXPECT_EQ(targetOf(payloadWith({{"Dir::State::status", "/srv/db/status"}})), TransactionTarget::OtherRoot);
}

TEST(TransactionTarget, DpkgOptionsAndEnvironmentThatMoveDpkg)
{
    EXPECT_EQ(targetOf(payloadWith({{"DPkg::Options::", "--root=/srv/target"}})), TransactionTarget::OtherRoot);
    EXPECT_EQ(targetOf(payloadWith({{"DPkg::Options::", "--instdir=/srv/target"}})), TransactionTarget::OtherRoot);
    EXPECT_EQ(targetOf(payloadWith({{"DPkg::Options::", "--admindir"}, {"DPkg::Options::", "/srv/db"}})),
              TransactionTarget::OtherRoot);

    EXPECT_EQ(targetOf(payloadWith({}), DpkgEnvironment{"/srv/db"}), TransactionTarget::OtherRoot);
    EXPECT_EQ(targetOf(payloadWith({}), DpkgEnvironment{"/var/lib/dpkg"}), TransactionTarget::RunningSystem);
    // --admindir takes precedence over DPKG_ADMINDIR.
    EXPECT_EQ(targetOf(payloadWith({{"DPkg::Options::", "--admindir=/var/lib/dpkg"}}), DpkgEnvironment{"/srv/db"}),
              TransactionTarget::RunningSystem);
}

TEST(TransactionTarget, AnUndeterminedTargetIsAFailure)
{
    // /proc is not mounted.
    auto files = runningSystemFiles();
    files.erase("/proc/1/root");
    EXPECT_FALSE(assessTransactionTarget(payloadWith({}), {}, identifyFrom(files)).ok());

    for (const AptHookPayload& payload : {
             payloadWith({{"RootDir", "target"}}),                    // relative
             payloadWith({{"DPkg::Options::", "--root"}}),            // no value
             payloadWith({{"DPkg::Options::", "--admindir=/nowhere"}}), // cannot be identified
         })
        EXPECT_FALSE(assessTransactionTarget(payload, {}, identifyFrom(runningSystemFiles())).ok());

    AptHookPayload noDatabase;
    noDatabase.configuration = {{"Dir", "/"}};
    EXPECT_FALSE(assessTransactionTarget(noDatabase, {}, identifyFrom(runningSystemFiles())).ok());

    EXPECT_FALSE(assessTransactionTarget(payloadWith({}), DpkgEnvironment{""}, identifyFrom(runningSystemFiles())).ok());
}
