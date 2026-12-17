// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Transaction.h"

#include <fcntl.h>
#include <iostream>

using namespace tilanux::installation;

namespace {
void reject(const std::string &reason, auto check)
{
    try {
        check();
    } catch (const std::exception &) {
        std::cout << "Rejected " << reason << '\n';
        return;
    }
    throw std::logic_error("Accepted " + reason);
}
} // namespace

int main(int argc, char **argv)
{
    require(argc == 3, "Supply authenticated roots and an archive fixture directory");
    const Path inputs(argv[1]), test(argv[2]);
    const auto raw = readFile(inputs / "release.json");
    const auto identity = parse(readFile(inputs / "recovery.identity"));
    auto release = Release::decode(raw, identity, true);
    Release::decode(raw, identity, false);
    reject("policy omission", [] { policyFor(""); });
    reject("policy boolean", [] { policyFor("false"); });
    reject("duplicate fields", [&] { parse("{\"schema\":2," + raw.substr(1)); });
    reject("wrong architecture", [&] {
        auto record = parse(raw);
        record["identity"]["architecture"] = "arm64";
        Release::decode(record.dump() + "\n", record["identity"], true);
    });
    reject("stale signed sequence", [&] {
        auto newer = identity;
        newer["sequence"] = identity.at("sequence").get<uint64_t>() + 1;
        Release::decode(raw, newer, false);
    });
    reject("manifest traversal", [&] {
        auto record = parse(raw);
        record["artifacts"]["../system"] = record.at("artifacts").at("system.tar.zst");
        Release::decode(record.dump() + "\n", identity, false);
    });
    reject("oversized artifact", [&] {
        auto record = parse(raw);
        record["artifacts"]["system.tar.zst"]["size"] = 64 * GiB + 1;
        Release::decode(record.dump() + "\n", identity, false);
    });
    for (const auto &item : fs::directory_iterator(test))
        reject(item.path().filename(), [&] { systemArchive(release, item.path(), {}, {}); });
    systemArchive(release, inputs, {}, {});
    // Round-trip the metadata fixture through the same checked reader
    // and pinned descriptor extraction used by the Recovery service.
    const auto metadata = fs::absolute("metadata");
    const auto archive = metadata / "system.tar.zst";
    const Handle rawArchive(archive, O_RDONLY);
    const auto bytes = fs::file_size(archive);
    release.files["system.tar.zst"] = {bytes, digest(rawArchive.fd, bytes)};
    systemArchive(release, metadata, {}, {});
    systemArchive(release, metadata, metadata / "extracted", {});
    const auto required = requiredSpace(release.measurements);
    std::cout << "Verified System archive, required partition bytes " << required.esp << " "
              << required.system << " " << required.data << " " << required.recovery << '\n';
}
