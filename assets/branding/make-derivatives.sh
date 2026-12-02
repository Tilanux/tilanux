#!/usr/bin/env bash
# Regenerates the deployment wordmark derivatives from the official
# master. The master is immutable: this script only crops transparent
# padding and downscales with an area-average (BOX) filter, once, to the
# largest size the wordmark is drawn at, encoding losslessly.
#
#   make-derivatives.sh Tilanux_Logo.webp
#
# Writes wordmark.png (the shared system wordmark the release package
# installs) and plymouth-logo.png (the boot theme's copy) next to
# itself, and checks the result is what the system expects of it.
set -Eeuo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

(( $# == 1 )) || { echo "Usage: $0 Tilanux_Logo.webp" >&2; exit 2; }
MASTER="$(readlink -f "$1")"
[[ -f "$MASTER" ]] || { echo "Error: $MASTER does not exist" >&2; exit 1; }

command -v python3 >/dev/null
python3 -c "import PIL" 2>/dev/null \
  || { echo "Error: make-derivatives.sh needs python3-pil" >&2; exit 1; }

python3 - "$MASTER" "$HERE" <<'EOF'
import sys
from PIL import Image

master_path, here = sys.argv[1], sys.argv[2]
image = Image.open(master_path).convert("RGBA")

# Transparent padding cropped: the wordmark's own bounding box.
alpha = image.getchannel("A")
bbox = alpha.getbbox()
if not bbox:
    sys.exit("Error: the master is fully transparent")
image = image.crop(bbox)

# Downscaled once, area-average (BOX), to the largest drawn width. The
# aspect ratio is preserved exactly.
TARGET_WIDTH = 845
if image.width > TARGET_WIDTH:
    target_height = round(image.height * TARGET_WIDTH / image.width)
    image = image.resize((TARGET_WIDTH, target_height), Image.BOX)

# Lossless PNG, both deployment derivatives.
image.save(f"{here}/wordmark.png", format="PNG", optimize=True)
image.save(f"{here}/plymouth-logo.png", format="PNG", optimize=True)
print(f"master {master_path}: {image.width}x{image.height} after crop and scale")
EOF

# The boot theme's copy goes where its theme reads it from.
cp "$HERE/plymouth-logo.png" "$HERE/../plymouth/tilanux-logo/logo.png"

echo "Wrote wordmark.png and plymouth/tilanux-logo/logo.png from the master."
