#!/usr/bin/env bash
# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Example tests of the component manifest's directory lists: a project
# built from one directory and one built from several, in a disposable Git
# repository that carries copies of the real packaging scripts.
#
#   Distribution/Debian/tests/manifest-directories.sh
#
# Needs bash, git, tar and dpkg-dev (dpkg-parsechangelog). Prints one line
# per case and exits 1 when any case fails.
set -Eeuo pipefail
PACKAGING_SOURCE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failures=0
check() {
  local name="$1"
  shift
  if "$@"; then
    echo "ok   $name"
  else
    echo "FAIL $name"
    failures=$((failures + 1))
  fi
}
equal() {
  [[ "$1" == "$2" ]] || { printf '  expected: %q\n  actual:   %q\n' "$2" "$1" >&2; return 1; }
}
# ---------------------------------------------------------------- fixture
repo="$work/repo"
packaging="$repo/Distribution/Debian"
mkdir -p "$packaging/debian"
for file in libversion.sh preflight.sh build.sh toolchain.sh build-env.txt historical-packages; do
  cp "$PACKAGING_SOURCE/debian/$file" "$packaging/debian/$file"
done
cat > "$packaging/versions" <<'EOF'
# project      version   source directories
fixture-single 1.0       Comp/Single
fixture-multi  1.0       Comp/Root,Comp/Extra
EOF
package() {
  local project="$1" rules="$2"
  local dir="$packaging/debian/$project/debian"
  mkdir -p "$dir/source"
  printf 'Source: %s\nMaintainer: Fixture <fixture@example.invalid>\n\nPackage: %s\nArchitecture: all\nDescription: fixture\n' \
    "$project" "$project" > "$dir/control"
  printf '%s (1.0-1) unstable; urgency=medium\n\n  * Fixture.\n\n -- Fixture <fixture@example.invalid>  Thu, 01 Jan 2026 00:00:00 +0000\n' \
    "$project" > "$dir/changelog"
  printf '#!/usr/bin/make -f\n%%:\n\t%s\n' "$rules" > "$dir/rules"
  echo "3.0 (quilt)" > "$dir/source/format"
}
package fixture-single 'dh $@'
package fixture-multi 'dh $@ --sourcedirectory=Comp/Root'
mkdir -p "$repo/Comp/Single" "$repo/Comp/Root" "$repo/Comp/Extra" "$repo/Comp/Other" "$repo/Comp/Rooted"
echo 'project(single)' > "$repo/Comp/Single/CMakeLists.txt"
echo 'int a;' > "$repo/Comp/Single/a.cpp"
echo 'Single' > "$repo/Comp/Single/README.md"
echo 'project(multi)' > "$repo/Comp/Root/CMakeLists.txt"
echo 'int b;' > "$repo/Comp/Extra/b.cpp"
echo 'int c;' > "$repo/Comp/Other/c.cpp"
echo 'int d;' > "$repo/Comp/Rooted/d.cpp"
commit() {
  local date="$1" message="$2"
  git -C "$repo" add -A
  GIT_AUTHOR_DATE="$date" GIT_COMMITTER_DATE="$date" \
    git -C "$repo" -c user.name=Fixture -c user.email=fixture@example.invalid commit -q -m "$message"
}
git -C "$repo" init -q
commit "2026-01-01T00:00:00Z" "Fixture"
# shellcheck source=../debian/libversion.sh
source "$packaging/debian/libversion.sh"
LV_PACKAGING="$packaging"
LV_MONOREPO="$repo"
# The documented source hash, spelled out: sorted repository-relative
# paths of the tracked build inputs, each followed by its content hash.
expected_hash() {
  local file
  for file in "$@"; do
    printf '%s\n%s\n' "$file" "$(sha256sum "$repo/$file" | cut -d' ' -f1)"
  done | sha256sum | cut -d' ' -f1
}
# ---------------------------------------------------------------- cases
check "a single directory is its own CMake root" \
  equal "$(lv_source_dirs fixture-single)|$(lv_source_dir fixture-single)|$(lv_tree_root fixture-single)" \
        "Comp/Single|Comp/Single|"
check "several directories list in manifest order, the first the CMake root" \
  equal "$(lv_source_dirs fixture-multi | paste -sd,)|$(lv_source_dir fixture-multi)|$(lv_tree_root fixture-multi)" \
        "Comp/Root,Comp/Extra|Comp/Root|Comp/Root"
check "the single-directory hash covers its tracked build inputs only" \
  equal "$(lv_source_hash fixture-single)" "$(expected_hash Comp/Single/CMakeLists.txt Comp/Single/a.cpp)"
check "the multi-directory hash covers every listed directory" \
  equal "$(lv_source_hash fixture-multi)" "$(expected_hash Comp/Extra/b.cpp Comp/Root/CMakeLists.txt)"
single_before="$(lv_source_hash fixture-single)"
multi_before="$(lv_source_hash fixture-multi)"
echo 'int b2;' >> "$repo/Comp/Extra/b.cpp"
echo 'int c2;' >> "$repo/Comp/Other/c.cpp"
commit "2026-02-01T00:00:00Z" "Change the extra directory"
check "a change in a later directory changes the multi-directory hash" \
  test "$(lv_source_hash fixture-multi)" != "$multi_before"
check "a change outside a project's directories leaves its hash" \
  equal "$(lv_source_hash fixture-single)" "$single_before"
check "a change in a later directory moves the multi-directory stamp" \
  equal "$(lv_source_stamp fixture-multi)|$(lv_source_stamp fixture-single)" "20260201000000|20260101000000"
echo 'More' >> "$repo/Comp/Single/README.md"
commit "2026-03-01T00:00:00Z" "Document"
check "documentation leaves the single-directory hash and stamp" \
  equal "$(lv_source_hash fixture-single)|$(lv_source_stamp fixture-single)" "$single_before|20260101000000"
lv_source_archive fixture-single "s-1.0/" "$work/single.tar"
check "a single-directory archive carries the directory's contents at the top" \
  equal "$(tar -tf "$work/single.tar" | grep -v '/$' | LC_ALL=C sort | paste -sd' ')" \
        "s-1.0/CMakeLists.txt s-1.0/README.md s-1.0/a.cpp"
lv_source_archive fixture-multi "m-1.0/" "$work/multi.tar"
check "a multi-directory archive keeps repository-relative paths of the listed directories only" \
  equal "$(tar -tf "$work/multi.tar" | grep -v '/$' | LC_ALL=C sort | paste -sd' ')" \
        "m-1.0/Comp/Extra/b.cpp m-1.0/Comp/Root/CMakeLists.txt"
check "a changed path selects the project whose later directory holds it" \
  equal "$(printf 'Comp/Extra/b.cpp\n' | lv_changed_projects | paste -sd' ')" "fixture-multi"
check "changed paths select each owning project once, in manifest order" \
  equal "$(printf 'Comp/Root/x\nComp/Other/c.cpp\nComp/Single/a.cpp\nComp/Extra/y\n' | lv_changed_projects | paste -sd' ')" \
        "fixture-single fixture-multi"
check "a directory matches whole path components only" \
  equal "$(printf 'Comp/Rooted/d.cpp\nComp/Single\n' | lv_changed_projects | paste -sd' ')" ""
preflight() {
  "$packaging/debian/preflight.sh" > "$work/preflight.log" 2>&1
}
preflight_fails_with() {
  local message="$1"
  if preflight; then
    echo "  the preflight passed" >&2
    return 1
  fi
  grep -qF -- "$message" "$work/preflight.log" || { cat "$work/preflight.log" >&2; return 1; }
}
check "the preflight accepts single- and multi-directory entries" preflight
manifest="$(cat "$packaging/versions")"
with_multi_entry() {
  sed -i "s|^fixture-multi .*|fixture-multi  1.0       $1|" "$packaging/versions"
}
with_multi_entry "Comp/Root,Comp/Missing"
check "the preflight rejects a missing later directory" \
  preflight_fails_with "source directory Comp/Missing does not exist"
printf '%s\n' "$manifest" > "$packaging/versions"
with_multi_entry "Comp/Root,Comp/Extra,Comp/Extra"
check "the preflight rejects a directory listed twice" \
  preflight_fails_with "lists a source directory twice"
printf '%s\n' "$manifest" > "$packaging/versions"
with_multi_entry "Comp,Comp/Extra"
check "the preflight rejects nested directories" \
  preflight_fails_with "Comp/Extra lies inside Comp"
printf '%s\n' "$manifest" > "$packaging/versions"
printf '#!/usr/bin/make -f\n%%:\n\tdh $@\n' > "$packaging/debian/fixture-multi/debian/rules"
check "the preflight requires debian/rules to name the CMake root of several directories" \
  preflight_fails_with "does not name Comp/Root as --sourcedirectory"
echo
if (( failures > 0 )); then
  echo "$failures case(s) failed."
  exit 1
fi
echo "Every case passed."
