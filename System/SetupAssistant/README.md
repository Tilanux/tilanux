# Setup Assistant

The native first-boot Setup Assistant of the installed Tilanux system, and the
tooling around the root-owned setup state that governs it.

## Setup state

`/var/lib/tilanux/setup-pending` is a root-owned file, mode 0600. Its presence
is the single signal that first-boot setup is pending; only root can create or
remove it. The installation service creates it on the target at install time,
and the display manager removes it after a usable regular account exists. No
behaviour is inferred from the wider filesystem.

`SetupState/` holds the facility:

- `libtilanux-setupstate` (`Tilanux::SetupState`) exposes `setPending(hints)`,
  `presence()`, `clear()` and `hints()`. `presence()` answers `Pending`,
  `NotPending` (only for ENOENT) or `Unknown` with the system error, so no
  caller takes a state it cannot check for a completed setup;
  `tilanux-setup-state is-pending` exits 0, 1 or 3 for them. Creation is atomic and happens
  exactly once (`O_CREAT | O_EXCL`, mode 0600); failures are reported, never
  silent. The optional body stores installer language/keyboard preselection
  hints only -- never a secret. Only root can read the body, so the display
  manager reads `hints()` and passes them, through `hintEnvironment()`, to the
  setup session's environment as `TILANUX_SETUP_LANGUAGE_HINT` and
  `TILANUX_SETUP_KEYBOARD_HINT`; the assistant, running as `tilanux-setup`,
  reads them back with `hintsFromEnvironment()`.
- `tilanux-setup-state` is the root-run helper the installer invokes
  (`set-pending`) and the display manager may call (`clear`). It is the only
  program that ever creates the state, and only when explicitly invoked. No
  package maintainer script creates it, so installing or upgrading a package
  never marks setup pending.

## Offered languages

`data/offered-languages`, installed as
`/usr/share/tilanux-setup-assistant/offered-languages`, lists the languages
the assistant offers: one line per language with the language code
(`zh_Hans_CN`), the system locale (`zh_CN.UTF-8`) and the language's own name,
separated by single tabs. `OfferedLanguages/OfferedLanguages.h` reads it
strictly; any malformed line refuses the whole file.

The image builder generates exactly these locales in the system payload:

    tilanux-setup-languages locale-gen [--catalog F] [--supported F]

prints the `locale.gen` line of every offered locale, once each, spelled as
Debian's `/usr/share/i18n/SUPPORTED` spells it (`de_DE.UTF-8 UTF-8`, but
`vi_VN UTF-8` for a locale whose only charset is UTF-8). It fails, printing
nothing, if the catalog is malformed or the list does not offer a locale in
UTF-8.

## Setup user and privilege boundary

The `tilanux-setup-assistant` package creates the `tilanux-setup` system
account (locked password, no login shell) in its `postinst`, and ships
`data/60-tilanux-setup.rules`, which authorizes that user -- only from a local,
active session -- for account administration, system locale and keyboard, date
and time, host name, NetworkManager system connections, and power off / reboot.
Nothing broader; no global bypass.

## The assistant

`tilanux-setup-assistant` (`src/`) runs as `tilanux-setup` in the Setup
session; the Setup shell starts it, with its end of the shell's handoff
channel as `--handoff-fd`, and restarts it if it exits before it asked for
the handoff. Its steps are greeting and language, region and keyboard, network,
local account, date and time, appearance and final configuration
(`SetupWorkflow`). The network step is shown only while the system has a
wired or wireless device, and Continue Without Network moves on from it.

Each step applies its choice only when the user continues, through the
shared system configuration clients: the Locale client (it reads `locale1`,
which Debian keeps read-only, and sets the system locale and keyboard
through `org.tilanux.Locales`, which writes `/etc/locale.conf` with
`update-locale` and `/etc/default/keyboard`; and the xkb layout catalog),
the Network client (NetworkManager; a new Wi-Fi profile
is a system connection), the Accounts client and the Hostname client
(`hostname1`), TimeZoneCatalog and TimeDate (`timedate1`), and the session's
appearance service. The window moves on only after the service reported
success; a failure stays on the step, shows the service's error and offers
to try again.
The installer's hints preselect the language and keyboard layout without
applying them. The gettext domain is `tilanux-setup-assistant` (`po/`).

The account step creates the first account as an administrator through
AccountsService (`FirstAccount`): the shared validation, the shared
`cryptPassword`, `CreateUser`, then `SetPassword` and the regular password
mode, each reporting its outcome. The appearance step applies the choice to
the setup session and records it for that account in AccountsService's
`org.tilanux.Accounts.InitialAppearance` vendor extension, which the
account's first session adopts. The password stays in memory only, in a
`PasswordBuffer` that is wiped when it is no longer needed.

Each completed step and the account are recorded in
`~/.local/state/tilanux-setup/progress.json` (`SetupProgress`), written
atomically and read strictly; it never holds a password. A restarted
assistant resumes at the first step not recorded complete and never creates
a second account: a recorded account AccountsService lists is kept, one it
no longer lists is created again, and a creation whose outcome was not
recorded is settled by `settleRecordedAccount` (see `FirstAccount.h`).

Setup completes from the final step, and only once every required step is
recorded complete with the account's uid (`stepBlockingCompletion`). The
assistant calls `org.tilanux.DisplayManager.CompleteSetup`, which verifies a
usable account and removes the setup state; a failure stays on the final
step with the display manager's error and a retry. Once it succeeded the
steps go and the multilingual welcome (`WelcomeView`) runs on its own; after
it, the assistant sends the account name and password to the Setup shell
over the handoff channel (`SessionHandoffClient`) and wipes the password. The
shell authenticates the account through the display manager's greeter
protocol and PAM; after a failure it ends the setup session and the display
manager shows the login screen. A restarted assistant no longer holds the
password and asks for it on the final step. SIGTERM, SIGHUP and SIGINT quit
the loop, so the password is wiped on exit too.
