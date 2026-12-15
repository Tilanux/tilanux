# Settings

System Settings includes the detailed About page and a standalone
**About Tilanux** window. Launch the window from the system menu or with
`tilanux-settings --about`. Repeated requests activate the window through
`org.tilanux.About` on the session bus. **More Info…** opens the detailed
page, where you can change the device name and review licenses.

Both views load system information on a worker thread. The reported memory
is usable memory from the kernel. Device and graphics details depend on
firmware and driver information.

<img src="screenshots/settings.png" alt="Settings" width="937">

## Dependencies

Settings is built on [tilanux-toolkit](https://github.com/Tilanux/tilanux-toolkit)
and the clients of [tilanux-framework](https://github.com/Tilanux/tilanux-framework);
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
