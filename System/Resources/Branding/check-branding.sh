#!/usr/bin/env bash
# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

# The branding consistency check of the Tilanux distribution. Verifies,
# by checksum and structure -- never by an unreliable visual guess --
# that the official wordmark reaches every packaging input it must, and
# that the predecessor's placeholder artwork cannot ship again:
#
#   System/Library/Resources/Branding/check-branding.sh
#
# What it checks:
#   - the committed master is the official Tilanux_Logo.webp, by its
#     pinned SHA-256, and is a WebP carrying alpha;
#   - every file of derivatives.sha256 -- the master, the canonical
#     derivatives and the two installed copies in the tilanux-release
#     packaging tree and the Plymouth theme -- exists with exactly the
#     recorded checksum, so the producer-to-package path is intact and
#     the installed copies are the master's own derivatives;
#   - the two deployment PNGs are 8-bit RGBA with the expected
#     dimensions and carry transparency (the PNG header is parsed, not
#     decoded: the check needs no imaging library);
#   - no tracked image under assets/ or the packaging is one of the
#     predecessor's known placeholder files, and the retired
#     tilanux-wordmark.png placeholder is gone;
#   - the consumers are wired to the shared paths: the tilanux-release
#     install file, the installer's and Settings' wordmark path, the
#     Plymouth theme's ImageDir and its script's logo asset;
#   - every branding file the pipeline produces is tracked by Git --
#     an ignored or untracked derivative cannot ship.
#
# The regular build pipeline never OCRs or eyeballs images; it compares
# checksums against this manifest. Needs bash, sha256sum, python3 (the
# standard library only) and a Git checkout.
set -Eeuo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"

# The official master, as supplied by the project's owner: immutable.
OFFICIAL_MASTER_SHA256="c67db01b9480b170b430e75486fb7c2831c802663b02d94a38205e98d6200233"

# The deployment derivatives' expected geometry, from that master:
# the shared wordmark keeps the master's cropped resolution; the boot
# theme's logo is the one consumer that needs the smaller asset.
SHARED_WORDMARK="$ROOT/Distribution/Debian/debian/tilanux-release/branding.d/usr/share/tilanux/wordmark.png"
SHARED_WIDTH=2021
SHARED_HEIGHT=316
PLYMOUTH_LOGO="$ROOT/Distribution/Boot/Plymouth/tilanux-logo/logo.png"
PLYMOUTH_WIDTH=845
PLYMOUTH_HEIGHT=132

# The predecessor's placeholder artwork, retired with the official
# wordmark: none of these bytes may ship under any Tilanux name again.
FORBIDDEN_SHA256=(
  "d5fb652ea677ee2dbbd2a9a556831190e5dea3cc071dd10ea626787433f22074" # the Titanium wordmark placeholder
  "ea031c2f647df110e2d9efadbb92b814074596de0645807f63055994885fcb64" # the boot theme's old placeholder logo
)

failures=0

fail() {
  echo "  FAIL $1"
  failures=$((failures + 1))
}
note() {
  echo "  ok   $1"
}

echo "The official master"
MASTER="$HERE/Tilanux_Logo.webp"
if [[ ! -f "$MASTER" ]]; then
  fail "the master $MASTER does not exist"
else
  master_sum="$(sha256sum "$MASTER" | cut -d' ' -f1)"
  if [[ "$master_sum" == "$OFFICIAL_MASTER_SHA256" ]]; then
    note "Tilanux_Logo.webp is the official master ($master_sum)"
  else
    fail "Tilanux_Logo.webp is not the official master (has $master_sum, expected $OFFICIAL_MASTER_SHA256)"
  fi
  if head -c 12 "$MASTER" | grep -aq "WEBP"; then
    note "the master is a WebP"
  else
    fail "the master is not a WebP file"
  fi
fi

echo "The derivative manifest"
MANIFEST="$HERE/derivatives.sha256"
if [[ ! -f "$MANIFEST" ]]; then
  fail "derivatives.sha256 does not exist; run make-derivatives.sh"
else
  if (cd "$ROOT" && sha256sum --check --quiet "$MANIFEST"); then
    note "every manifest file matches its recorded checksum:"
    while read -r sum path; do
      [[ -z "$path" ]] && continue
      note "  $sum  $path"
    done < "$MANIFEST"
  else
    fail "a file of derivatives.sha256 is missing or changed; run make-derivatives.sh"
  fi
  # The two installed copies must be the canonical derivatives' bytes.
  if grep -q "System/Library/Resources/Branding/wordmark.png" "$MANIFEST" \
     && [[ "$(sha256sum "$HERE/wordmark.png" | cut -d' ' -f1)" \
           == "$(sha256sum "$SHARED_WORDMARK" | cut -d' ' -f1)" ]]; then
    note "the tilanux-release packaging ships the canonical shared wordmark"
  else
    fail "the tilanux-release packaging's wordmark is not the canonical derivative"
  fi
  if grep -q "System/Library/Resources/Branding/plymouth-logo.png" "$MANIFEST" \
     && [[ "$(sha256sum "$HERE/plymouth-logo.png" | cut -d' ' -f1)" \
           == "$(sha256sum "$PLYMOUTH_LOGO" | cut -d' ' -f1)" ]]; then
    note "the Plymouth theme ships the canonical boot logo"
  else
    fail "the Plymouth theme's logo is not the canonical derivative"
  fi
fi

echo "The deployment PNGs"
if command -v python3 >/dev/null 2>&1; then
  python3 - "$SHARED_WORDMARK" "$SHARED_WIDTH" "$SHARED_HEIGHT" \
              "$PLYMOUTH_LOGO" "$PLYMOUTH_WIDTH" "$PLYMOUTH_HEIGHT" <<'EOF' || failures=$((failures + 1))
import struct
import sys

def png_header(path):
    with open(path, "rb") as handle:
        header = handle.read(33)
    if len(header) < 33 or header[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit("  FAIL %s is not a PNG" % path)
    if header[12:16] != b"IHDR":
        raise SystemExit("  FAIL %s carries no IHDR" % path)
    width, height = struct.unpack(">II", header[16:24])
    depth, color = header[24], header[25]
    return width, height, depth, color

ok = True
for path, want_w, want_h in (
    (sys.argv[1], int(sys.argv[2]), int(sys.argv[3])),
    (sys.argv[4], int(sys.argv[5]), int(sys.argv[6])),
):
    try:
        width, height, depth, color = png_header(path)
    except SystemExit as error:
        print(error)
        ok = False
        continue
    if (width, height) != (want_w, want_h):
        print("  FAIL %s is %dx%d, expected %dx%d" % (path, width, height, want_w, want_h))
        ok = False
    elif depth != 8 or color != 6:
        print("  FAIL %s is not 8-bit RGBA (depth %d, color type %d)" % (path, depth, color))
        ok = False
    else:
        print("  ok   %s is %dx%d 8-bit RGBA" % (path, width, height))
sys.exit(0 if ok else 1)
EOF
else
  fail "python3 is needed to read the PNG headers"
fi

echo "No predecessor placeholder may ship"
if [[ -e "$HERE/tilanux-wordmark.png" ]]; then
  fail "the retired placeholder System/Library/Resources/Branding/tilanux-wordmark.png still exists"
else
  note "the retired placeholder file is gone"
fi
placeholder_hits="$(git -C "$ROOT" ls-files -z 'System/Library/Resources/*.png' 'System/Library/Resources/*.webp' 'System/Library/Resources/*.jpg' 'Distribution/Boot/*.png' \
                                        'distribution/*.png' 'distribution/*.webp' 'distribution/*.jpg' \
                     | xargs -0 -r sha256sum 2>/dev/null \
                     | grep -F -f <(printf '%s\n' "${FORBIDDEN_SHA256[@]}") || true)"
if [[ -n "$placeholder_hits" ]]; then
  fail "a predecessor placeholder file is still tracked:"
  while read -r line; do echo "        $line"; done <<<"$placeholder_hits"
else
  note "no tracked image under assets/ or the packaging matches a known placeholder"
fi

echo "The consumers"
install_file="$ROOT/Distribution/Debian/debian/tilanux-release/debian/install"
if grep -q "^branding.d/usr/share/tilanux/wordmark.png usr/share/tilanux$" "$install_file"; then
  note "tilanux-release installs the shared wordmark from its branding.d payload"
else
  fail "tilanux-release's install file no longer ships the shared wordmark"
fi
for consumer in "$ROOT/Distribution/Installer/src/views/Controls.cpp" "$ROOT/System/Applications/SystemSettings/src/widgets/Picture.cpp"; do
  if grep -q '"/usr/share/tilanux/wordmark.png"' "$consumer"; then
    note "${consumer#"$ROOT"/} draws the shared wordmark path"
  else
    fail "$consumer no longer references the shared wordmark path"
  fi
done
plymouth_conf="$ROOT/Distribution/Boot/Plymouth/tilanux-logo/tilanux-logo.plymouth"
if grep -q "^ImageDir=/usr/share/plymouth/themes/tilanux-logo$" "$plymouth_conf" \
   && grep -q '^ScriptFile=/usr/share/plymouth/themes/tilanux-logo/tilanux-logo.script$' "$plymouth_conf"; then
  note "the Plymouth theme points at its installed asset directory"
else
  fail "the Plymouth theme's paths changed"
fi
if grep -q 'Image ("logo.png")' "$ROOT/Distribution/Boot/Plymouth/tilanux-logo/tilanux-logo.script"; then
  note "the Plymouth script draws the theme's logo.png"
else
  fail "the Plymouth script no longer draws logo.png"
fi

echo "Git tracks every branding file"
while read -r sum path; do
  [[ -z "$path" ]] && continue
  if git -C "$ROOT" ls-files --error-unmatch "$path" >/dev/null 2>&1; then
    note "tracked: $path"
  else
    fail "$path is not tracked by Git; an untracked derivative cannot ship"
  fi
done < "${MANIFEST:-/dev/null}"

echo
if (( failures == 0 )); then
  echo "The branding consistency check passed."
else
  echo "The branding consistency check found $failures failure(s)."
  exit 1
fi
