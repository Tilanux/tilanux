// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "base/DBus.h"

namespace settings::testing {

// org.freedesktop.Accounts as a stand-in for adding one account: CreateUser
// answers with the account below, or refuses "taken" as a duplicate the way
// AccountsService does.
struct FakeAccounts
{
    static constexpr const char* kCreatedPath = "/org/freedesktop/Accounts/User1001";

    std::vector<std::string> createdNames()
    {
        std::lock_guard guard(mutex);
        return created;
    }
    std::string hashedPassword()
    {
        std::lock_guard guard(mutex);
        return password;
    }

    std::mutex mutex;
    std::vector<std::string> created;
    // What SetPassword was given, already hashed.
    std::string password;
};

namespace detail {

struct AccountsObjects
{
    explicit AccountsObjects(tilanux::base::dbus::Connection& bus)
        : manager(&bus, "/org/freedesktop/Accounts", "org.freedesktop.Accounts")
        , user(&bus, FakeAccounts::kCreatedPath, "org.freedesktop.Accounts.User")
    {
    }
    tilanux::base::dbus::Object manager;
    // Exported from the start, so the reply to CreateUser names an object
    // that answers at once; ListCachedUsers leaves it out.
    tilanux::base::dbus::Object user;
};

} // namespace detail

inline std::shared_ptr<void> serveAccounts(tilanux::base::dbus::Connection& bus, FakeAccounts& fake)
{
    using namespace tilanux::base::dbus;
    auto objects = std::make_shared<detail::AccountsObjects>(bus);
    Object& manager = objects->manager;
    manager.addMethod("ListCachedUsers", [] { return std::vector<ObjectPath>{}; });
    manager.addMethod("CreateUser", "ssi", "o", [&fake](MethodCall& call) {
        std::string name, realName;
        int32_t type = 0;
        call.read(name, realName, type);
        if (name == "taken") {
            call.replyError("org.freedesktop.Accounts.Error.Failed", "A user with name 'taken' already exists");
            return;
        }
        {
            std::lock_guard guard(fake.mutex);
            fake.created.push_back(name);
        }
        call.reply(ObjectPath{FakeAccounts::kCreatedPath});
    });
    manager.addSignal("UserAdded", "o");
    manager.addSignal("UserDeleted", "o");
    manager.publish();

    Object& user = objects->user;
    user.addProperty("Uid", [] { return uint64_t(1001); });
    user.addProperty("UserName", [&fake] {
        std::lock_guard guard(fake.mutex);
        return fake.created.empty() ? std::string() : fake.created.back();
    });
    user.addMethod("SetPassword", "ss", "", [&fake](MethodCall& call) {
        std::string hashed, hint;
        call.read(hashed, hint);
        {
            std::lock_guard guard(fake.mutex);
            fake.password = hashed;
        }
        call.reply();
    });
    user.addMethod("SetPasswordMode", "i", "", [](MethodCall& call) { call.reply(); });
    user.addMethod("SetIconFile", "s", "", [](MethodCall& call) { call.reply(); });
    user.addSignal("Changed", "");
    user.publish();
    return objects;
}

} // namespace settings::testing
