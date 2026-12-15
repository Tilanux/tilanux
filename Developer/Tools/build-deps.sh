#!/usr/bin/env bash
# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

# Prints the Debian build dependencies of the named components, taken from
# their packaging control files -- the same source of truth the package
# builds use -- minus the first-party packages the component build compiles
# itself and the common set Developer/Tools/install-packages.sh already carries.
#
#   Developer/Tools/build-deps.sh <component>...
#   Developer/Tools/build-deps.sh --tests <component>...
#
# --tests adds each component's test dependencies (the executables and
# plugins its enabled test suite runs, listed in its packaging's
# test-dependencies file) -- what the component CI installs so a test
# suite never fails for a missing runtime the package build itself never
# needed.
set -Eeuo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PACKAGING="$ROOT/Distribution/Debian"

TESTS=false
if [[ "${1:-}" == --tests ]]; then
  TESTS=true
  shift
fi
(( $# >= 1 )) || { echo "Usage: $0 [--tests] <component>..." >&2; exit 2; }

# The projects of the versions manifest, by their binary package names.
declare -A FIRST_PARTY=()
while read -r project version directory; do
  [[ -z "$project" || "$project" == \#* ]] && continue
  while read -r pkg; do FIRST_PARTY["$pkg"]=1; done \
    < <(awk '/^Package:/ { print $2 }' "$PACKAGING/debian/$project/debian/control" 2>/dev/null)
done < "$PACKAGING/versions"

source "$PACKAGING/debian/libversion.sh"
LV_PACKAGING="$PACKAGING"
declare -A selected=()
collect_dependencies() {
  local project="$1" dependency
  [[ -z "${selected[$project]:-}" ]] || return 0
  selected["$project"]=1
  while read -r dependency; do
    collect_dependencies "$dependency"
  done < <(lv_dependencies "$project")
}
for project in "$@"; do collect_dependencies "$project"; done

for name in "${!selected[@]}"; do
  dir="$(awk -v p="$name" '$1 == p { print ($3 == "-") ? "" : $3; exit }' "$PACKAGING/versions")"
  control="$PACKAGING/debian/$name/debian/control"
  [[ -f "$control" ]] || { echo "Error: no packaging for $name" >&2; exit 1; }
  # Build-Depends of the component's package, resolved to the packaging
  # that exists: the first-party ones are built from source here.
  awk '/^[A-Za-z-]+:/ { field = ($1 == "Build-Depends:" || $1 == "Build-Depends-Indep:") }
       field { sub(/^[A-Za-z-]+:/, ""); gsub(/\([^)]*\)|\[[^]]*\]|<[^>]*>|[,|]/, " "); print }' \
    "$control" \
    | tr -s ' \t' '\n' | while read -r word; do
        [[ -z "$word" ]] && continue
        [[ "$word" == \${* ]] && continue
        [[ -n "${FIRST_PARTY[$word]:-}" ]] && continue
        echo "$word"
      done
  # The component's test dependencies, when the tests are enabled.
  if [[ "$TESTS" == true && -f "$PACKAGING/debian/$name/test-dependencies" ]]; then
    while read -r word; do
      [[ -z "$word" || "$word" == \#* ]] && continue
      [[ -n "${FIRST_PARTY[$word]:-}" ]] && continue
      echo "$word"
    done < "$PACKAGING/debian/$name/test-dependencies"
  fi
done | awk '!seen[$0]++'
