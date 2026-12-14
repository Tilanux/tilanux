#!/usr/bin/env bash
# Fetches the pinned PDFium revision into third_party/pdfium, with only the
# folders the library is built from, and the few files of Chromium's build
# and of dragonbox and fast_float it includes into third_party/pdfium-deps.
# FreeType, lcms2, libjpeg, zlib, ICU, OpenJPEG and Abseil come from the
# system.
set -Eeuo pipefail

PDFIUM_URL=https://pdfium.googlesource.com/pdfium
PDFIUM_BRANCH=chromium/8158
PDFIUM_REVISION=99da130a26ad610843d041a509efd8ea68cc05b7
# The revisions PDFium's DEPS names at PDFIUM_REVISION.
CHROMIUM_GIT=https://chromium.googlesource.com
BUILD_REVISION=0c62137b8623a3fab2c6aa5d7c94f719b3aa31f6
DRAGONBOX_REVISION=beeeef91cf6fef89a4d4ba5e95d47ca64ccb3a44
FAST_FLOAT_REVISION=42f254836ee416ffcf2f4e6576260003ac33d48c

mkdir -p "$(dirname "$0")/../third_party"
cd "$(dirname "$0")/../third_party"

if [[ ! -d pdfium/.git ]]; then
  git clone --quiet --filter=blob:none --no-checkout --depth 1 --branch "$PDFIUM_BRANCH" "$PDFIUM_URL" pdfium
fi
(
  cd pdfium
  if [[ "$(git rev-parse --verify --quiet HEAD)" != "$PDFIUM_REVISION" ]]; then
    git fetch --quiet --filter=blob:none --depth 1 origin "$PDFIUM_REVISION"
  fi
  git sparse-checkout set --cone constants core fpdfsdk fxjs public \
      third_party/agg23 third_party/bigint third_party/freetype
  git checkout --quiet --detach "$PDFIUM_REVISION"
)

# An HTTP answer, retried: the gitiles endpoints answer a transient
# 503 often enough that a build must not die on the first one. Each
# attempt lands in a file of its own, so a half-delivered answer can
# never mix into a retried one; bounded attempts with growing waits, and
# a failure that survives them is a real failure.
gitiles() {
  local attempt out
  out="$(mktemp)"
  for attempt in 1 2 3 4 5; do
    if curl --fail --silent --show-error --output "$out" "$1"; then
      cat "$out"
      rm -f "$out"
      return 0
    fi
    echo "  fetch of $1 failed (attempt $attempt of 5); waiting $((attempt * 10))s" >&2
    sleep $((attempt * 10))
  done
  rm -f "$out"
  echo "  fetch of $1 still failing after 5 attempts." >&2
  return 1
}

# A file of a gitiles repository at a revision.
fetch_file() {
  mkdir -p "$(dirname "$3")"
  gitiles "$CHROMIUM_GIT/$1/+/$2/$4?format=TEXT" | base64 -d > "$3"
}

# A folder of a GitHub repository at a revision, from its source archive.
# Chromium's external/github.com mirrors carry the same commits, but their
# gitiles archive endpoint rate-limits CI runners; GitHub's codeload does
# not. The archive's top directory is <repository>-<revision>.
github_folder() {
  mkdir -p "$3"
  gitiles "https://codeload.github.com/$1/tar.gz/$2" \
    | tar xzf - -C "$3" --strip-components=2 --wildcards "*-$2/$4/*"
}

deps=pdfium-deps
stamp="$deps/.revision"
if [[ "$(cat "$stamp" 2>/dev/null)" != "$PDFIUM_REVISION" ]]; then
  rm -rf "$deps"
  for file in build_config.h buildflag.h; do
    fetch_file chromium/src/build "$BUILD_REVISION" "$deps/build/$file" "$file"
  done
  github_folder jk-jeon/dragonbox "$DRAGONBOX_REVISION" "$deps/dragonbox/include" include
  github_folder fastfloat/fast_float "$FAST_FLOAT_REVISION" "$deps/fast_float/include" include
  echo "$PDFIUM_REVISION" > "$stamp"
fi
