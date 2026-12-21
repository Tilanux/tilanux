// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace tilanux::setup {
using namespace std::literals;
constexpr std::array locales{"en_US.UTF-8"sv, "en_GB.UTF-8"sv, "fr_FR.UTF-8"sv, "fr_CA.UTF-8"sv};
constexpr std::array layouts{"us"sv, "gb"sv, "fr"sv, "ca"sv, "de"sv, "es"sv, "it"sv, "in"sv, "jp"sv};

enum class Operation : uint32_t { Inspect, Prepare, Finish, Presented };
enum class Result : uint32_t {
    Welcome, Reconcile, Password, Resume, Complete, Storage, State, Name, Conflict,
    Computer, Zone, Configuration, Account, Credentials, Preferences, Disconnected
};

// One fixed-size packet per operation on the controller's inherited socket.
// Only Finish carries a password. Never serialize it to the setup journal.
struct Request {
    Operation operation = Operation::Inspect;
    uint32_t locale = 0;
    uint32_t keyboard = 0;
    uint32_t dark = 0;
    char host[64]{};
    char zone[96]{};
    char name[32]{};
    char password[256]{};
    void clear() { explicit_bzero(password, sizeof password); }
};

struct Reply {
    Result result = Result::Disconnected;
    uint32_t locale = 0;
    uint32_t keyboard = 0;
    uint32_t dark = 0;
    char name[32]{};
};

inline bool copy(auto &out, std::string_view text)
{
    if (text.size() >= sizeof out || text.find('\0') != text.npos)
        return false;
    std::memset(out, 0, sizeof out);
    text.copy(out, text.size());
    return true;
}
} // namespace tilanux::setup
