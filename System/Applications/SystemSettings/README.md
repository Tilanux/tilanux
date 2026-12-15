# Settings

System Information opens from **About Tilanux** in the system menu.
Its **More Info…** action opens `tilanux-settings -m about` to change
the device name or review the system details and licenses.

Both views load system information on a worker thread. The reported memory
is usable memory from the kernel. Device and graphics details depend on
firmware and driver information.

<img src="screenshots/settings.png" alt="Settings" width="937">

## Dependencies

Settings is built on TilanuxUI
and the clients of SystemServices;
install those first.

Arch/Manjaro Dependencies:
```shell
sudo pacman -S cmake pkgconf icu libxcrypt fontconfig libxcursor libxkbcommon expat systemd-libs
```

Debian/Ubuntu Dependencies:
```shell
sudo apt install cmake pkg-config libicu-dev libcrypt-dev libfontconfig-dev libxcursor-dev libxkbcommon-dev libexpat1-dev libsystemd-dev
```

## Build

```shell
mkdir build
cd build
cmake -DCMAKE_INSTALL_PREFIX:PATH=/usr ..
make
sudo make install
```

## License

See [LICENSE](LICENSE) for the upstream BSD terms and the repository
[LICENSE](../../LICENSE) and [NOTICE](../../NOTICE) for Tilanux contributions.
