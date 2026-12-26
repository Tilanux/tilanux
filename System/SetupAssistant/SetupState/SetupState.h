// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <string>
#include <system_error>
#include <vector>

namespace tilanux::setup {

// The default path of the root-owned setup-state file. Its presence is the
// single signal that first-boot setup is pending; only root can create or
// remove it, and it carries mode 0600. No behaviour is inferred from the
// wider filesystem -- this one file is the authority.
inline constexpr char kDefaultSetupStatePath[] = "/var/lib/tilanux/setup-pending";

// Optional installer-provided preselection hints stored in the state body.
// The language tag and keyboard layout only: never a secret, never a
// password. The body is optional; presence of the file, not its contents,
// is what marks setup pending.
struct SetupHints
{
    std::string language; // locale tag the installer offered, e.g. "en_US.UTF-8"
    std::string keyboard; // XKB layout(+variant), e.g. "us" or "fr+oss"

    bool empty() const { return language.empty() && keyboard.empty(); }
};

// The outcome of a state operation. A failed operation carries the context
// and the system error so the caller can report something actionable; the
// facility never fails silently.
class SetupStateStatus
{
public:
    static SetupStateStatus success() { return {}; }
    static SetupStateStatus failure(std::string context, std::error_code code)
    {
        return SetupStateStatus(std::move(context), code);
    }

    explicit operator bool() const { return !m_code; } // true on success
    bool ok() const { return !m_code; }
    std::error_code code() const { return m_code; }
    // "context: reason" for a log line or the tool's stderr.
    std::string message() const;

private:
    SetupStateStatus() = default;
    SetupStateStatus(std::string context, std::error_code code)
        : m_context(std::move(context)), m_code(code)
    {
    }

    std::string m_context;
    std::error_code m_code;
};

// What a presence check of the state file established.
enum class SetupPresence {
    Pending,    // the file exists
    NotPending, // the file does not exist (ENOENT)
    // Presence could not be established (EACCES, EIO, ENOTDIR, ELOOP...).
    // It is neither answer: a caller decides explicitly what is safe.
    Unknown,
};

// The outcome of a presence check: the presence and, when it is Unknown,
// the context and the system error that kept it from being established.
class SetupPresenceStatus
{
public:
    static SetupPresenceStatus pending() { return SetupPresenceStatus(SetupPresence::Pending, {}, {}); }
    static SetupPresenceStatus notPending() { return SetupPresenceStatus(SetupPresence::NotPending, {}, {}); }
    static SetupPresenceStatus unknown(std::string context, std::error_code code)
    {
        return SetupPresenceStatus(SetupPresence::Unknown, std::move(context), code);
    }

    SetupPresence presence() const { return m_presence; }
    // Set only when the presence is Unknown.
    std::error_code code() const { return m_code; }
    // "context: reason" when the presence is Unknown; empty otherwise.
    std::string message() const;

private:
    SetupPresenceStatus(SetupPresence presence, std::string context, std::error_code code)
        : m_presence(presence), m_context(std::move(context)), m_code(code)
    {
    }

    SetupPresence m_presence;
    std::string m_context;
    std::error_code m_code;
};

// The root-owned setup state as a file on the installed system. The object
// is a thin handle over a path; it holds no descriptor and owns no process
// resource. Creating and clearing the state, and reading its hints, require
// root; checking presence does not.
class SetupState
{
public:
    explicit SetupState(std::string path = kDefaultSetupStatePath);

    const std::string& path() const { return m_path; }

    // Create the state file exactly once, atomically (O_CREAT | O_EXCL,
    // mode 0600), creating the parent directory if it is missing. The
    // installation service calls this on the target; it is the only way the
    // state is ever created, and it is never called from a maintainer
    // script. Optionally stores the language/keyboard hints as the body. If
    // the file already exists the call fails so the caller learns setup was
    // already pending rather than silently overwriting the hints. Must run
    // as root.
    SetupStateStatus setPending(const SetupHints& hints = {});

    // Whether setup is pending: whether the state file exists. Only ENOENT
    // means not pending; every other failure of the check is Unknown, so a
    // caller never mistakes an unreadable state for a completed setup.
    SetupPresenceStatus presence() const;

    // Remove the state file. The display manager calls this after it has
    // verified that a usable regular account exists. An already-absent file
    // is success; any other failure is reported. Must run as root.
    SetupStateStatus clear();

    // The stored hints. Empty when the file is absent, carries no body, or
    // cannot be read; it never fails loudly, because a missing hint only
    // means nothing was preselected. The file is root's alone (mode 0600), so
    // only root reads them here: the display manager does, and hands them to
    // the setup session through hintEnvironment().
    SetupHints hints() const;

private:
    std::string m_path;
};

// The setup session's environment variables that carry the hints from the
// display manager, which reads the root-only state, to the Setup Assistant,
// which runs as the setup user and cannot.
inline constexpr char kLanguageHintVariable[] = "TILANUX_SETUP_LANGUAGE_HINT";
inline constexpr char kKeyboardHintVariable[] = "TILANUX_SETUP_KEYBOARD_HINT";

// "VARIABLE=value" for each non-empty hint, control characters dropped, for
// the environment of the setup session. No hint yields no variable.
std::vector<std::string> hintEnvironment(const SetupHints& hints);

// The hints this process's environment carries, control characters dropped;
// empty where none is set. The values are preselection only: the caller
// still checks them against what it offers before showing them.
SetupHints hintsFromEnvironment();

} // namespace tilanux::setup
