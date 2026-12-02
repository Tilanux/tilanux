# Tilanux

An independently maintained desktop Linux distribution on Debian 13
(trixie), built from the current-generation Cutefish desktop
architecture: a C++20/Skia UI toolkit and applications over a Wayland
compositor. Tilanux owns its source, packaging, signed APT repository,
installer, installation ISO and website in this one repository.

**Status: prerelease, in active development.** Stated plainly:

- Source migration: complete (the monorepo, the identity, the licensing).
- Build validation: in progress (component CI and the package pipeline).
- Signed package publication: pending.
- ISO release: pending.
- Graphical testing: pending.

No Tilanux release exists yet. When one does, it will appear on the
GitHub Releases page with its checksum -- nowhere else.

## What is here

- `desktop/` — the foundation: the UI toolkit (Skia), the shared
  framework (PDFium, PackageKit client), the Wayland compositor and
  shell, the session supervisor, the display manager, the Qt platform
  integration and the XDG desktop portal.
- `apps/` — the native applications: the App Store (PackageKit and
  Flatpak), Settings, Files, Terminal, System Monitor, Disk Utility,
  Clock, Text Editor, Video Player, Calendar, Calculator, Preview.
- `services/` — the computer-use agent server.
- `installer/` — the native graphical installer.
- `assets/` — branding, the icon theme, wallpapers and the Plymouth
  boot theme.
- `distribution/` — the Debian packaging (every package's recipe, the
  build toolchain, the signed APT repository pipeline) and the
  live-build ISO configuration.
- `website/` — the public website's source.
- `docs/` — architecture, building, provenance, licensing.
- `third_party/` — documentation of the pinned external sources
  (Skia, PDFium, libghostty-vt); nothing third-party is committed.

## Heritage and attribution

Tilanux is derived from the modern Cutefish ecosystem (C++ / Skia /
Wayland — not the legacy Qt-based CutefishOS) and from the TitaniumOS
distribution that carried that architecture to a released state; the
exact source provenance of this repository's initial import is recorded
in `docs/PROVENANCE.md`, and the upstream derivation, licensing and
attribution are documented in `docs/UPSTREAM.md` and
`docs/LICENSING.md`. The inherited desktop was not built from scratch,
and this project does not claim it was.

Copyright (c) 2026 Asaad Khan — for the independently authored Tilanux
work, under the notices each file carries. Inherited upstream code
retains its original copyright and license.

## Building

The components build independently with CMake (C++20) against their
Debian 13 build dependencies; the pinned external sources are fetched by
their scripts. Local build instructions live in `docs/building.md`, and
the packaging pipeline — which builds every package in a pinned Debian 13
container, content-addressed and dependency-aware — is documented in
`distribution/packaging/README.md`.

## Releases

No release has been published yet: neither a signed archive nor an
installation ISO exists. The distribution's state, exactly as it stands,
is recorded in `progress.md`; when the first prerelease is genuinely
published it will carry its checksum on the GitHub Releases page, and
the links will be added here and to the website then.

## License

Per-file licensing under `LICENSES/`; see `docs/LICENSING.md` for the
complete picture (BSD-3-Clause, MIT, GPL-3.0 and the Tilanux
proprietary notice for eligible original contributions).
