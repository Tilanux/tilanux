# titanium-dm

The Titanium display manager. It runs the login screen and starts the Wayland
session the user picks.

## Dependencies

The base library of [titanium-toolkit](https://github.com/TitaniumOS/titanium-toolkit)
and PAM; `titanium-compositor` at runtime. GoogleTest for the tests.

## Build

```shell
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

A source install needs the login screen's user once:

```shell
sudo adduser --system --group --home /var/lib/titanium-greeter titanium-greeter
```

## Enable

```shell
sudo systemctl disable sddm
sudo systemctl enable titanium-dm
```

To log a user in without a password once per boot, as a live system does,
add to `/etc/titanium-dm.conf`:

```ini
[Autologin]
User=titanium
# Optional; the default session otherwise.
Session=titanium-wayland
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
