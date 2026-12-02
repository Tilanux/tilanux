# Tilanux branding

The official Tilanux metallic wordmark — `Tilanux_Logo.webp`, roughly
2048 × 333 with transparency — is the immutable master of every wordmark
the system presents. **It is supplied by the project's owner and is not
in this repository yet; until it is, the branding this tree carries is
the inherited placeholder of the predecessor distribution and must not
ship in a release.** The missing master is a release blocker, recorded
in `progress.md`.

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

`make-derivatives.sh INPUT.webp` regenerates, from the master:

- `wordmark.png` — the shared system wordmark: transparent padding
  cropped, then downscaled once with an area-average (BOX) filter to
  845 px wide — the largest size the wordmark is ever drawn at — and
  encoded as a lossless PNG. This is the payload the release package
  installs to `/usr/share/tilanux/wordmark.png`.
- `plymouth-logo.png` — the boot screen's copy of the same asset, at
  the same size, for the `tilanux-logo` Plymouth theme.

The script needs Pillow (`python3-pil`) and refuses to run without the
real master; it is the only way these files are made.
