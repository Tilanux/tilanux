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
  `isPending()`, `clear()` and `hints()`. Creation is atomic and happens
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

## Setup user and privilege boundary

The `tilanux-setup-assistant` package creates the `tilanux-setup` system
account (locked password, no login shell) in its `postinst`, and ships
`data/60-tilanux-setup.rules`, which authorizes that user -- only from a local,
active session -- for account administration, system locale and keyboard, date
and time, host name, NetworkManager system connections, and power off / reboot.
Nothing broader; no global bypass.

The Setup Assistant GUI application that this component will also host is added
by a later task.
