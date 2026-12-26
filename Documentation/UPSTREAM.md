# Upstream origins

Tilanux is an independently maintained distribution, and it says plainly
where its software comes from. Nothing in this repository was invented
from scratch wholesale: the desktop architecture and the bulk of its
implementation derive from the modern Cutefish ecosystem (C++20 / Skia /
Wayland — not the legacy Qt-based CutefishOS), carried to a released
state by the TitaniumOS distribution, and continued here under the
Tilanux identity. The initial import's exact revisions are recorded in
`PROVENANCE.md`.

## Component derivation

| Component | Upstream | Upstream license | Notes |
|---|---|---|---|
| System/Frameworks/TilanuxUI, System/Graphics/CoreGraphics | Cutefish toolkit (cutefishos) | BSD-3-Clause | Skia fetched pinned, not committed |
| System/Frameworks/SystemServices | Cutefish framework | BSD-3-Clause | PDFium fetched pinned |
| System/Graphics/Compositor, System/Shells | Cutefish compositor | BSD-3-Clause | Carries further-derived code: Chromium (BSD, `LICENSE.chromium`), Apple APSL-2.0 pointer acceleration, sommelier, and third-party Wayland protocol XMLs — each with its notice |
| System/Services/Session | Cutefish core | BSD-3-Clause | Session supervisor and services |
| System/Services/DisplayManager | Cutefish display manager | BSD-3-Clause | |
| System/Compatibility/Qt | Cutefish Qt platform plugins | BSD-3-Clause | |
| System/Services/DesktopPortals | Cutefish XDG desktop portal | BSD-3-Clause | |
| System/Applications/SystemSettings, filemanager, system-monitor, disk-utility, clock, text-editor, video-player, calendar, calculator, preview | the matching Cutefish applications | BSD-3-Clause | |
| System/Applications/Terminal | Cutefish terminal | MIT | Links the separately pinned libghostty-vt |
| System/Services/ComputerUse | Cutefish computer-use | BSD-3-Clause | Rust |
| installer | Cutefish installer | BSD-3-Clause | |
| System/Resources/Icons | WhiteSur-icon-theme (vinceliuice, pinned `v2025-02-10` / `2c89011b4344`) | GPL-3.0-only | Installed as the `Tilanux` theme |
| System/Resources/Wallpapers | Curated for Tilanux from Wikimedia Commons; account pictures from the Cutefish wallpapers | Public Domain, CC0-1.0, CC-BY-4.0, CC-BY-SA-4.0; Unsplash License (account pictures) | Per-file provenance in `System/Resources/Wallpapers/ATTRIBUTIONS.md` |
| Distribution/Boot/Plymouth | Cutefish plymouth themes; scripts derive from the Nitrux and Linux Mint splash themes | GPL-2.0-or-later | The GRUB theme is original Tilanux work |
| Distribution/Debian | the TitaniumOS packaging | Tilanux proprietary (original) | The signed-archive pipeline |

## Pinned external sources

Skia, PDFium and libghostty-vt are fetched reproducibly by their pinning
scripts, never committed; see `ThirdParty/README.md`. grub-btrfs
(Antynea/grub-btrfs, GPL-3.0-only) is packaged unmodified from its v4.14
release tarball, pinned by SHA-256 in
`Distribution/Debian/debian/grub-btrfs/upstream`; Debian does not ship it. Firefox ESR comes
from Debian's own archive. No Cutefish, TitaniumOS or other third-party
binary archive is depended on anywhere.

## What "derived" means here

The component trees above were imported from the maintained TitaniumOS
repositories, which themselves preserve the complete imported history of
their Cutefish upstreams. Original Cutefish copyright notices and
licenses are preserved on the files that carry them; the Tilanux
modifications built on top are credited to Asaad Khan (see
`COPYRIGHT.md`). Where a file was written fresh for this distribution —
the GRUB theme, the PackageKit client, the
services' integration files, the packaging, the distribution assembly —
it is original work and marked as such.
