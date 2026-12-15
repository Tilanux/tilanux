# Provenance of the initial import

Every source below was imported from its TitaniumOS repository's
maintained HEAD as a plain tree (git archive), preserving file modes and
symbolic links, without importing any Git history. The TitaniumOS
repositories remain untouched as historical references.

| Monorepo path | Source repository | Imported revision | Subject |
|---|---|---|---|
| `desktop/toolkit` | `TitaniumOS/titanium-toolkit` | `6bfffe9a` | Tests: the fail marker's migrated hash, and the URL's wider glyphs |
| `desktop/framework` | `TitaniumOS/titanium-framework` | `43b2f272` | PackageKit tests: the package id sits at index 2 of the a(uuss) entry |
| `desktop/compositor` | `TitaniumOS/titanium-compositor` | `8527204f` | Tests: the Silver geometry, and the search list after the rename |
| `desktop/core` | `TitaniumOS/titanium-core` | `f3684c4b` | Tests: the sorted scope names answer the titanium rename |
| `desktop/display-manager` | `TitaniumOS/titanium-dm` | `03ac3c48` | daemon: wait 150 s for a session's display and log takeover failures |
| `desktop/qt-plugins` | `TitaniumOS/qt-plugins` | `dc284a84` | Follow the accent and the Silver palette in Qt applications |
| `desktop/portals` | `TitaniumOS/xdg-desktop-portal-titanium` | `c2143a6d` | Tests: a mode change announces the accent colour beside the scheme |
| `apps/store` | `TitaniumOS/store` | `bad64baa` | The description a populated catalog carries, converted instead of fatal |
| `apps/settings` | `TitaniumOS/settings` | `72c56d2c` | Settings' own catalog entry: first-party AppStream metainfo |
| `apps/filemanager` | `TitaniumOS/filemanager` | `088d923a` | Files' own catalog entry: first-party AppStream metainfo |
| `apps/terminal` | `TitaniumOS/terminal` | `ef80bca7` | Terminal's own catalog entry: first-party AppStream metainfo |
| `apps/system-monitor` | `TitaniumOS/system-monitor` | `4d987c4d` | System Monitor's own catalog entry: first-party AppStream metainfo |
| `apps/disk-utility` | `TitaniumOS/disk-utility` | `8c23a62e` | Disk Utility's own catalog entry: first-party AppStream metainfo |
| `apps/clock` | `TitaniumOS/clock` | `c58df272` | Clock's own catalog entry: first-party AppStream metainfo |
| `apps/text-editor` | `TitaniumOS/text-editor` | `43956afa` | Text Editor's own catalog entry: first-party AppStream metainfo |
| `apps/video-player` | `TitaniumOS/video-player` | `a3325e57` | Video Player's own catalog entry: first-party AppStream metainfo |
| `apps/calendar` | `TitaniumOS/calendar` | `f7b749b6` | Calendar's own catalog entry: first-party AppStream metainfo |
| `apps/calculator` | `TitaniumOS/calculator` | `85b26ee6` | Calculator's own catalog entry: first-party AppStream metainfo |
| `apps/preview` | `TitaniumOS/preview` | `48e8f649` | Preview's own catalog entry: first-party AppStream metainfo |
| `services/computer-use` | `TitaniumOS/titanium-computer-use` | `8f8a7e58` | Adopt the Titanium identity |
| `installer` | `TitaniumOS/titanium-installer` | `3af8a969` | Show the shared Titanium wordmark; drop the repeated name from the headings |
| `assets/icons` | `TitaniumOS/icons` | `1a7c5518` | Adopt the Titanium identity |
| `assets/wallpapers` | `TitaniumOS/wallpapers` | `b34cffad` | Adopt the Titanium identity |
| `assets/plymouth` | `TitaniumOS/plymouth-theme` | `75967329` | Show the supplied static metallic logo; fix the missing boot wordmark |
| `distribution/packaging` | `TitaniumOS/packaging` | `13f2a005` | Store 0.1.2: the description conversion corrected, not fatal |
| `distribution/iso` | `TitaniumOS/titanium` (`iso/`) | `cd3cc5a1` | 0.2.1: the App Store startup-crash correction, and the record complete |
| `website` | `TitaniumOS/titanium` (`website/`) | `cd3cc5a1` | 0.2.1: the App Store startup-crash correction, and the record complete |
| `docs` | `TitaniumOS/titanium` (`docs/`) | `cd3cc5a1` | 0.2.1: the App Store startup-crash correction, and the record complete |

Also imported:
- `tools/` from `TitaniumOS/.github` (`ci/`, 0868d974) —
  the local build scripts the CI workflows call.
- `assets/branding/titanium-wordmark.png` and
  `assets/branding/titanium-os-release` from the `titanium-release`
  packaging tree (`TitaniumOS/packaging` 13f2a005) —
  the shared branding resources of the release package. The imported
  wordmark was the predecessor's placeholder — lettering reading
  "Titanium" — and has since been replaced by the official Tilanux
  master (`assets/branding/Tilanux_Logo.webp`, supplied by the
  project's owner) and its reproducible derivatives; the placeholder
  file itself is gone. `assets/branding/tilanux-os-release` remains,
  migrated, as the record copy of the release identity.

The upstream derivation of the imported sources themselves — the
modern Cutefish ecosystem, the licenses and the attribution each
component carries — is documented in `docs/UPSTREAM.md`.

## Shared system libraries

The system information code in `desktop/framework/system` derives from
Settings' About page. Process identification originates in the compositor
shell and System Monitor. The resource readers, including the NVIDIA
interface, originate in System Monitor. The source notices and upstream
licenses continue to apply to these files. The standalone About window
uses the installed icon theme for computer artwork.
