// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once
#include "Storage.h"

#include <functional>
#include <map>
#include <stop_token>
#include <nlohmann/json.hpp>

namespace tilanux::installation {
using namespace storage;
using Json = nlohmann::json;
using Progress = std::function<void(const std::string &)>;

std::string uuid();
std::string readFile(const Path &, size_t limit = MiB);
Json parse(const std::string &raw);
void flush(const Path &path);
void publish(const Path &, const std::string &, mode_t mode = 0600);
void privateDirectory(const Path &path);
std::string run(std::vector<std::string> args, size_t limit = MiB, int input = -1, int expected = 0);
std::string digest(int fd, uint64_t bytes, std::stop_token cancel = {});

struct Artifact {
    uint64_t size;
    std::string hash;
    void check(const Path &, std::stop_token cancel = {}) const;
    void copy(const Path &source, const Path &target, const std::string &reservation = {}) const;
};

struct Release {
    std::string id;
    std::string abi;
    std::string package;
    std::string version;
    std::string manifest;
    std::map<std::string, Artifact> files;
    Footprint measurements{};
    const Artifact &operator[](const std::string &key) const { return files.at(key); }
    static Release decode(const std::string &raw, const Json &running, bool offline);
};

inline const Path medium = "/run/initramfs/tilanux";
inline const Path work = "/run/tilanux/installation";
inline const Path offline = medium / "installation";

Release selectRelease(bool external, std::stop_token cancel);
void acquire(const Release &, const Path &, std::stop_token, const Progress &);
void verifySource(const Release &, const Path &, std::stop_token);
void discard(const Path &);
void systemArchive(const Release &, const Path &, const Path &root, std::stop_token);
} // namespace tilanux::installation
