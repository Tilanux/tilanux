// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

// tilanux-setup-state: the root-run helper over the setup-state file. The
// installation service invokes "set-pending" on the target to mark first-boot
// setup; the display manager (or an operator) may "clear" it after a usable
// account exists. It is the only program that ever creates the state, and it
// does so only when explicitly invoked -- never from a package maintainer
// script.
//
//   tilanux-setup-state set-pending [--language L] [--keyboard K]
//   tilanux-setup-state is-pending            exit 0 pending, 1 not pending,
//                                             3 cannot tell (reason on stderr)
//   tilanux-setup-state clear
//   tilanux-setup-state hints                 prints the stored hints
//
// A --state-path P overrides the default /var/lib/tilanux/setup-pending (for
// an installer operating on a mounted target, and for tests).

#include "SetupState.h"

#include <iostream>
#include <string>
#include <vector>

using tilanux::setup::SetupHints;
using tilanux::setup::SetupState;

namespace {

constexpr int kSuccess = 0;
constexpr int kNotPending = 1; // is-pending only: the file is absent
constexpr int kFailure = 1;    // an operation failed
constexpr int kUsage = 2;
constexpr int kUnknown = 3;    // is-pending only: presence cannot be established

int usage(std::ostream& out)
{
    out << "Usage: tilanux-setup-state <command> [options]\n"
           "Commands:\n"
           "  set-pending [--language L] [--keyboard K]   mark first-boot setup pending\n"
           "  is-pending                                  exit 0 if pending, 1 if not, 3 if unknown\n"
           "  clear                                       remove the setup state\n"
           "  hints                                       print the stored hints\n"
           "Options:\n"
           "  --state-path P   use P instead of "
        << tilanux::setup::kDefaultSetupStatePath << "\n";
    return kUsage;
}

// Consume "--name value" at args[i]; returns false and leaves an error on a
// missing value.
bool takeOption(const std::vector<std::string>& args, size_t& i, std::string& value)
{
    if (i + 1 >= args.size()) {
        std::cerr << "tilanux-setup-state: " << args[i] << " needs a value\n";
        return false;
    }
    value = args[++i];
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.empty())
        return usage(std::cerr);

    const std::string command = args.front();
    std::string statePath = tilanux::setup::kDefaultSetupStatePath;
    SetupHints hints;

    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--state-path") {
            if (!takeOption(args, i, statePath))
                return kUsage;
        } else if (arg == "--language") {
            if (command != "set-pending")
                return usage(std::cerr);
            if (!takeOption(args, i, hints.language))
                return kUsage;
        } else if (arg == "--keyboard") {
            if (command != "set-pending")
                return usage(std::cerr);
            if (!takeOption(args, i, hints.keyboard))
                return kUsage;
        } else if (arg == "-h" || arg == "--help") {
            usage(std::cout);
            return kSuccess;
        } else {
            std::cerr << "tilanux-setup-state: unknown option " << arg << "\n";
            return kUsage;
        }
    }

    SetupState state(statePath);

    if (command == "set-pending") {
        if (const auto status = state.setPending(hints); !status) {
            std::cerr << "tilanux-setup-state: " << status.message() << "\n";
            return kFailure;
        }
        return kSuccess;
    }
    if (command == "is-pending") {
        const auto status = state.presence();
        switch (status.presence()) {
        case tilanux::setup::SetupPresence::Pending:
            return kSuccess;
        case tilanux::setup::SetupPresence::NotPending:
            return kNotPending;
        case tilanux::setup::SetupPresence::Unknown:
            break;
        }
        std::cerr << "tilanux-setup-state: cannot tell whether setup is pending: " << status.message() << "\n";
        return kUnknown;
    }
    if (command == "clear") {
        if (const auto status = state.clear(); !status) {
            std::cerr << "tilanux-setup-state: " << status.message() << "\n";
            return kFailure;
        }
        return kSuccess;
    }
    if (command == "hints") {
        const SetupHints stored = state.hints();
        if (!stored.language.empty())
            std::cout << "language=" << stored.language << "\n";
        if (!stored.keyboard.empty())
            std::cout << "keyboard=" << stored.keyboard << "\n";
        return kSuccess;
    }

    return usage(std::cerr);
}
