// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The reader of what APT writes to a DPkg::Pre-Install-Pkgs hook that asked
// for version 3 of the protocol. The texts follow pkgDPkgPM::SendPkgsInfo
// (APT 3.0.4): the configuration tree as %-encoded key=value lines, an
// empty line, then one nine-field line per package action.
#include "AptHookPayload.h"

#include <gtest/gtest.h>

#include <string>
#include <unistd.h>
#include <vector>

using namespace tilanux::recovery;

namespace {

constexpr char kConfiguration[] = "VERSION 3\n"
                                  "APT::Architecture=amd64\n"
                                  "Dir=/\n"
                                  "Dir::State=var/lib/apt/\n"
                                  "Dir::State::status=/var/lib/dpkg/status\n"
                                  "DPkg::Options::=--force-confdef\n"
                                  "DPkg::Options::=--force-confold\n"
                                  "DPkg::Pre-Install-Pkgs::=/usr/bin/tilanux-recovery%20snapshot%20||%20[%20!%20-e%20"
                                  "/usr/bin/tilanux-recovery%20]\n"
                                  "DPkg::Tools::Options::/usr/bin/tilanux-recovery::Version=3\n"
                                  "CommandLine::AsString=apt-get%20install%20hello\n"
                                  "\n";

std::string withActions(const std::vector<std::string>& actions)
{
    std::string text = kConfiguration;
    for (const std::string& action : actions)
        text += action + "\n";
    return text;
}

} // namespace

TEST(AptHookPayload, ReadsConfigurationAndActions)
{
    const auto parsed = parseAptHookPayload(withActions({
        "hello - - none < 2.10-3 amd64 none /var/cache/apt/archives/hello_2.10-3_amd64.deb",
        "libc6 2.41-11 amd64 same < 2.41-12 amd64 same /var/cache/apt/archives/libc6_2.41-12_amd64.deb",
        "tzdata 2025b-4 all foreign = 2025b-4 all foreign **CONFIGURE**",
        "nano 8.4-1 amd64 foreign > - - none **REMOVE**",
        "local 1.0 amd64 none < 1.1 amd64 none /tmp/my packages/local_1.1_amd64.deb",
        "broken - - none < 1.0 amd64 none **ERROR**",
    }));
    ASSERT_TRUE(parsed.ok()) << parsed.error();
    const AptHookPayload& payload = parsed.value();

    EXPECT_EQ(payload.option("Dir"), "/");
    // APT compares option names ignoring case.
    EXPECT_EQ(payload.option("dir::state::STATUS"), "/var/lib/dpkg/status");
    EXPECT_EQ(payload.option("CommandLine::AsString"), "apt-get install hello");
    EXPECT_FALSE(payload.option("RootDir").has_value());
    EXPECT_EQ(payload.listItems("DPkg::Options"), (std::vector<std::string>{"--force-confdef", "--force-confold"}));
    EXPECT_EQ(payload.listItems("DPkg::Pre-Install-Pkgs"),
              std::vector<std::string>{"/usr/bin/tilanux-recovery snapshot || [ ! -e /usr/bin/tilanux-recovery ]"});

    ASSERT_EQ(payload.actions.size(), 6u);
    EXPECT_EQ(payload.actions[0], (PackageAction{"hello", "-", "2.10-3", PackageActionKind::Unpack,
                                                 "/var/cache/apt/archives/hello_2.10-3_amd64.deb"}));
    EXPECT_EQ(payload.actions[1].oldVersion, "2.41-11");
    EXPECT_EQ(payload.actions[2].kind, PackageActionKind::Configure);
    EXPECT_EQ(payload.actions[3], (PackageAction{"nano", "8.4-1", "-", PackageActionKind::Remove, ""}));
    // The archive is the last field and may contain spaces.
    EXPECT_EQ(payload.actions[4].archive, "/tmp/my packages/local_1.1_amd64.deb");
    EXPECT_EQ(payload.actions[5], (PackageAction{"broken", "-", "1.0", PackageActionKind::Unpack, ""}));
}

TEST(AptHookPayload, TriggersOnlyRunHasNoActions)
{
    const auto parsed = parseAptHookPayload(kConfiguration);
    ASSERT_TRUE(parsed.ok()) << parsed.error();
    EXPECT_TRUE(parsed.value().actions.empty());
}

TEST(AptHookPayload, OnlyNamedOptionsAreUnique)
{
    // Fields of unnamed blocks in a list share their full name.
    const std::string blocks = std::string("VERSION 3\n") + "Foo::::Name=a\n" + "Foo::::Name=b\n" + "=top\n" + "=top\n"
        + "\n";
    EXPECT_TRUE(parseAptHookPayload(blocks).ok()) << parseAptHookPayload(blocks).error();

    // APT's tree cannot hold a named option twice, whatever its case.
    EXPECT_FALSE(parseAptHookPayload("VERSION 3\nDir=/\nDir=/srv/\n\n").ok());
    EXPECT_FALSE(parseAptHookPayload("VERSION 3\nRootDir=/\nrootdir=/srv/\n\n").ok());
}

TEST(AptHookPayload, MalformedInformationIsAFailure)
{
    const std::string action = "hello - - none < 2.10-3 amd64 none /var/cache/apt/archives/hello_2.10-3_amd64.deb";
    const std::string cases[] = {
        "",
        "VERSION 2\nDir=/\n\n",                                          // another protocol version
        "VERSION 3\nDir=/\n",                                            // no end of the configuration
        "VERSION 3\nDir=/\n\n" + action,                                 // no final newline
        "VERSION 3\nDir /\n\n",                                          // not key=value
        "VERSION 3\nDir=a b\n\n",                                        // a raw space
        "VERSION 3\nDir=%zz\n\n",                                        // a broken escape
        "VERSION 3\nDir=%2\n\n",                                         // a truncated escape
        "VERSION 3\nDir=/\xc3\xa9\n\n",                                  // a raw non-ASCII byte
        withActions({"hello - - none < 2.10-3 amd64 none"}),             // eight fields
        withActions({"hello - - none ? 2.10-3 amd64 none /x.deb"}),      // no comparison
        withActions({"hello - amd64 none < 2.10-3 amd64 none /x.deb"}),  // no version, yet an architecture
        withActions({"hello - - none < 2.10-3 amd64 many /x.deb"}),      // no such multi-arch type
        withActions({"Hello - - none < 2.10-3 amd64 none /x.deb"}),      // not a package name
        withActions({"hello - - none < 2.10-3 amd64 none x.deb"}),       // neither a path nor an action
        withActions({action, "", action}),                               // an empty action line
    };
    for (const std::string& text : cases)
        EXPECT_FALSE(parseAptHookPayload(text).ok()) << text;
}

TEST(AptHookPayload, ReadsTheDescriptorToItsEnd)
{
    int fds[2];
    ASSERT_EQ(::pipe(fds), 0);
    const std::string text = withActions({"hello - - none < 2.10-3 amd64 none /x/hello.deb"});
    ASSERT_EQ(::write(fds[1], text.data(), text.size()), static_cast<ssize_t>(text.size()));
    ::close(fds[1]);
    const auto read = readAptHookInformation(fds[0]);
    ::close(fds[0]);
    ASSERT_TRUE(read.ok()) << read.error();
    EXPECT_EQ(read.value(), text);

    EXPECT_FALSE(readAptHookInformation(-1).ok());
}
