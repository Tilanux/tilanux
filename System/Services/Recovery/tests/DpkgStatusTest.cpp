// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The dpkg status digest an automatic snapshot records: SHA-256 as the
// automatic snapshot marker carries it. Runs against a private temporary
// directory.
#include "DpkgStatus.h"
#include "Timeshift.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

using namespace tilanux::recovery;

namespace {

class TemporaryDirectory
{
public:
    TemporaryDirectory()
    {
        char pattern[] = "/tmp/tilanux-recovery-test-XXXXXX";
        if (const char* made = ::mkdtemp(pattern))
            m_path = made;
    }
    ~TemporaryDirectory()
    {
        std::error_code error;
        if (!m_path.empty())
            std::filesystem::remove_all(m_path, error);
    }
    const std::string& path() const { return m_path; }

private:
    std::string m_path;
};

std::string writeFile(const std::string& path, const std::string& content)
{
    std::ofstream(path, std::ios::binary) << content;
    return path;
}

} // namespace

TEST(DpkgStatusDigest, IsTheFilesSha256InLowercaseHex)
{
    TemporaryDirectory directory;
    ASSERT_FALSE(directory.path().empty());

    // FIPS 180-2 test vectors.
    const auto abc = dpkgStatusDigest(writeFile(directory.path() + "/abc", "abc"));
    ASSERT_TRUE(abc.ok()) << abc.error();
    EXPECT_EQ(abc.value(), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

    const auto empty = dpkgStatusDigest(writeFile(directory.path() + "/empty", ""));
    ASSERT_TRUE(empty.ok()) << empty.error();
    EXPECT_EQ(empty.value(), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");

    // Larger than one read, so the digest spans several.
    const auto large = dpkgStatusDigest(writeFile(directory.path() + "/large", std::string(1000000, 'a')));
    ASSERT_TRUE(large.ok()) << large.error();
    EXPECT_EQ(large.value(), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST(DpkgStatusDigest, TheMarkerCarriesIt)
{
    TemporaryDirectory directory;
    const auto digest =
        dpkgStatusDigest(writeFile(directory.path() + "/status", "Package: hello\nStatus: install ok installed\n"));
    ASSERT_TRUE(digest.ok()) << digest.error();
    const std::string description = automaticSnapshotDescription(digest.value());
    EXPECT_EQ(description, "tilanux-auto dpkg-status-sha256=" + digest.value());
    EXPECT_EQ(automaticSnapshotDigest(description), digest.value());
}

TEST(DpkgStatusDigest, AnUnreadableFileIsAFailure)
{
    TemporaryDirectory directory;
    EXPECT_FALSE(dpkgStatusDigest(directory.path() + "/missing").ok());
    // A directory opens but cannot be read.
    EXPECT_FALSE(dpkgStatusDigest(directory.path()).ok());
}
