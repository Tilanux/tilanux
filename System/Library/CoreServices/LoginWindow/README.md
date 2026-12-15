# tilanux-dm

The Tilanux display manager. It runs the login screen and starts the Wayland
session the user picks.

## Dependencies

The base library of [tilanux-toolkit](https://github.com/Tilanux/tilanux-toolkit)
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

## Tests

```shell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```
