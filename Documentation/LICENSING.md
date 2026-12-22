# Licensing

Tilanux is a distribution of works under several licenses. Nothing here
is relicensed wholesale: each file keeps the license its rights
require, and the packaging states them per package.

## File headers
- Original files: `Copyright (c) 2026 Asaad Khan. All rights reserved.`
  followed by `Part of Tilanux. See LICENSE and NOTICE at the repository root.`
- Inherited files modified by Tilanux keep their original notice and add
  `Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.`
  The reservation covers the modifications only; the underlying file stays
  under its original license. Modifications to GPL-covered files are
  licensed under the GPL.
- Some inherited files carry no header of their own; their component's
  `LICENSE` and the package's `debian/copyright` govern them.

## The licenses in play

| License | Applies to | Text |
|---|---|---|
| BSD-3-Clause | The Cutefish-derived components (toolkit, framework, compositor, core, display manager, Qt plugins, portal, most applications, computer-use) | `LICENSES/BSD-3-Clause.txt` |
| MIT | The terminal; libghostty-vt (pinned) | `LICENSES/MIT.txt` |
| GPL-3.0-only | The icon theme (WhiteSur upstream) | `LICENSES/GPL-3.0-only.txt` |
| GPL-2.0-or-later | The Plymouth script themes | `LICENSES/GPL-2.0-or-later.txt` |
| Public Domain, CC0-1.0, CC-BY-4.0, CC-BY-SA-4.0 | The wallpapers' photographs and videos (Wikimedia Commons), per file in `System/Library/Resources/Wallpapers/ATTRIBUTIONS.md` | `LICENSES/CC0-1.0.txt`, `LICENSES/CC-BY-4.0.txt`, `LICENSES/CC-BY-SA-4.0.txt` |
| Unsplash License | The account pictures | `System/Library/Resources/Wallpapers/avatars/README.md` |
| LGPL-2.1-or-later (system library, not shipped by Tilanux) | GStreamer, which the motion wallpaper decoding helper loads dynamically | Debian's `libgstreamer1.0-0` |
| CC0-1.0 | AppStream metainfo (metadata) | `LICENSES/CC0-1.0.txt` |
| LicenseRef-Tilanux-Proprietary | The independently authored original work: the PackageKit client, the motion wallpaper engine, the Recovery utilities, the integration files, the packaging and distribution assembly, and the modifications to inherited files | `LICENSES/LicenseRef-Tilanux-Proprietary.txt` |
| LGPL-2.1-or-later | EFI-only systemd-boot changes and derived loader | [Boot package notices](../Distribution/Debian/debian/tilanux-bootloader/debian/copyright) and systemd sources in the Debian source package |
| BSD-2-Clause and embedded licenses | Debian shim and MokManager | Boot package shim notices |
| Further licenses of derived pieces | Chromium (BSD), APSL-2.0 (pointer acceleration), the third-party Wayland protocol XMLs, sommelier, PDFium's bundled third-party code, Skia | in-tree `LICENSE.*` files where the code lives |

## The proprietary license, plainly

The original work is **not** open-source. The Tilanux Proprietary
License makes its source available and permits using, copying,
modifying and distributing it **as part of the Tilanux distribution**
and for building, studying and running Tilanux — which is what the
signed archive and the ISO do. Terms for redistributing compiled
Tilanux releases beyond these permissions have not been set out
separately; the license text is the whole of what is granted. Redistribution of that work as a
standalone product, or as part of another distribution, needs the
copyright holder's written permission.

Upstream-licensed code stays under its upstream license; permissions
already granted by BSD, MIT, GPL or the other licenses in play are not
revoked or narrowed by anything here.

## Package-level statements

Each package's `debian/copyright` is the authoritative statement for
what that package ships: the file globs, the copyright holders and the
license of each group. TilanuxUI and CoreGraphics retain the inherited BSD-3-Clause
sources and Skia notices alongside the independently authored Tilanux
files. The WhiteSur icon theme is GPL-3.0-only.

## Compliance notes

- The GPL-licensed pieces (icon theme, Plymouth scripts) and the CC
  BY-SA wallpapers ship with
  their complete corresponding source through the archive's source
  packages, exactly as the pipeline builds them.
- The AppStream metadata is CC0 so any catalog can carry it.
- The archive's public key is factual public-key material, freely
  distributable.
- `dpkg` installs exactly what `debian/copyright` describes; nothing
  ships under an unstated license.
