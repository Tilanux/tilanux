// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The first account against a stand-in for org.freedesktop.Accounts on the
// session bus: created as an administrator with its password, recorded in
// Setup_Progress, found again after a restart and never created twice, an
// unrecorded creation adopted only under its name, a deleted account
// created again, and the appearance recorded for it. Each case owns
// org.freedesktop.Accounts on the shared session bus.

#include "FirstAccount.h"
#include "PasswordBuffer.h"
#include "SetupProgress.h"

#include "base/DBus.h"
#include "base/EventLoop.h"
#include "base/File.h"

#include <gtest/gtest.h>

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace tilanux;
using namespace tilanux::setup;
using namespace tilanux::base;
using namespace tilanux::base::dbus;
using namespace std::chrono_literals;

namespace {

std::string userPath(uint32_t uid)
{
    return "/org/freedesktop/Accounts/User" + std::to_string(uid);
}

// What the Setup Assistant asks of AccountsService, on the test's own loop:
// the client side only ever calls it asynchronously.
class AccountsStandIn
{
public:
    struct Account
    {
        std::string name;
        std::string realName;
        int32_t type = 0;
        std::string password;
        int32_t passwordMode = 0;
        bool dark = false;
        std::unique_ptr<Object> user;
        std::unique_ptr<Object> appearance;
    };

    explicit AccountsStandIn(EventLoop& loop)
        : m_connection(Connection::open(Connection::Bus::Session, &loop))
    {
        if (!m_connection || !m_connection->requestName("org.freedesktop.Accounts"))
            return;
        m_manager = std::make_unique<Object>(m_connection.get(), "/org/freedesktop/Accounts",
                                             "org.freedesktop.Accounts");
        m_manager->addMethod("ListCachedUsers", [this] {
            std::vector<ObjectPath> paths;
            for (const auto& [uid, account] : accounts)
                paths.push_back({userPath(uid)});
            return paths;
        });
        m_manager->addMethod("CreateUser", "ssi", "o", [this](MethodCall& call) {
            std::string name, realName;
            int32_t type = 0;
            call.read(name, realName, type);
            ++creationRequests;
            for (const auto& [uid, account] : accounts) {
                if (account.name == name) {
                    call.replyError("org.freedesktop.Accounts.Error.Failed",
                                    "A user with name '" + name + "' already exists");
                    return;
                }
            }
            uint32_t uid = 1000;
            while (accounts.contains(uid))
                ++uid;
            add(uid, name, realName, type);
            // A new account has no usable password yet.
            accounts[uid].passwordMode = 1;
            m_manager->emitSignal("UserAdded", ObjectPath {userPath(uid)});
            call.reply(ObjectPath {userPath(uid)});
        });
        m_manager->addSignal("UserAdded", "o");
        m_manager->addSignal("UserDeleted", "o");
        m_ready = m_manager->publish();
    }

    bool isReady() const { return m_ready; }

    void add(uint32_t uid, std::string name, std::string realName = {}, int32_t type = 0)
    {
        Account& account = accounts[uid];
        account.name = std::move(name);
        account.realName = std::move(realName);
        account.type = type;
        account.user = std::make_unique<Object>(m_connection.get(), userPath(uid), "org.freedesktop.Accounts.User");
        Object& user = *account.user;
        user.addProperty("Uid", [uid] { return uint64_t(uid); });
        user.addProperty("UserName", [this, uid] { return accounts[uid].name; });
        user.addProperty("RealName", [this, uid] { return accounts[uid].realName; });
        user.addProperty("AccountType", [this, uid] { return accounts[uid].type; });
        user.addProperty("PasswordMode", [this, uid] { return accounts[uid].passwordMode; });
        user.addMethod("SetPassword", "ss", "", [this, uid](MethodCall& call) {
            std::string hashed, hint;
            call.read(hashed, hint);
            if (refusePassword) {
                call.replyError("org.freedesktop.Accounts.Error.PermissionDenied", "Not authorized");
                return;
            }
            accounts[uid].password = hashed;
            accounts[uid].passwordMode = 0;
            call.reply();
        });
        user.addMethod("SetPasswordMode", "i", "", [this, uid](MethodCall& call) {
            int32_t mode = 0;
            call.read(mode);
            accounts[uid].passwordMode = mode;
            call.reply();
        });
        user.addSignal("Changed", "");
        user.publish();
        account.appearance = std::make_unique<Object>(m_connection.get(), userPath(uid),
                                                      "org.tilanux.Accounts.InitialAppearance");
        account.appearance->addProperty(
                "DarkMode", [this, uid] { return accounts[uid].dark; },
                [this, uid](bool dark) { accounts[uid].dark = dark; });
        account.appearance->publish();
    }

    std::map<uint32_t, Account> accounts;
    int creationRequests = 0;
    bool refusePassword = false;

private:
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Object> m_manager;
    bool m_ready = false;
};

PasswordBuffer password(std::string text)
{
    return PasswordBuffer::take(text);
}

class FirstAccountTest : public testing::Test
{
protected:
    void SetUp() override
    {
        if (!Connection::session(&m_loop))
            GTEST_SKIP() << "No session bus; run the tests in dbus-run-session";
        ASSERT_TRUE(m_directory.isValid());
    }

    void startService()
    {
        m_service = std::make_unique<AccountsStandIn>(m_loop);
        ASSERT_TRUE(m_service->isReady());
    }

    // Runs the loop until the condition holds or five seconds pass.
    bool waitFor(const std::function<bool()>& condition)
    {
        const auto deadline = std::chrono::steady_clock::now() + 5s;
        while (!condition()) {
            if (std::chrono::steady_clock::now() > deadline)
                return false;
            const int timer = m_loop.startTimer(5ms, false, [this] { m_loop.quit(); });
            m_loop.run();
            m_loop.stopTimer(timer);
        }
        return true;
    }

    // Runs a request to its end and gives its error.
    std::string finish(const std::function<void(FirstAccount::Done)>& request)
    {
        std::optional<std::string> error;
        request([&error](const std::string& message) { error = message; });
        EXPECT_TRUE(waitFor([&] { return error.has_value(); }));
        return error.value_or("no answer");
    }

    std::string path() const { return m_directory.path() + "/progress.json"; }
    Connection* bus() { return Connection::session(&m_loop); }

    EventLoop m_loop;
    file::TemporaryDirectory m_directory {testing::TempDir(), "first-account"};
    std::unique_ptr<AccountsStandIn> m_service;
};

} // namespace

TEST_F(FirstAccountTest, CreatesAnAdministratorWithItsPasswordAndRecordsIt)
{
    startService();
    m_service->add(1000, "grace");
    SetupProgressStore store(path());
    ASSERT_EQ(store.load(), "");
    FirstAccount account(bus(), store);

    EXPECT_EQ(finish([&](auto done) { account.create("ada", "Ada Lovelace", password("correct horse"), done); }),
              "");
    ASSERT_TRUE(account.exists());
    EXPECT_EQ(account.userName(), "ada");
    ASSERT_TRUE(m_service->accounts.contains(1001));
    const AccountsStandIn::Account& created = m_service->accounts.at(1001);
    EXPECT_EQ(created.name, "ada");
    EXPECT_EQ(created.realName, "Ada Lovelace");
    EXPECT_EQ(created.type, 1);
    EXPECT_TRUE(created.password.starts_with("$6$"));
    EXPECT_EQ(created.password.find("correct horse"), std::string::npos);
    EXPECT_EQ(created.passwordMode, 0);
    EXPECT_EQ(account.password().view(), "correct horse");

    EXPECT_EQ(store.progress().account, (RecordedAccount {"ada", 1001u, {}}));
    const std::optional<std::string> text = file::read(path());
    ASSERT_TRUE(text);
    EXPECT_EQ(parseSetupProgress(*text), store.progress());
    EXPECT_EQ(text->find("correct horse"), std::string::npos);

    account.wipePassword();
    EXPECT_TRUE(account.password().empty());
}

TEST_F(FirstAccountTest, ARestartFindsTheAccountAndNeverCreatesAnother)
{
    startService();
    {
        SetupProgressStore store(path());
        ASSERT_EQ(store.load(), "");
        FirstAccount account(bus(), store);
        ASSERT_EQ(finish([&](auto done) { account.create("ada", "Ada", password("first"), done); }), "");
    }
    const std::string firstHash = m_service->accounts.at(1000).password;

    SetupProgressStore store(path());
    ASSERT_EQ(store.load(), "");
    FirstAccount restarted(bus(), store);
    // The password was never stored.
    EXPECT_TRUE(restarted.password().empty());
    EXPECT_EQ(finish([&](auto done) { restarted.settle(done); }), "");
    ASSERT_TRUE(restarted.exists());
    EXPECT_EQ(restarted.userName(), "ada");

    // Continuing the account step again sets the password, no new account.
    EXPECT_EQ(finish([&](auto done) { restarted.create("ada", "Ada", password("second"), done); }), "");
    EXPECT_EQ(m_service->creationRequests, 1);
    EXPECT_EQ(m_service->accounts.size(), 1u);
    EXPECT_NE(m_service->accounts.at(1000).password, firstHash);
    EXPECT_EQ(restarted.password().view(), "second");

    // An empty password keeps the one set.
    const std::string secondHash = m_service->accounts.at(1000).password;
    EXPECT_EQ(finish([&](auto done) { restarted.create("ada", "Ada", PasswordBuffer(), done); }), "");
    EXPECT_EQ(m_service->accounts.at(1000).password, secondHash);
    EXPECT_EQ(m_service->creationRequests, 1);
}

TEST_F(FirstAccountTest, AnUnrecordedCreationIsAdoptedOnlyUnderItsName)
{
    startService();
    // Setup stopped after AccountsService created "ada", before recording it.
    m_service->add(1000, "grace");
    m_service->add(1001, "ada", "Ada", 1);
    SetupProgressStore store(path());
    ASSERT_EQ(store.record([](SetupProgress& progress) {
        progress.account = RecordedAccount {"ada", std::nullopt, {1000}};
    }), "");
    FirstAccount account(bus(), store);
    EXPECT_EQ(finish([&](auto done) { account.settle(done); }), "");
    EXPECT_TRUE(account.exists());
    EXPECT_EQ(store.progress().account, (RecordedAccount {"ada", 1001u, {}}));
    EXPECT_EQ(m_service->creationRequests, 0);

    // The account that appeared has another name: it is not this setup's.
    SetupProgressStore other(m_directory.path() + "/other.json");
    const RecordedAccount requested {"bob", std::nullopt, {1000}};
    ASSERT_EQ(other.record([&](SetupProgress& progress) { progress.account = requested; }), "");
    FirstAccount unrelated(bus(), other);
    EXPECT_NE(finish([&](auto done) { unrelated.settle(done); }), "");
    EXPECT_FALSE(unrelated.exists());
    EXPECT_EQ(other.progress().account, requested);
    EXPECT_NE(finish([&](auto done) { unrelated.create("bob", "Bob", password("secret"), done); }), "");
    EXPECT_EQ(m_service->creationRequests, 0);
}

TEST_F(FirstAccountTest, AnAccountThatExistedBeforeIsNeverAdopted)
{
    startService();
    m_service->add(1000, "ada", "Someone Else");
    SetupProgressStore store(path());
    ASSERT_EQ(store.record([](SetupProgress& progress) {
        progress.account = RecordedAccount {"ada", std::nullopt, {1000}};
    }), "");
    FirstAccount account(bus(), store);
    EXPECT_EQ(finish([&](auto done) { account.settle(done); }), "");
    EXPECT_FALSE(account.exists());
    EXPECT_FALSE(store.progress().account);

    // AccountsService decides on duplicates; its error is shown, nothing kept.
    EXPECT_EQ(finish([&](auto done) { account.create("ada", "Ada", password("secret"), done); }),
              "A user with name 'ada' already exists");
    EXPECT_FALSE(account.exists());
    EXPECT_FALSE(store.progress().account);
    EXPECT_TRUE(account.password().empty());
    EXPECT_EQ(m_service->creationRequests, 1);
}

TEST_F(FirstAccountTest, ADeletedAccountIsCreatedAgain)
{
    startService();
    SetupProgressStore store(path());
    ASSERT_EQ(store.record([](SetupProgress& progress) {
        progress.complete(SetupStep::Language);
        progress.complete(SetupStep::Account);
        progress.complete(SetupStep::Appearance);
        progress.account = RecordedAccount {"ada", 1005u, {}};
    }), "");
    FirstAccount account(bus(), store);
    EXPECT_EQ(finish([&](auto done) { account.settle(done); }), "");
    EXPECT_FALSE(account.exists());
    EXPECT_FALSE(store.progress().account);
    EXPECT_EQ(store.progress().completed, (std::vector<SetupStep> {SetupStep::Language}));

    EXPECT_EQ(finish([&](auto done) { account.create("ada", "Ada", password("secret"), done); }), "");
    EXPECT_TRUE(account.exists());
    EXPECT_EQ(m_service->accounts.size(), 1u);
}

TEST_F(FirstAccountTest, ARefusedPasswordIsReportedAndRetriedOnTheSameAccount)
{
    startService();
    m_service->refusePassword = true;
    SetupProgressStore store(path());
    FirstAccount account(bus(), store);
    EXPECT_EQ(finish([&](auto done) { account.create("ada", "Ada", password("secret"), done); }), "Not authorized");
    // The account exists and is recorded; no password is kept.
    EXPECT_TRUE(account.exists());
    EXPECT_EQ(store.progress().account, (RecordedAccount {"ada", 1000u, {}}));
    EXPECT_TRUE(account.password().empty());

    m_service->refusePassword = false;
    EXPECT_EQ(finish([&](auto done) { account.create("ada", "Ada", password("secret"), done); }), "");
    EXPECT_EQ(m_service->creationRequests, 1);
    EXPECT_TRUE(m_service->accounts.at(1000).password.starts_with("$6$"));
    EXPECT_EQ(account.password().view(), "secret");
}

TEST_F(FirstAccountTest, TheAppearanceIsRecordedForTheCreatedAccount)
{
    startService();
    SetupProgressStore store(path());
    FirstAccount account(bus(), store);
    EXPECT_NE(finish([&](auto done) { account.setInitialDarkMode(true, done); }), "");

    ASSERT_EQ(finish([&](auto done) { account.create("ada", "Ada", password("secret"), done); }), "");
    EXPECT_EQ(finish([&](auto done) { account.setInitialDarkMode(true, done); }), "");
    EXPECT_TRUE(m_service->accounts.at(1000).dark);
}

TEST_F(FirstAccountTest, WithoutTheServiceNothingIsDecided)
{
    // Nobody owns org.freedesktop.Accounts: a failed listing is not "no
    // accounts", so a recorded account is neither forgotten nor recreated.
    SetupProgressStore store(path());
    const RecordedAccount recorded {"ada", 1000u, {}};
    ASSERT_EQ(store.record([&](SetupProgress& progress) {
        progress.complete(SetupStep::Account);
        progress.account = recorded;
    }), "");
    FirstAccount account(bus(), store);
    EXPECT_NE(finish([&](auto done) { account.settle(done); }), "");
    EXPECT_FALSE(account.exists());
    EXPECT_EQ(store.progress().account, recorded);
    EXPECT_TRUE(store.progress().isCompleted(SetupStep::Account));
}
