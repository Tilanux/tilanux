# Pinned external sources

Tilanux builds four external codebases the Debian archive does not
package for this stack. None of them is committed to this repository:
each is fetched reproducibly by its pinning script, verified, and built
by the packaging pipeline. Their working copies are ignored by Git.

| Source | Pin | Fetched by | Used by |
|---|---|---|---|
| Skia | git revision `ea1e651d7a105f5ca327dfd65d28957957279e2e` (chrome/m156) | `System/Frameworks/TilanuxUI/scripts/fetch-skia.sh` | `titanium-toolkit` (the UI toolkit's renderer) |
| PDFium | git revision pinned in the framework's fetch script | `System/Frameworks/SystemServices/scripts/fetch-pdfium.sh` | `titanium-framework` (PDF rendering) |
| libghostty-vt | release tarball 1.0.1, SHA-256-checked, minisign-verified; built with a pinned, checksum-verified Zig | `Distribution/Debian/debian/titanium-ghostty-vt/upstream` | `titanium-terminal` (the terminal emulator core) |
| grub-btrfs | release tarball v4.14 (tag commit `2fcfbe967637166b88dadd49c834807243a941bf`), SHA-256 `4fe2f8a49b39e3e561fc51bbc5a0f81a7222c1e9ef8672e014e0ba3bedad20c6`; upstream publishes no signatures, so the checksum is the check | `Distribution/Debian/debian/grub-btrfs/upstream` | the `grub-btrfs` package, unmodified (GPL-3.0-only), that `tilanux-recovery` depends on for the GRUB snapshot menu |

Each retains its own license and copyright; the pins and the verification
steps are part of every package's build fingerprint, so a changed pin
rebuilds exactly what depends on it. The third-party provenance and the
licensing obligations are documented in `docs/UPSTREAM.md` and
`docs/LICENSING.md`.
