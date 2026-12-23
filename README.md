# Tilanux

Tilanux is a Debian 13 (trixie) system for AMD64. Its native C++20
applications use TilanuxUI on Wayland. The compositor embeds the shells
and runs XWayland on demand. GTK, Qt, Electron and Flatpak applications
use the existing Linux desktop interfaces.

## Source tree

| Directory | Contents |
| --- | --- |
| [System/Applications](System/Applications) | Files, System Settings, System Information, Activity Monitor, Disk Utility, Terminal, Text Editor, Preview, Video Player, Calculator, Calendar and Clock |
| [System/Frameworks](System/Frameworks) | Foundation (with LaunchServices), TilanuxUI and the SystemServices clients |
| [System/Graphics](System/Graphics) | The Wayland compositor and CoreGraphics |
| [System/Shells](System/Shells) | The shells the compositor embeds: menu bar, Dock, Launchpad, notifications, wallpaper, system prompts, and the installation and desktop presentations of the live session |
| [System/Services](System/Services) | Session services, the display manager, file services, desktop portals and Computer Use |
| [System/Protocols](System/Protocols) | Wayland protocol definitions |
| [System/Compatibility](System/Compatibility) | Qt integration |
| [System/Resources](System/Resources) | Icons, wallpapers and branding |
| [Distribution](Distribution) | Debian packaging, boot artwork, installer and live image |
| [Developer](Developer) | Build tools and an independent SDK example |
| [Documentation](Documentation) | Architecture, engineering practices, development, provenance and licensing |
| [ThirdParty](ThirdParty) | Pinned external dependencies |
| [Website](Website) | Website source |

The [native SDK](Documentation/SDK.md) describes installed CMake targets,
the ABI boundary and how to build a client. The [architecture](Documentation/architecture.md)
covers startup, window ownership and service contracts.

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
their scripts. Component build instructions live in `Documentation/building.md`, and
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
QEMU, but not yet verified on physical hardware. Development images are separate GitHub Actions artifacts.

## License

Per-file licensing under `LICENSES/`; see `Documentation/LICENSING.md` for the
complete picture (BSD-3-Clause, MIT, GPL-3.0 and the Tilanux
proprietary notice for eligible original contributions).
