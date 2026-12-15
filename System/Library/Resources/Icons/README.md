# Tilanux Icon Theme

Based on [WhiteSur-icon-theme](https://github.com/vinceliuice/WhiteSur-icon-theme),
pinned to pre-Tahoe tag `v2025-02-10` (commit `2c89011b43443adf512c4a59037f0513c784c422`),
with Tilanux-specific application icons and symlinks preserved.

## License

GNU General Public License v3.0 (see `LICENSE` and `AUTHORS`).

## Build and install

```sh
cmake -S . -B build
sudo cmake --install build
```

The theme installs as `Tilanux` under `/usr/share/icons`; set
`CMAKE_INSTALL_PREFIX` to choose another prefix.
