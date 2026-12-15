#!/usr/bin/env bash
# Fetches the pinned Skia revision into third_party/skia, and the GN binary
# its build uses. FreeType, HarfBuzz, ICU and the image codecs come from the
# system, so none of Skia's own third-party checkouts are needed.
set -Eeuo pipefail

# Before any cd: this script moves into the checkout it builds, and a
# relative dirname would point into it.
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

SKIA_URL=https://skia.googlesource.com/skia
SKIA_BRANCH=chrome/m156
SKIA_REVISION=ea1e651d7a105f5ca327dfd65d28957957279e2e

mkdir -p "$(dirname "$0")/../third_party"
cd "$(dirname "$0")/../third_party"

if [[ ! -d skia/.git ]]; then
  git clone --quiet --filter=blob:none --no-checkout --depth 1 --branch "$SKIA_BRANCH" "$SKIA_URL" skia
fi
cd skia
if [[ "$(git rev-parse --verify --quiet HEAD)" != "$SKIA_REVISION" ]]; then
  git fetch --quiet --filter=blob:none --depth 1 origin "$SKIA_REVISION"
fi
git sparse-checkout set --cone bin build_overrides experimental/ffmpeg gn include modules src \
    third_party
git checkout --quiet --detach "$SKIA_REVISION"

# The consumer-layout patch, its whole story in its header: applied
# idempotently, because a restored cache already carries it -- the reverse
# check succeeds exactly when the patch is in place, and a checkout that
# fits neither direction fails loudly instead of silently.
PATCH="$SCRIPT_DIR/skia-consumer-layout.patch"
if ! git apply -R --check "$PATCH" 2>/dev/null; then
  git apply "$PATCH"
fi

[[ -x bin/gn ]] || python3 bin/fetch-gn
