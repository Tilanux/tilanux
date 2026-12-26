# TilanuxUI

The UI toolkit of the Tilanux desktop: a Wayland client for
tilanux-compositor, drawing with Skia on GLES, with retained views, text
layout, controls and frame-paced animation.

## Dependencies

Install `tilanux-foundation-dev` and `tilanux-protocols` before configuring.

### Debian/Ubuntu

```shell
sudo apt install cmake ninja-build clang pkg-config python3 git \
    libwayland-dev wayland-protocols libegl-dev libgles-dev libxkbcommon-dev libsystemd-dev \
    libfontconfig-dev libfreetype-dev libharfbuzz-dev libicu-dev \
    libpng-dev libjpeg-dev zlib1g-dev libexpat1-dev \
    libwebp-dev libtiff-dev libheif-dev libjxl-dev
```

### Arch Linux

```shell
sudo pacman -S --needed base-devel cmake ninja clang pkgconf python git \
    wayland wayland-protocols libglvnd libxkbcommon systemd-libs fontconfig freetype2 harfbuzz icu \
    libpng libjpeg-turbo zlib expat libwebp libtiff libheif libjxl
```

## Build

Skia is fetched at a pinned revision and built as part of the project:

```shell
scripts/fetch-skia.sh
mkdir build
cd build
cmake ..
make
```

`examples/` has a demo window, `tilanux-ui-demo`, and
`tilanux-ui-gallery` with every control.

## Source layout

`src/` is grouped by responsibility (`application`, `windows`, `controls`,
`layout`, `containers`, `navigation`, `menus`, `presentation`, `text`,
`input`, `appearance`, `drawing`, `animation`, `platform`, and `assistant`:
the centred assistant frame, page, cards, choice and summary rows, account
picture and the one window-sizing metric the installer and the Setup
Assistant share). The header map in
`src/CMakeLists.txt` stages each header at its include path (`ui/<Name>.h`,
`platform/<Name>.h`) and installs it there, so the SDK paths do not follow
the source layout. CoreGraphics is compiled from
`System/Graphics/CoreGraphics` in the same project.

## License

BSD-3-Clause; see [LICENSE](LICENSE).
