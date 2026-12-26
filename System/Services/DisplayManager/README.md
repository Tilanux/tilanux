# tilanux-dm

The Tilanux display manager. It runs the login screen and starts the Wayland
session the user picks.

## Dependencies

Foundation
and PAM; `tilanux-compositor` at runtime. GoogleTest for the tests.

## Build

```shell
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

A source install needs the login screen's user once:

```shell
sudo adduser --system --group --home /var/lib/tilanux-greeter tilanux-greeter
```

## Enable

```shell
sudo systemctl disable sddm
sudo systemctl enable tilanux-dm
```

To log a user in without a password once per boot, as a live system does,
add to `/etc/tilanux-dm.conf`:

```ini
[Autologin]
User=tilanux
# Optional; the default session otherwise.
Session=tilanux-wayland
# Optional: log the user in again whenever the session ends, unless it ended
# within five seconds of being shown.
Relogin=true
```

## First-boot setup

While the root-owned setup state `/var/lib/tilanux/setup-pending` exists, the
setup session takes the login screen's place and automatic login is ignored.
It runs as the `tilanux-setup` system user through the `tilanux-dm-setup` PAM
service, which admits only that user, on the login screen's VT:
`tilanux-wayland-session --role setup`. It owns the greeter socket while it
runs. When it ends while setup is still pending it is started again with the
login screen's backoff; without the setup state the login screen starts.
Only a state file that does not exist (ENOENT) means setup is complete. When
its presence cannot be established (EACCES, EIO, ENOTDIR...) the daemon starts
neither the login screen, which could skip a pending setup, nor the setup
session, which could offer account administration on a configured system;
it logs the error, does not log anybody in automatically, and decides again
with the login screen's backoff.
The setup session's environment also carries the installer's language and
keyboard preselection hints from the state's body
(`TILANUX_SETUP_LANGUAGE_HINT`, `TILANUX_SETUP_KEYBOARD_HINT`), which only
root can read; the login screen never receives them.

The setup session completes setup in this order:

1. `org.tilanux.DisplayManager.CompleteSetup`. Only the setup session's uid,
   as the bus reports it from the kernel, may call it. The daemon removes the
   setup state only after it finds a regular account (1000 <= UID < 65534)
   with a login shell from `/etc/shells` and a shadow password that is neither
   empty nor locked; otherwise it refuses and setup stays pending.
2. The handoff: one `create_session` on the greeter socket, authenticated by
   PAM with the account's password like any login, then `start_session` of
   the default session. The setup session ends once the account's session
   holds its VT. A handoff that fails, is cancelled or disconnects is followed
   by the login screen, since the setup state is already gone.

Before `CompleteSetup` succeeds the setup session can log nobody in, and it
hands over at most one login.

## Tests

```shell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```
