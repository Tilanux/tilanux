// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "PayloadVerification.h"

#include "base/File.h"
#include "base/Hash.h"

#include <gtest/gtest.h>
#include <string>
#include <utility>
#include <vector>

namespace file = tilanux::base::file;
using tilanux::base::CryptographicHash;
using tilanux::base::dbus::UnixFd;

// SHA-256 of "abc", FIPS 180-4 example B.1.
static constexpr char kAbcDigest[] = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
static constexpr char kRevision[] = "ed641ea80123456789abcdef0123456789abcdef";

static std::string manifestText(const std::string& sha256 = kAbcDigest, const std::string& bytes = "3")
{
    return "sha256=" + sha256 + "\nbytes=" + bytes
            + "\nkernel_package=linux-image-6.12.43+deb13-amd64\nkernel_version=6.12.43-1\nrevision=" + kRevision
            + '\n';
}

static PayloadManifest abcManifest()
{
    PayloadManifest manifest;
    EXPECT_EQ(parsePayloadManifest(manifestText(), manifest), "");
    return manifest;
}

TEST(PayloadManifest, parsesTheFiveKeys)
{
    PayloadManifest manifest;
    ASSERT_EQ(parsePayloadManifest(manifestText(), manifest), "");
    EXPECT_EQ(manifest.sha256, kAbcDigest);
    EXPECT_EQ(manifest.bytes, 3u);
    EXPECT_EQ(manifest.kernelPackage, "linux-image-6.12.43+deb13-amd64");
    EXPECT_EQ(manifest.kernelVersion, "6.12.43-1");
    EXPECT_EQ(manifest.revision, kRevision);

    // In any order, and up to the largest byte count.
    const std::string reordered = std::string("revision=") + kRevision + "\nkernel_version=1:6.12.43-1~bpo13+1\n"
            + "bytes=18446744073709551615\nkernel_package=linux-image-amd64\nsha256=" + kAbcDigest + '\n';
    ASSERT_EQ(parsePayloadManifest(reordered, manifest), "");
    EXPECT_EQ(manifest.bytes, 18446744073709551615u);
    EXPECT_EQ(manifest.kernelVersion, "1:6.12.43-1~bpo13+1");
}

TEST(PayloadManifest, rejectsEveryMalformedManifest)
{
    const std::string valid = manifestText();
    const std::string upper = "BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD";
    const std::vector<std::pair<const char*, std::string>> cases {
            {"empty", ""},
            {"no final line break", valid.substr(0, valid.size() - 1)},
            {"blank line", "\n" + valid},
            {"comment", "# payload\n" + valid},
            {"carriage return", manifestText(kAbcDigest, "3\r")},
            {"NUL", manifestText(kAbcDigest, std::string("3\0", 2))},
            {"line without =", valid + "bytes\n"},
            {"unknown key", valid + "signature=x\n"},
            {"duplicate key", valid + "bytes=3\n"},
            {"space before =", "sha256 =" + valid.substr(7)},
            {"missing sha256", valid.substr(valid.find('\n') + 1)},
            {"missing revision", valid.substr(0, valid.find("revision="))},
            {"upper-case digest", manifestText(upper)},
            {"short digest", manifestText(std::string(kAbcDigest).substr(1))},
            {"long digest", manifestText(std::string(kAbcDigest) + "0")},
            {"non-hex digest", manifestText(std::string(63, 'a') + "g")},
            {"empty digest", manifestText("")},
            {"zero bytes", manifestText(kAbcDigest, "0")},
            {"leading zero", manifestText(kAbcDigest, "03")},
            {"signed bytes", manifestText(kAbcDigest, "+3")},
            {"negative bytes", manifestText(kAbcDigest, "-3")},
            {"spaced bytes", manifestText(kAbcDigest, " 3")},
            {"non-decimal bytes", manifestText(kAbcDigest, "0x3")},
            {"overflowing bytes", manifestText(kAbcDigest, "18446744073709551616")},
            {"empty bytes", manifestText(kAbcDigest, "")},
            {"bad kernel package", std::string(valid).replace(valid.find("linux-image"), 5, "Linux")},
            {"empty kernel package", std::string(valid).replace(valid.find("linux-image-6.12.43+deb13-amd64"), 31, "")},
            {"bad kernel version", std::string(valid).replace(valid.find("6.12.43-1"), 1, "v")},
            {"short revision", std::string(valid).replace(valid.find(kRevision), 1, "")},
            {"upper-case revision", std::string(valid).replace(valid.find(kRevision), 1, "E")},
            {"too large", valid + std::string(kManifestMaximumSize, 'x')},
    };
    for (const auto& [description, text] : cases) {
        PayloadManifest manifest;
        manifest.revision = "untouched";
        EXPECT_NE(parsePayloadManifest(text, manifest), "") << description;
        EXPECT_EQ(manifest.revision, "untouched") << description;
    }
}

TEST(PayloadManifest, readsOnlyARegularFileOfBoundedSize)
{
    file::TemporaryDirectory directory("/tmp");
    ASSERT_TRUE(directory.isValid());
    const std::string path = directory.path() + "/payload.manifest";
    PayloadManifest manifest;
    EXPECT_NE(readPayloadManifest(path, manifest), "");
    EXPECT_NE(readPayloadManifest(directory.path(), manifest), "");

    ASSERT_TRUE(file::writeAtomically(path, manifestText()));
    ASSERT_EQ(readPayloadManifest(path, manifest), "");
    EXPECT_EQ(manifest.sha256, kAbcDigest);

    ASSERT_TRUE(file::writeAtomically(path, manifestText() + std::string(kManifestMaximumSize, '\n')));
    EXPECT_NE(readPayloadManifest(path, manifest), "");
}

TEST(PayloadVerification, acceptsOnlyThePayloadTheManifestNames)
{
    file::TemporaryDirectory directory("/tmp");
    ASSERT_TRUE(directory.isValid());
    const std::string path = directory.path() + "/filesystem.squashfs";
    UnixFd payload;
    EXPECT_NE(openPayload(path, payload), "");
    EXPECT_NE(openPayload(directory.path(), payload), "");
    EXPECT_FALSE(payload.isValid());

    ASSERT_TRUE(file::writeAtomically(path, "abc"));
    ASSERT_EQ(openPayload(path, payload), "");
    ASSERT_TRUE(payload.isValid());
    EXPECT_EQ(verifyPayload(payload.fd(), abcManifest()), "");

    // One digit of the digest off.
    PayloadManifest manifest = abcManifest();
    manifest.sha256.back() = 'e';
    EXPECT_NE(verifyPayload(payload.fd(), manifest), "");
    // The size the manifest names differs, either way.
    manifest = abcManifest();
    manifest.bytes = 4;
    EXPECT_NE(verifyPayload(payload.fd(), manifest), "");
    manifest.bytes = 2;
    EXPECT_NE(verifyPayload(payload.fd(), manifest), "");

    // Same length, other content at the path: the digest decides. The file
    // opened first is still the one verified, whatever the path now names.
    ASSERT_TRUE(file::writeAtomically(path, "abd"));
    UnixFd other;
    ASSERT_EQ(openPayload(path, other), "");
    EXPECT_NE(verifyPayload(other.fd(), abcManifest()), "");
    EXPECT_EQ(verifyPayload(payload.fd(), abcManifest()), "");
}

TEST(PayloadVerification, streamsAPayloadLargerThanOneRead)
{
    file::TemporaryDirectory directory("/tmp");
    ASSERT_TRUE(directory.isValid());
    const std::string path = directory.path() + "/filesystem.squashfs";
    std::string content(3 * (size_t(1) << 20) + 17, '\0');
    for (size_t i = 0; i < content.size(); ++i)
        content[i] = char(i * 131 % 251);
    ASSERT_TRUE(file::writeAtomically(path, content));

    PayloadManifest manifest = abcManifest();
    manifest.sha256 = CryptographicHash::hashHex(content, CryptographicHash::Algorithm::Sha256);
    manifest.bytes = content.size();
    UnixFd payload;
    ASSERT_EQ(openPayload(path, payload), "");
    std::vector<double> fractions;
    EXPECT_EQ(verifyPayload(payload.fd(), manifest, [&](double fraction) { fractions.push_back(fraction); }), "");
    ASSERT_FALSE(fractions.empty());
    EXPECT_LE(fractions.size(), 100u);
    for (size_t i = 1; i < fractions.size(); ++i)
        EXPECT_GT(fractions[i], fractions[i - 1]);
    EXPECT_DOUBLE_EQ(fractions.back(), 1.0);

    // The last byte changed.
    content.back() = char(content.back() + 1);
    ASSERT_TRUE(file::writeAtomically(path, content));
    UnixFd changed;
    ASSERT_EQ(openPayload(path, changed), "");
    EXPECT_NE(verifyPayload(changed.fd(), manifest), "");
}
