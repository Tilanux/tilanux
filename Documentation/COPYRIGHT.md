# Copyright

## Who owns what

- **The inherited desktop** — the Cutefish-derived components — remains
  the copyright of its authors (Reion Wong and the Cutefish
  contributors, the Chromium authors, Apple, and the other named
  holders of derived pieces), under each file's original license.
  Tilanux neither claims nor rebrands that ownership.
- **Asaad Khan <developer.asaad@gmail.com>** holds the copyright of the
  independently copyrightable original contributions: the shared PackageKit client of the framework, the motion wallpaper engine, the GRUB boot
  theme, the services' and applications' integration files (D-Bus
  services, systemd units, session definitions, AppStream metadata),
  the whole packaging and distribution assembly (the build pipeline,
  the signed archive, the release identity, the ISO, the metapackages),
  the branding, and the modifications and extensions carried into the
  inherited files by this project's work (the Silver design system, the
  boot experience, the identity migration
  itself).
- **Third-party material** — Skia, PDFium, libghostty-vt, grub-btrfs, the WhiteSur
  icon theme, the Wikimedia Commons wallpapers and the Unsplash account
  pictures, the Debian
  distribution underneath — belongs to its respective owners under its
  respective licenses.

## A note on the record

The development history of this project's predecessor recorded some of
the original work under imported author identities — commit metadata
and file headers attributing original files to upstream authors. That
metadata is wrong about authorship, and this project does not rely on
it: the provenance of every file class was determined from the import
boundaries of the source repositories (what the upstream trees actually
contained) and is documented here and in `debian/copyright` per
package. Git commit metadata alone is not an authoritative record of
authorship.

## Where the notices live

- Original Tilanux files carry the project notice. Inherited source
  retains its SPDX identifiers or upstream license notice. Modification
  notices identify the Tilanux contributions to inherited files.
- The component license and package record cover inherited files without
  individual notices and formats that cannot carry comments.
- Every package's `Distribution/Debian/debian/<project>/debian/copyright`
  states the file-level provenance and licenses of what it ships.
- The license texts are in `LICENSES/`.
