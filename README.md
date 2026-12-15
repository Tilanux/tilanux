# Tilanux

An independently maintained desktop Linux distribution on Debian 13
(trixie), built from the current-generation Cutefish desktop
architecture: a C++20/Skia UI toolkit and applications over a Wayland
compositor. Tilanux owns its source, packaging, signed APT repository,
installer, installation ISO and website in this one repository.

**Status: first prerelease published (Tilanux 0.1.0).** Stated plainly:

- Source migration: complete (the monorepo, the identity, the licensing).
- Build validation: complete (component CI and the package pipeline,
  green with evidence in `progress.md`).
- Signed package publication: complete — the signed APT archive serves
  all 28 packages at https://tilanux.github.io/apt.
- ISO release: published — [Tilanux 0.1.0](https://github.com/Tilanux/tilanux/releases/tag/v0.1.0),
  a prerelease, with its checksum on the GitHub Releases page.
- Graphical testing: the published image boots to a live session under
  an automated QEMU check; verification on physical hardware is still
  pending and stated as such everywhere a user might read otherwise.

The release, its checksum and every later one appear on the GitHub
Releases page -- nowhere else. Do not trust mirrors.

## What is here

- `desktop/` — the foundation: the UI toolkit (Skia), the shared
  framework (PDFium, PackageKit client), the Wayland compositor and
  shell, the session supervisor, the display manager, the Qt platform
  integration and the XDG desktop portal.
- `apps/` — the native applications: Settings, Files, Terminal,
  Activity Monitor, Disk Utility, Clock, Text Editor, Video Player,
  Calendar, Calculator, Preview.
- `services/` — the computer-use agent server.
- `installer/` — the native graphical installer.
- `assets/` — branding, the icon theme, wallpapers and the Plymouth
  boot theme.
- `distribution/` — the Debian packaging (every package's recipe, the
  build toolchain, the signed APT repository pipeline) and the
  live-build ISO configuration.
- `Website/` — the public website's source.
- `Documentation/` — architecture, building, provenance, licensing.
- `third_party/` — documentation of the pinned external sources
  (Skia, PDFium, libghostty-vt); nothing third-party is committed.

## Heritage and attribution

Tilanux is derived from the modern Cutefish ecosystem (C++ / Skia /
Wayland — not the legacy Qt-based CutefishOS) and from the TitaniumOS
distribution that carried that architecture to a released state; the
exact source provenance of this repository's initial import is recorded
in `Documentation/PROVENANCE.md`, and the upstream derivation, licensing and
attribution are documented in `Documentation/UPSTREAM.md` and
`Documentation/LICENSING.md`. The inherited desktop was not built from scratch,
and this project does not claim it was.

Copyright (c) 2026 Asaad Khan — for the independently authored Tilanux
work, under the notices each file carries. Inherited upstream code
retains its original copyright and license.

## Building

The components build independently with CMake (C++20) against their
Debian 13 build dependencies; the pinned external sources are fetched by
their scripts. Local build instructions live in `Documentation/building.md`, and
the packaging pipeline — which builds every package in a pinned Debian 13
container, content-addressed and dependency-aware — is documented in
`Distribution/Debian/README.md`.

## Releases

**Tilanux 0.1.0** — the first prerelease, Debian 13 (trixie), amd64:

- [Tilanux-0.1.0-amd64.iso](https://github.com/Tilanux/tilanux/releases/download/v0.1.0/Tilanux-0.1.0-amd64.iso)
  (1,619,443,712 bytes, SHA-256
  `65650cebd40bf13d5121f1f8c083de8954d8a24760e1125e2462f24f496460a7`)
- [SHA256SUMS](https://github.com/Tilanux/tilanux/releases/download/v0.1.0/SHA256SUMS)
- [The release and its notes](https://github.com/Tilanux/tilanux/releases/tag/v0.1.0)

It is a prerelease: automatically built, verified and boot-tested under
QEMU, but not yet verified on physical hardware. The distribution's
state, exactly as it stands, is recorded in `progress.md`.

## License

Per-file licensing under `LICENSES/`; see `Documentation/LICENSING.md` for the
complete picture (BSD-3-Clause, MIT, GPL-3.0 and the Tilanux
proprietary notice for eligible original contributions).
