// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "tilanux/accounts/PasswordHash.h"

#include <crypt.h>
#include <cstring>
#include <random>

namespace tilanux::accounts {

std::optional<std::string> cryptPassword(std::string_view password)
{
    static constexpr std::string_view alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVXYZ"
                                                 "abcdefghijklmnopqrstuvxyz./";
    std::random_device random;
    std::uniform_int_distribution<size_t> pick(0, alphabet.size() - 1);
    std::string salt = "$6$";
    for (int i = 0; i < 16; ++i)
        salt += alphabet[pick(random)];

    crypt_data data = {};
    // crypt_r needs a C string; the copy is wiped so the password does not
    // linger in a second buffer.
    std::string candidate(password);
    const char* hashed = crypt_r(candidate.c_str(), salt.c_str(), &data);
    // glibc returns null on failure; a hash that is not a "$id$salt$" string
    // (for example crypt's "*" failure marker) is unusable too.
    std::optional<std::string> result;
    if (hashed && hashed[0] == '$')
        result.emplace(hashed);
    explicit_bzero(candidate.data(), candidate.size());
    explicit_bzero(&data, sizeof(data));
    return result;
}

} // namespace tilanux::accounts
