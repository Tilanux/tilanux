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

The Setup Assistant GUI application that this component will also host is added
by a later task.
