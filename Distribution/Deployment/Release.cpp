// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Release.h"

#include <ctime>
#include <json-c/json.h>
#include <memory>
#include <openssl/pem.h>

namespace tilanux::deployment {
namespace {
using Json = json_object *;

Json field(Json parent, const char *name, json_type type = json_type_object)
{
    Json item = nullptr;
    require(json_object_object_get_ex(parent, name, &item) && json_object_is_type(item, type),
            std::string("invalid release field ") + name);
    return item;
}

std::string text(Json parent, const char *name)
{
    const auto item = field(parent, name, json_type_string);
    std::string result = json_object_get_string(item);
    require(!result.empty() && result.size() == static_cast<size_t>(json_object_get_string_len(item)),
            "invalid string");
    return result;
}

uint64_t number(Json parent, const char *name)
{
    const auto n = json_object_get_int64(field(parent, name, json_type_int));
    require(n >= 0 && n <= 9007199254740991LL, "invalid release number");
    return static_cast<uint64_t>(n);
}

uint64_t expanded(Json transport, const char *fieldName)
{
    const auto bytes = number(transport, fieldName);
    require(bytes && bytes <= (64ULL << 30) && bytes % 4096 == 0, "invalid deployment footprint");
    return bytes;
}

Artifact artifact(Json files, const std::string &name)
{
    const auto file = field(files, name.c_str());
    Artifact result{number(file, "size"), text(file, "sha256")};
    require(result.size && result.size <= (64ULL << 30) && checksum(result.hash), "bad artifact " + name);
    return result;
}

void authenticate(const std::string &manifest, const std::string &signature)
{
    const auto pem = read("/usr/lib/tilanux/release.pub");
    std::unique_ptr<BIO, decltype(&BIO_free)> data(
        BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())), BIO_free);
    require(bool(data), "key buffer");
    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(
        PEM_read_bio_PUBKEY(data.get(), nullptr, nullptr, nullptr), EVP_PKEY_free);
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    require(key && ctx && EVP_DigestVerifyInit(ctx.get(), nullptr, EVP_sha256(), nullptr, key.get()) == 1
            && EVP_DigestVerify(ctx.get(), reinterpret_cast<const unsigned char *>(signature.data()), signature.size(),
                                reinterpret_cast<const unsigned char *>(manifest.data()), manifest.size()) == 1,
            "release signature rejected");
}
} // namespace

void Artifact::check(const Path &path) const
{
    require(digest(path, size) == hash, "artifact mismatch " + path.string());
}

uint64_t Release::offlineBytes() const
{
    require(delta.empty(), "offline recovery needs the full system");
    // Each signed artifact is bounded at 64 GiB.
    return system.size + rescue.size + manager.size + payload.size + runtime.size + manifest.size() + signature.size();
}

void Release::checkOffline(const Path &directory) const
{
    require(delta.empty(), "incomplete recovery source");
    system.check(directory / "installed.efi");
    rescue.check(directory / "recovery.efi");
    manager.check(directory / "manager.efi");
    runtime.check(directory / "recovery.runtime");
    payload.check(directory / "system.full");
}

Release verify(const Path &source, uint64_t minimum, const std::string &base)
{
    const auto bytes = read(source / "release.json", 1024 * 1024);
    const auto signature = read(source / "release.sig", 1024);
    authenticate(bytes, signature);
    std::unique_ptr<json_tokener, decltype(&json_tokener_free)> parser(json_tokener_new_ex(12), json_tokener_free);
    require(bool(parser), "release parser");
    json_tokener_set_flags(parser.get(), JSON_TOKENER_STRICT | JSON_TOKENER_VALIDATE_UTF8);
    std::unique_ptr<json_object, decltype(&json_object_put)> record(
        json_tokener_parse_ex(parser.get(), bytes.data(), static_cast<int>(bytes.size())), json_object_put);
    const auto root = record.get();
    require(root && json_tokener_get_parse_end(parser.get()) == bytes.size()
            && number(root, "schema") == 1 && text(root, "kind") == "release"
            && text(root, "environment") == "trixie-amd64-uefi-gpt"
            && text(root, "boot") == "systemd-boot-uki-composefs", "unsupported release");
    const auto identity = field(root, "identity");
    const auto transport = field(root, "transport");
    const auto files = field(root, "artifacts");
    const auto sequence = number(identity, "sequence");
    const auto id = text(identity, "id");
    const auto commit = text(transport, "commit");
    const auto recovery = text(transport, "recoveryCommit");
    require(text(identity, "architecture") == "amd64" && text(identity, "channel") == "candidate"
            && id == "tilanux-" + text(identity, "version") + "-candidate." + std::to_string(sequence) + "-amd64"
            && sequence > minimum && number(transport, "fromSequence") <= minimum, "ineligible transition");
    const auto now = time(nullptr);
    require(now > 0 && number(root, "built") <= static_cast<uint64_t>(now)
            && number(transport, "expires") > static_cast<uint64_t>(now), "release expired or clock incorrect");
    require(number(transport, "state") == 1 && number(transport, "stateMin") == 1
            && number(transport, "stateMax") >= 1 && text(transport, "recoveryFor") == id
            && text(transport, "payloadFor") == commit && checksum(commit) && checksum(recovery)
            && recovery != commit && text(transport, "efiSigner") == digest("/usr/lib/tilanux/boot.pem"),
            "incompatible release or boot signer");
    const auto metadata = artifact(files, "installed.identity");
    const auto modules = artifact(files, "installed.modules");
    require(metadata.hash == artifact(files, "recovery.identity").hash
            && modules.hash == artifact(files, "recovery.modules").hash, "inconsistent release roots");
    std::string delta;
    const auto deltas = field(transport, "deltas");
    if (!base.empty() && json_object_object_get(deltas, base.c_str())) {
        require(checksum(base) && base != commit && text(deltas, base.c_str()) == commit, "wrong delta");
        delta = base + ".delta";
    }
    return {sequence, id, commit, recovery, text(field(root, "kernel"), "abi"),
            artifact(files, "installed.efi"), artifact(files, "recovery.efi"), artifact(files, "manager.efi"),
            artifact(files, delta.empty() ? "system.full" : delta), artifact(files, "recovery.runtime"),
            metadata, modules, delta, bytes, signature,
            expanded(transport, "installedBytes"), expanded(transport, "recoveryBytes")};
}
} // namespace tilanux::deployment
