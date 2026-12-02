# Licensing

Tilanux is a distribution of works under several licenses. Nothing here
is relicensed wholesale: each file keeps the license its rights
require, and the packaging states them per package.

## The licenses in play

| License | Applies to | Text |
|---|---|---|
| BSD-3-Clause | The Cutefish-derived components (toolkit, framework, compositor, core, display manager, Qt plugins, portal, most applications, installer, computer-use) | `LICENSES/BSD-3-Clause.txt` |
| MIT | The terminal; libghostty-vt (pinned) | `LICENSES/MIT.txt` |
| GPL-3.0-only | The icon theme (Colloid upstream) | `LICENSES/GPL-3.0-only.txt` |
| GPL-2.0-or-later | The Plymouth script themes | `LICENSES/GPL-2.0-or-later.txt` |
| Unsplash License | The wallpapers' photographs | upstream `LICENSE` |
| CC0-1.0 | AppStream metainfo (metadata) | `LICENSES/CC0-1.0.txt` |
| LicenseRef-Tilanux-Proprietary | The independently authored original work: the App Store, the PackageKit client, the GRUB theme, the integration files, the packaging and distribution assembly | `LICENSES/LicenseRef-Tilanux-Proprietary.txt` |
| Further licenses of derived pieces | Chromium (BSD), APSL-2.0 (pointer acceleration), the third-party Wayland protocol XMLs, sommelier, PDFium's bundled third-party code, Skia | in-tree `LICENSE.*` files where the code lives |

## The proprietary license, plainly

The original work is **not** open-source. The Tilanux Proprietary
License makes its source available and permits using, copying,
modifying and distributing it **as part of the Tilanux distribution**
and for building, studying and running Tilanux — which is what the
signed archive and the ISO do. Redistribution of that work as a
standalone product, or as part of another distribution, needs the
copyright holder's written permission.

Upstream-licensed code stays under its upstream license; permissions
already granted by BSD, MIT, GPL or the other licenses in play are not
revoked or narrowed by anything here.

## Package-level statements

Each package's `debian/copyright` is the authoritative statement for
what that package ships: the file globs, the copyright holders and the
license of each group. The App Store package, for example, is entirely
`LicenseRef-Tilanux-Proprietary`; the toolkit package is BSD-3-Clause
with its Skia vendoring stated; the icon theme package is GPL-3.0-only.

## Compliance notes

- The GPL-licensed pieces (icon theme, Plymouth scripts) ship with
  their complete corresponding source through the archive's source
  packages, exactly as the pipeline builds them.
- The AppStream metadata is CC0 so any catalog can carry it.
- The archive's public key is factual public-key material, freely
  distributable.
- `dpkg` installs exactly what `debian/copyright` describes; nothing
  ships under an unstated license.
