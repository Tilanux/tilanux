# Pinned external sources

Tilanux compiles three external codebases the Debian archive does not
package for this stack. None of them is committed to this repository:
each is fetched reproducibly by its pinning script, verified, and built
by the packaging pipeline. Their working copies are ignored by Git.

| Source | Pin | Fetched by | Used by |
|---|---|---|---|
| Skia | git revision `ea1e651d7a105f5ca327dfd65d28957957279e2e` (chrome/m156) | `System/Library/Frameworks/TilanuxUI/scripts/fetch-skia.sh` | `titanium-toolkit` (the UI toolkit's renderer) |
| PDFium | git revision pinned in the framework's fetch script | `System/Library/Frameworks/SystemServices/scripts/fetch-pdfium.sh` | `titanium-framework` (PDF rendering) |
| libghostty-vt | release tarball 1.0.1, SHA-256-checked, minisign-verified; built with a pinned, checksum-verified Zig | `Distribution/Debian/debian/titanium-ghostty-vt/upstream` | `titanium-terminal` (the terminal emulator core) |

Each retains its own license and copyright; the pins and the verification
steps are part of every package's build fingerprint, so a changed pin
rebuilds exactly what depends on it. The third-party provenance and the
licensing obligations are documented in `docs/UPSTREAM.md` and
`docs/LICENSING.md`.
