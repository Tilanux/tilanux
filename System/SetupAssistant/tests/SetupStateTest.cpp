// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

// Unit tests for the setup-state facility. They run unprivileged against a
// private temporary directory, so they exercise the create/presence/clear/
// hint semantics and the file's mode and single-creation guarantee without
// needing root or the real /var/lib path.

#include "SetupState.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <sys/stat.h>

using tilanux::setup::SetupHints;
using tilanux::setup::SetupPresence;
using tilanux::setup::SetupState;

namespace {

int failures = 0;

void check(bool condition, const std::string& what)
{
    if (!condition) {
        std::cerr << "FAIL: " << what << "\n";
        ++failures;
    }
}

mode_t fileMode(const std::string& path)
{
    struct stat st{};
    if (::stat(path.c_str(), &st) != 0)
        return 0;
    return st.st_mode & 07777;
}

} // namespace

int main()
{
    namespace fs = std::filesystem;
    char tmpl[] = "/tmp/tilanux-setupstate-test-XXXXXX";
    const char* dir = ::mkdtemp(tmpl);
    if (!dir) {
        std::cerr << "FAIL: could not create a temporary directory\n";
        return 1;
    }
    // Exercise directory creation too: the state sits under a subdirectory
    // that does not yet exist.
    const std::string path = std::string(dir) + "/lib/tilanux/setup-pending";
    SetupState state(path);

    // Absent to begin with: its directory does not exist either, and that
    // is ENOENT too.
    check(state.presence().presence() == SetupPresence::NotPending, "state should be absent before setPending");
    check(state.presence().message().empty(), "a determined presence should carry no message");
    check(state.hints().empty(), "hints should be empty with no state");

    // Create with hints; the parent directory is made, the mode is 0600.
    SetupHints hints;
    hints.language = "en_US.UTF-8";
    hints.keyboard = "fr+oss";
    check(static_cast<bool>(state.setPending(hints)), "setPending should succeed");
    check(state.presence().presence() == SetupPresence::Pending, "state should be pending after setPending");
    check(fileMode(path) == 0600, "state file should be mode 0600");

    const SetupHints read = state.hints();
    check(read.language == "en_US.UTF-8", "language hint should round-trip");
    check(read.keyboard == "fr+oss", "keyboard hint should round-trip");

    // Creating again must fail: the state exists exactly once.
    check(!state.setPending(), "setPending on an existing state should fail");

    // Clear removes it, and is idempotent.
    check(static_cast<bool>(state.clear()), "clear should succeed");
    check(state.presence().presence() == SetupPresence::NotPending, "state should be absent after clear");
    check(static_cast<bool>(state.clear()), "clear on an absent state should succeed");

    // A state with no hints body carries no hints.
    SetupState plain(std::string(dir) + "/plain-pending");
    check(static_cast<bool>(plain.setPending()), "setPending without hints should succeed");
    check(plain.presence().presence() == SetupPresence::Pending, "plain state should be pending");
    check(plain.hints().empty(), "plain state should carry no hints");

    // A presence that cannot be established is neither answer. ENOTDIR: a
    // component of the path is a regular file (the plain state itself).
    const SetupState blocked(plain.path() + "/setup-pending");
    const auto unknown = blocked.presence();
    check(unknown.presence() == SetupPresence::Unknown, "an uncheckable state should be Unknown");
    check(unknown.code() == std::errc::not_a_directory, "Unknown should carry the system error");
    check(unknown.message().find(blocked.path()) != std::string::npos,
          "Unknown should name the path it could not check");

    // The hints reach the setup session through its environment: what
    // hintEnvironment produces, hintsFromEnvironment reads back, with control
    // characters dropped on the way so no value can split into another.
    using tilanux::setup::hintEnvironment;
    using tilanux::setup::hintsFromEnvironment;
    using tilanux::setup::kKeyboardHintVariable;
    using tilanux::setup::kLanguageHintVariable;
    ::unsetenv(kLanguageHintVariable);
    ::unsetenv(kKeyboardHintVariable);
    check(hintsFromEnvironment().empty(), "no variables should carry no hints");
    check(hintEnvironment(SetupHints {}).empty(), "no hints should yield no variables");

    SetupHints crafted;
    crafted.language = "de_DE.UTF-8\n";
    crafted.keyboard = "de\x1b+nodeadkeys";
    const std::vector<std::string> environment = hintEnvironment(crafted);
    check(environment.size() == 2, "two hints should yield two variables");
    check(environment.size() == 2
                  && environment[0] == std::string(kLanguageHintVariable) + "=de_DE.UTF-8"
                  && environment[1] == std::string(kKeyboardHintVariable) + "=de+nodeadkeys",
          "variables should carry the sanitized hints");
    std::vector<std::string> storage = environment; // putenv keeps the pointer
    for (std::string& variable : storage)
        ::putenv(variable.data());
    const SetupHints received = hintsFromEnvironment();
    check(received.language == "de_DE.UTF-8", "language hint should round-trip the environment");
    check(received.keyboard == "de+nodeadkeys", "keyboard hint should round-trip the environment");

    SetupHints keyboardOnly;
    keyboardOnly.keyboard = "us";
    const std::vector<std::string> single = hintEnvironment(keyboardOnly);
    check(single.size() == 1 && single[0] == std::string(kKeyboardHintVariable) + "=us",
          "only the non-empty hint should become a variable");

    ::unsetenv(kLanguageHintVariable);
    ::unsetenv(kKeyboardHintVariable);

    std::error_code ec;
    fs::remove_all(dir, ec);

    if (failures == 0)
        std::cout << "SetupState tests passed\n";
    return failures == 0 ? 0 : 1;
}
