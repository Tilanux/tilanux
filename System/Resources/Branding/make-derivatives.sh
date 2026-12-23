#!/usr/bin/env bash
# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

# Regenerates the deployment wordmark derivatives from the official
# master. The master is immutable: this script only crops transparent
# padding and, for the one consumer that needs a smaller asset,
# downscales with an area-average (BOX) filter, once, encoding both
# derivatives as lossless PNGs.
#
#   make-derivatives.sh                       # use the committed master
#   make-derivatives.sh Tilanux_Logo.webp     # a re-supplied master: it
#                                             # must be byte-identical
#
# Writes, next to itself, the canonical derivatives wordmark.png (the
# shared system wordmark) and plymouth-logo.png (the 845-px wordmark the
# boot theme and the website draw), installs them into the trees that
# actually ship them — the tilanux-release packaging's branding.d
# payload, the Plymouth theme directory and the website's assets — and
# records every produced file's SHA-256 in derivatives.sha256, the
# manifest the branding consistency check verifies. Repeated runs on
# the same master produce identical bytes.
set -Eeuo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
MASTER="$HERE/Tilanux_Logo.webp"

if (( $# == 1 )); then
  # The committed master is the only permitted source. A re-supplied
  # copy must be byte-identical; an unrelated image is refused.
  [[ -f "$1" ]] || { echo "Error: $1 does not exist" >&2; exit 1; }
  if [[ -f "$MASTER" ]] && ! cmp -s "$1" "$MASTER"; then
    echo "Error: $1 is not the committed master $MASTER." >&2
    echo "The official wordmark is immutable; refusing to derive from" >&2
    echo "an unrelated image." >&2
    exit 1
  fi
  MASTER="$(readlink -f "$1")"
elif (( $# > 1 )); then
  echo "Usage: $0 [Tilanux_Logo.webp]" >&2
  exit 2
fi

[[ -f "$MASTER" ]] || {
  echo "Error: the committed master $HERE/Tilanux_Logo.webp does not exist." >&2
  exit 1
}

command -v python3 >/dev/null
python3 -c "import PIL" 2>/dev/null \
  || { echo "Error: make-derivatives.sh needs python3-pil" >&2; exit 1; }

# Where the derivatives are shipped from.
RELEASE_WORDMARK="$ROOT/Distribution/Debian/debian/tilanux-release/branding.d/usr/share/tilanux/wordmark.png"
PLYMOUTH_LOGO="$ROOT/Distribution/Boot/Plymouth/tilanux-logo/logo.png"
WEBSITE_WORDMARK="$ROOT/Website/assets/wordmark.png"
WEBSITE_HERO="$ROOT/Website/assets/wordmark-hero.png"

python3 - "$MASTER" "$HERE" "$ROOT" "$RELEASE_WORDMARK" "$PLYMOUTH_LOGO" "$WEBSITE_WORDMARK" "$WEBSITE_HERO" <<'EOF'
import hashlib
import os
import shutil
import sys

from PIL import Image

master_path, here, root, release_wordmark, plymouth_logo, website_wordmark, website_hero = sys.argv[1:8]

with open(master_path, "rb") as handle:
    master_bytes = handle.read()
print("master %s" % master_path)
print("  sha256 %s" % hashlib.sha256(master_bytes).hexdigest())

image = Image.open(master_path)
if image.format != "WEBP":
    sys.exit("Error: the master is not a WebP image")
if "A" not in image.getbands():
    sys.exit("Error: the master carries no alpha channel")
icc_profile = image.info.get("icc_profile")
image = image.convert("RGBA")

# Transparent padding cropped: the wordmark's own bounding box. An
# entirely (or almost) transparent image is refused, not packaged.
alpha = image.getchannel("A")
bbox = alpha.getbbox()
if not bbox:
    sys.exit("Error: the master is fully transparent")
image = image.crop(bbox)
print("  content %dx%d after the crop" % (image.width, image.height))

# A wordmark, not an unrelated image that happens to be a WebP with
# alpha: wide lettering, at a real resolution.
aspect = image.width / image.height
if image.width < 200 or image.height < 40 or not 2.0 <= aspect <= 15.0:
    sys.exit("Error: the master's content (%dx%d, aspect %.2f) is not a"
             " wordmark; refusing to derive branding from it"
             % (image.width, image.height, aspect))

# The shared system wordmark keeps the master's own resolution: the
# consumers draw it small (the installer at 240 logical px, Settings at
# 200), so the full crop covers every HiDPI factor with no resampling
# at all — the file is not reduced to a low-resolution image.
shared = image

# The Plymouth theme draws its logo at about 22% of the 1920x1080
# design's width, scaled by the tighter of the display's two normalized
# factors: 844 px on a 4K framebuffer, the largest it is ever drawn
# at. 845 px is therefore the one consumer that genuinely needs the
# smaller derivative — and the right size for the website's header,
# which shows the wordmark a few dozen pixels tall.
PLYMOUTH_WIDTH = 845
plymouth = image
if image.width > PLYMOUTH_WIDTH:
    target_height = round(image.height * PLYMOUTH_WIDTH / image.width)
    plymouth = image.resize((PLYMOUTH_WIDTH, target_height), Image.BOX)

def save(path, img):
    kwargs = {"format": "PNG", "optimize": True}
    if icc_profile:
        kwargs["icc_profile"] = icc_profile
    img.save(path, **kwargs)

def install(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copyfile(src, dst)

# The canonical derivatives, then the identical bytes into the trees
# that ship them.
save(os.path.join(here, "wordmark.png"), shared)
save(os.path.join(here, "plymouth-logo.png"), plymouth)
install(os.path.join(here, "wordmark.png"), release_wordmark)
install(os.path.join(here, "plymouth-logo.png"), plymouth_logo)
install(os.path.join(here, "plymouth-logo.png"), website_wordmark)
# The website's front door draws the wordmark large; it takes the
# full-resolution derivative.
install(os.path.join(here, "wordmark.png"), website_hero)

# The manifest the branding consistency check verifies: every official
# branding file, by SHA-256, as paths from the repository root.
files = [
    os.path.relpath(master_path, root),
    "System/Library/Resources/Branding/wordmark.png",
    "System/Library/Resources/Branding/plymouth-logo.png",
    os.path.relpath(release_wordmark, root),
    os.path.relpath(plymouth_logo, root),
    os.path.relpath(website_wordmark, root),
    os.path.relpath(website_hero, root),
]
lines = []
for name in files:
    with open(os.path.join(root, name), "rb") as handle:
        digest = hashlib.sha256(handle.read()).hexdigest()
    lines.append("%s  %s" % (digest, name))
with open(os.path.join(here, "derivatives.sha256"), "w") as handle:
    handle.write("\n".join(sorted(lines)) + "\n")

print("  wordmark.png %dx%d — the shared system wordmark" % (shared.width, shared.height))
print("  plymouth-logo.png %dx%d — the boot theme's logo" % (plymouth.width, plymouth.height))
EOF

echo "Wrote the derivatives and installed them into the tilanux-release"
echo "packaging, the Plymouth theme and the website's assets;"
echo "derivatives.sha256 records them."
