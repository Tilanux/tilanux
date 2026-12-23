# Tilanux Framework

Shared system APIs for Tilanux components and applications, on the
Foundation.

- `SystemConfiguration/`: clients of system services, one directory per
  domain (`Accounts`, `Appearance`, `Audio`, `Bluetooth`, `DateTime`,
  `Displays`, `Fingerprint`, `Network`, `Packages`, `Power`), one library per
  client, in the `TilanuxClients` package. `Power` holds the UPower and
  power-profiles clients.
- `DocumentServices/Files/`: file listing, MIME types, operations, trash, volumes and
  thumbnails, in the `TilanuxFiles` package.
- `DocumentServices/PDF/`: PDF documents (pages, rendering, text, search, links, outline)
  read with [PDFium](https://pdfium.googlesource.com/pdfium/), in the
  `TilanuxPdf` package.
- `SystemInformation/` provides two libraries in `TilanuxSystem`. Link `Tilanux::System`
  for machine and process identity, or `Tilanux::Resources` for resource
  snapshots. The reader keeps the previous sample to calculate rates.
  Use one reader per sampling stream on a worker thread. Check the snapshot
  status before displaying rates. The first sample establishes a baseline.

## Dependencies

### Debian/Ubuntu

```shell
sudo apt install cmake pkg-config build-essential git curl \
    libicu-dev libpng-dev \
    libpipewire-0.3-dev libspa-0.2-dev libgtest-dev \
    libfreetype-dev libharfbuzz-dev liblcms2-dev libopenjp2-7-dev libjpeg-dev zlib1g-dev \
    libhwy-dev libabsl-dev
```

### Arch Linux

```shell
sudo pacman -S --needed base-devel cmake pkgconf git curl \
    icu libpng pipewire gtest \
    freetype2 harfbuzz lcms2 openjpeg2 libjpeg-turbo zlib highway abseil-cpp
```

and TilanuxUI.

## Build and Install

PDFium is fetched at a pinned revision and built into `tilanux-pdf`:

```shell
scripts/fetch-pdfium.sh
mkdir build
cd build
cmake ..
make
sudo make install
```

## License

BSD-3-Clause; see [LICENSE](LICENSE). PDFium, built into `tilanux-pdf`, is
under its own BSD-style licence, in `third_party/pdfium/LICENSE` once
fetched; its bundled AGG 2.3 under the notices in its sources.
