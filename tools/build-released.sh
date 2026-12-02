#!/usr/bin/env bash
# Builds and installs packages the packaging builds from pinned upstream
# release tarballs, such as titanium-ghostty-vt, with the same scripts the
# package builds use, from this checkout's own packaging tree. Tests of
# those packages are left to the package builds.
#
# Usage: build-released.sh <package>...
set -Eeuo pipefail

(( $# >= 1 )) || { echo "Usage: $0 <package>..." >&2; exit 2; }

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PACKAGING="$ROOT/distribution/packaging"

export DEBIAN_FRONTEND=noninteractive
apt-get install -y -q --no-install-recommends build-essential devscripts equivs minisign xz-utils
git config --global --add safe.directory "*"

for package in "$@"; do
  # Zig is not packaged in Debian; the package pins the release it builds with.
  if [[ -x "$PACKAGING/debian/$package/fetch-zig.sh" ]]; then
    PATH="$("$PACKAGING/debian/$package/fetch-zig.sh" /opt):$PATH"
  fi
done

LV_PACKAGING="$PACKAGING" \
  DEB_BUILD_OPTIONS=nocheck "$PACKAGING/debian/build.sh" --install "$@"
