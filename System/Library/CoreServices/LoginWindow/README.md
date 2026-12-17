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

The greeter uses its system PAM service. Interactive sessions require
normal PAM authentication through the selected login screen.

## Tests

```shell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```
