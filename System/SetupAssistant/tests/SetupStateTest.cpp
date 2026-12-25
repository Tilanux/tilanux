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

    // Absent to begin with.
    check(!state.isPending(), "state should be absent before setPending");
    check(state.hints().empty(), "hints should be empty with no state");

    // Create with hints; the parent directory is made, the mode is 0600.
    SetupHints hints;
    hints.language = "en_US.UTF-8";
    hints.keyboard = "fr+oss";
    check(static_cast<bool>(state.setPending(hints)), "setPending should succeed");
    check(state.isPending(), "state should be pending after setPending");
    check(fileMode(path) == 0600, "state file should be mode 0600");

    const SetupHints read = state.hints();
    check(read.language == "en_US.UTF-8", "language hint should round-trip");
    check(read.keyboard == "fr+oss", "keyboard hint should round-trip");

    // Creating again must fail: the state exists exactly once.
    check(!state.setPending(), "setPending on an existing state should fail");

    // Clear removes it, and is idempotent.
    check(static_cast<bool>(state.clear()), "clear should succeed");
    check(!state.isPending(), "state should be absent after clear");
    check(static_cast<bool>(state.clear()), "clear on an absent state should succeed");

    // A state with no hints body carries no hints.
    SetupState plain(std::string(dir) + "/plain-pending");
    check(static_cast<bool>(plain.setPending()), "setPending without hints should succeed");
    check(plain.isPending(), "plain state should be pending");
    check(plain.hints().empty(), "plain state should carry no hints");

    std::error_code ec;
    fs::remove_all(dir, ec);

    if (failures == 0)
        std::cout << "SetupState tests passed\n";
    return failures == 0 ? 0 : 1;
}
