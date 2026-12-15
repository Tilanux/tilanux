# Titanium

Titanium is an independently maintained desktop operating system built on
Debian 13. Its desktop is written from scratch in C++ and Skia, from the
Wayland compositor to the built-in apps.

[Website](https://titaniumos.github.io) · [Download](https://titaniumos.github.io/download/) · [Installation guide](https://titaniumos.github.io/install/) · [Source](https://github.com/TitaniumOS)

This repository is the distribution itself: the Debian base selection, the
approved package set, the hardware and firmware configuration, the live
installation environment, the ISO assembly and release process, the official
website, and the project documentation. The desktop components live in their
own repositories under the
[TitaniumOS organization](https://github.com/TitaniumOS); their Debian
packaging and the signed APT archive are owned by
[TitaniumOS/packaging](https://github.com/TitaniumOS/packaging).

## Layout

```
iso/         the live-build configuration and build script of the
             installation image, and the release workflow that assembles
             and publishes it
Website/     the official website (https://titaniumos.github.io)
Documentation/        the developer documentation of the ecosystem
progress.md  the central development record: inventory, decisions, status,
             blockers, outstanding work
```

## How a release is made

1. `packaging` builds every component into Debian packages, in dependency
   order, on Debian 13, reuses the packages whose inputs did not change,
   and publishes them as the signed `trixie-nightly` suite of Titanium's
   APT archive on GitHub Pages, with a versioned snapshot on GitHub
   Releases.
2. `iso/build.sh` assembles the live installation environment with
   live-build: Debian 13 for the base, the Titanium archive for the desktop,
   the audited firmware set for the hardware, the native installer, GRUB and
   the Plymouth boot theme.
3. The [release workflow](.github/workflows/iso.yml) builds
   `Titanium-<version>-amd64.iso`, writes `SHA256SUMS`, and publishes both
   to [GitHub Releases](https://github.com/TitaniumOS/titanium/releases).

The release never compiles the desktop; it consumes published packages, so
an individual application updates through the archive without a new image.

## Building the ISO locally

On a Debian 13 machine (or any Linux with Docker), as root:

```shell
iso/build.sh
```

The build downloads the base system from Debian and the desktop from the
Titanium archive. `TITANIUM_ARCHIVE_URL` builds against another archive
address instead; `docs` for the release workflow describe what it expects
of one.

## Documentation

- [The architecture of the desktop](Documentation/architecture.md)
- [Building the components from source](Documentation/building.md)
- [The design rules of the ecosystem](Documentation/design-rules.md)
- [Translating](Documentation/translating.md)
- [The development record](progress.md)

## Hardware

Titanium targets amd64 laptops and desktops through Debian's generic kernel
and the audited firmware set in `iso/config/package-lists/firmware.list.chroot`:
Intel and AMD processors and graphics (and NVIDIA through Debian's driver
packages), Wi-Fi, Ethernet, Bluetooth, mobile broadband, touchpads and
touchscreens, audio through PipeWire with the SOF firmware, webcams,
printers and scanners. Physical verification on real hardware is performed
by the project owner; its status is recorded in [progress.md](progress.md).

## License

This repository is licensed under the [BSD-3-Clause License](LICENSE).
Individual component repositories carry their own; each preserves the
licensing and authorship of the Cutefish ecosystem Titanium's desktop is
derived from, and of every third-party work it builds on — see the
[licensing page](https://titaniumos.github.io/licensing/) of the website.
