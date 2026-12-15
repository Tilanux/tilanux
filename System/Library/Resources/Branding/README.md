# Tilanux branding

The official Tilanux metallic wordmark — `Tilanux_Logo.webp`, a
2048 × 333 WebP with transparency (content bounds 2021 × 316) — is the
immutable master of every wordmark the system presents. It is supplied
by the project's owner, committed here as supplied, and never redrawn,
regenerated or approximated.

## The master's rules

- The supplied asset is used as supplied: its typography, shape,
  spacing, material treatment and metallic appearance are never
  redrawn, regenerated or approximated.
- Only technically necessary deployment derivatives are generated, by
  `make-derivatives.sh` below, reproducibly from the master.
- The shared system wordmark ships at `/usr/share/tilanux/wordmark.png`
  (packaged by `tilanux-release`) and is the one OS mark every program
  presents — the installer and Settings draw it from there; no program
  embeds its own copy.
- Environments that cannot display the wide wordmark properly use the
  restrained text identity (`Tilanux`) — the `tilanux-text` Plymouth
  theme — never invented artwork.

## The derivatives

`make-derivatives.sh` regenerates, from the committed master (a
re-supplied copy must be byte-identical to it; an unrelated image is
refused):

- `wordmark.png` — the shared system wordmark: transparent padding
  cropped, no resampling — the master's own 2021 × 316 resolution,
  encoded as a lossless PNG with the master's ICC profile. The
  consumers draw it small (the installer at 240 logical px, Settings at
  200), so this covers every HiDPI factor without ever reducing the
  system's mark to a low-resolution image. It is installed into the
  `tilanux-release` packaging tree
  (`debian/tilanux-release/branding.d/usr/share/tilanux/wordmark.png`),
  which is the file the package actually ships.
- `plymouth-logo.png` — the boot screen's logo: the same crop
  downscaled once with an area-average (BOX) filter to 845 px wide
  (845 × 132), the largest size the boot theme ever draws it at (22%
  of the 1920 × 1080 design width at a 4K framebuffer). It is installed
  as `Distribution/Boot/Plymouth/tilanux-logo/logo.png`, the asset the
  `plymouth-theme` package ships.

`derivatives.sha256` records the SHA-256 of the master and of every
generated file, as repository-root paths; `check-branding.sh` verifies
the whole producer-to-package chain against it and refuses the
predecessor's placeholder artwork. The script needs Pillow
(`python3-pil`) and is the only way these files are made; repeated runs
on the same master produce identical bytes.
