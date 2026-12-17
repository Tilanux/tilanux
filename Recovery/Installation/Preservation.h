// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once
#include "Transaction.h"

namespace tilanux::installation {
struct User {
    std::string name;
    uid_t uid;
    gid_t gid;
    std::string shell;
    std::string groups;
    std::string shadow;
    ~User();
};

struct Preservation {
    std::vector<User> users;
    std::map<std::string, std::string> settings;
    std::vector<std::string> additions;
    bool complete = false;
    std::string summary() const;
    void restore() const;
    void reconcile(const std::vector<std::string> &, const Progress &) const;
};
Preservation capture(const Plan &, const Path &inputs);
} // namespace tilanux::installation
