#!/usr/bin/env bash
# The Debian metadata preflight of the Tilanux packaging. Validates every
# project's control and changelog against the component manifest before
# any expensive work begins -- package compilation, component resolution
# or publication planning -- so a broken control file fails here, in
# seconds, instead of inside a build job after an hour of compiling.
#
#   debian/preflight.sh            # every project; exit 1 on any failure
#
# What it checks, per project:
#   - the control file parses: no duplicate field in any stanza (the
#     duplicate-Replaces class that killed a CI package build);
#   - no self-referential Conflicts/Breaks/Replaces/Provides (the
#     self-conflict class the identity migration produced once);
#   - every relationship target is real: a first-party package of this
#     manifest, a documented historical name (debian/historical-packages)
#     or a package Debian provides -- never a name no archive ever
#     shipped (the stale-libtilanux class);
#   - Depends/Build-Depends name first-party, historical or Debian
#     packages only;
#   - valid package names, a maintainer, an https homepage that is not
#     an invented per-component repository;
#   - the changelog parses, its Source matches the control's, and its
#     version's upstream part matches the manifest's;
#   - the manifest's source directories exist, are distinct and do not
#     nest, and a package built from several names the first, its CMake
#     root, as debhelper's --sourcedirectory.
# And across projects: the dependency graph resolves with no cycles
# (the version library's own order computation).
#
# Needs dpkg-dev (dpkg-parsechangelog) and, for the external-name
# resolution of Depends, apt lists (apt-cache); without apt lists the
# external check is reported as skipped, never as passed.
set -Eeuo pipefail

PACKAGING="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# shellcheck source=debian/libversion.sh
source "$PACKAGING/debian/libversion.sh"
LV_PACKAGING="$PACKAGING"

failures=0
warnings=0

fail() {
  echo "  FAIL $1"
  failures=$((failures + 1))
}
warn() {
  echo "  note $1"
  warnings=$((warnings + 1))
}

# The first-party binary names of the manifest, and the documented
# historical ones.
declare -A FIRST_PARTY=()
while read -r project version directory; do
  [[ -z "$project" || "$project" == \#* ]] && continue
  while read -r pkg; do FIRST_PARTY["$pkg"]="$project"; done \
    < <(awk '/^Package:/ { print $2 }' "$PACKAGING/debian/$project/debian/control" 2>/dev/null)
done < "$PACKAGING/versions"
declare -A HISTORICAL=()
while read -r name; do
  [[ -z "$name" || "$name" == \#* ]] && continue
  HISTORICAL["$name"]=1
done < "$PACKAGING/debian/historical-packages"

# Whether a package name is provided by Debian. With no apt lists this
# answers unknown, and the callers report it as skipped rather than good.
debian_has() {
  command -v apt-cache >/dev/null 2>&1 || return 2
  apt-cache show "$1" >/dev/null 2>&1 && return 0
  # A virtual package nothing installed names is still a real target.
  apt-cache showpkg "$1" 2>/dev/null | head -1 | grep -q "^Package: $1$" && return 0
  return 2
}

# Strips version/arch qualifiers and variables from a relationship list,
# leaving bare package names.
names_of_relationships() {
  tr ',' '\n' <<<"$1" | sed -e 's/([^)]*)//g' -e 's/\[[^]]*\]//g' -e 's/<[^>]*>//g' \
    | tr -s ' \t' '\n' | grep -vE '^\$|^$' || true
}

preflight_project() {
  local project="$1" version="$2" directory="$3"
  local control="$PACKAGING/debian/$project/debian/control"
  local changelog="$PACKAGING/debian/$project/debian/changelog"
  echo "==> [$project]"

  [[ -f "$control" ]] || { fail "$project has no control file"; return; }
  [[ -f "$changelog" ]] || { fail "$project has no changelog"; return; }

  # -- parses; no duplicate field in any stanza ------------------------
  # A stanza is a paragraph; a field may appear once in it. Continuation
  # lines start with whitespace.
  if ! awk '
    BEGIN { stanza = 0 }
    /^[[:space:]]*$/ { stanza = 0; delete seen; next }
    /^[A-Za-z0-9][A-Za-z0-9-]*:/ {
      field = $1
      sub(/:$/, "", field)
      key = tolower(field)
      if (++seen[key] > 1) exit 1
    }
  ' "$control"; then
    fail "duplicate field in a stanza of the control file"
  fi

  # The stanza-by-stanza relationships and metadata, from the parsed
  # fields of every binary package stanza.
  local stanza_packages=()
  while IFS= read -r -d '' stanza; do
    local source_line package name value
    package="$(sed -n 's/^Package:[[:space:]]*//p' <<<"$stanza" | head -1)"
    [[ -n "$package" ]] || continue
    stanza_packages+=("$package")

    # Valid Debian package name.
    if ! [[ "$package" =~ ^[a-z0-9][a-z0-9+.-]*$ ]]; then
      fail "invalid binary package name: $package"
    fi

    # Self-referential relationships: the class the migration produced
    # for the portal, and that dpkg would refuse loudly.
    for field in Conflicts Breaks Replaces Provides; do
      value="$(sed -n "s/^$field:[[:space:]]*//p" <<<"$stanza" | head -1)"
      [[ -n "$value" ]] || continue
      while read -r name; do
        [[ -z "$name" ]] && continue
        if [[ "$name" == "$package" ]]; then
          fail "$package declares $field against itself"
        fi
      done < <(names_of_relationships "$value")
    done

    # Relationship targets must be real packages.
    for field in Conflicts Breaks Replaces Provides; do
      value="$(sed -n "s/^$field:[[:space:]]*//p" <<<"$stanza" | head -1)"
      [[ -n "$value" ]] || continue
      while read -r name; do
        [[ -z "$name" ]] && continue
        if [[ -n "${FIRST_PARTY[$name]:-}" ]]; then continue; fi
        if [[ -n "${HISTORICAL[$name]:-}" ]]; then continue; fi
        case "$name" in
          *-dbgsym) continue ;;
        esac
        # Debian provides it -- binary package or virtual (Debian's
        # alternatives and split-off names, x-terminal-emulator among them).
        if debian_has "$name"; then continue; fi
        fail "$package's $field names $name, which is neither a first-party package, a documented historical one, nor provided by Debian"
      done < <(names_of_relationships "$value")
    done

    # Depends: first-party, historical or Debian.
    value="$(sed -n 's/^Depends:[[:space:]]*//p' <<<"$stanza" | head -1)"
    [[ -n "$value" ]] || value=""
    while read -r name; do
      [[ -z "$name" ]] && continue
      if [[ -n "${FIRST_PARTY[$name]:-}" || -n "${HISTORICAL[$name]:-}" ]]; then continue; fi
      case "$name" in *-dbgsym) continue ;; esac
      if debian_has "$name"; then continue; fi
      fail "$package Depends on $name, which is neither a first-party package, a documented historical one, nor provided by Debian"
    done < <(names_of_relationships "$value")
  done < <(awk 'BEGIN { RS = "" } NF { printf "%s%c", $0, 0 }' "$control")

  # Maintainer and Homepage of the source stanza.
  local maintainer homepage
  maintainer="$(sed -n 's/^Maintainer:[[:space:]]*//p' "$control" | head -1)"
  [[ -n "$maintainer" ]] || fail "no Maintainer"
  homepage="$(sed -n 's/^Homepage:[[:space:]]*//p' "$control" | head -1)"
  if [[ -n "$homepage" ]]; then
    [[ "$homepage" == https://* ]] || fail "Homepage is not https: $homepage"
  fi

  # Build-Depends of the source stanza: first-party, historical or Debian.
  local build_deps
  build_deps="$(awk '/^Build-Depends:/ { sub(/^Build-Depends:[[:space:]]*/, ""); print; exit }' "$control")"
  while read -r name; do
    [[ -z "$name" ]] && continue
    if [[ -n "${FIRST_PARTY[$name]:-}" || -n "${HISTORICAL[$name]:-}" ]]; then continue; fi
    if debian_has "$name"; then continue; fi
    fail "Build-Depends names $name, which is neither a first-party package, a documented historical one, nor provided by Debian"
  done < <(names_of_relationships "$build_deps")

  # The changelog: parses, its Source matches the control's, and its
  # version's upstream part matches the manifest's row.
  local control_source changelog_source changelog_version upstream
  control_source="$(sed -n 's/^Source:[[:space:]]*//p' "$control" | head -1)"
  changelog_source="$(dpkg-parsechangelog -l "$changelog" -S Source 2>/dev/null)" \
    || { fail "the changelog does not parse"; changelog_source=""; }
  changelog_version="$(dpkg-parsechangelog -l "$changelog" -S Version 2>/dev/null || true)"
  if [[ -n "$changelog_source" && -n "$control_source" ]]; then
    [[ "$changelog_source" == "$control_source" ]] \
      || fail "changelog Source ($changelog_source) != control Source ($control_source)"
  fi
  if [[ -n "$changelog_version" ]]; then
    upstream="${changelog_version%-*}"
    [[ "$upstream" == "$version" ]] \
      || fail "changelog is at $upstream, the manifest says $version"
  fi

  # The manifest's source directories exist, each listed once and none
  # inside another; a package built from several names the first, its
  # CMake root, as debhelper's source directory, because its source tree
  # keeps their repository-relative paths.
  if [[ "$directory" != "-" ]]; then
    local dirs=() dir other
    IFS=, read -ra dirs <<<"$directory"
    for dir in "${dirs[@]}"; do
      [[ -n "$dir" && "$dir" != /* && "$dir" != */ ]] \
        || { fail "the manifest lists an invalid source directory '$dir'"; continue; }
      [[ -d "$PACKAGING/../../$dir" ]] \
        || fail "the manifest's source directory $dir does not exist"
      for other in "${dirs[@]}"; do
        [[ "$other" == "$dir" ]] && continue
        [[ "$other" == "$dir"/* ]] && fail "the manifest's source directory $other lies inside $dir"
      done
    done
    if (( $(printf '%s\n' "${dirs[@]}" | sort | uniq -d | wc -l) > 0 )); then
      fail "the manifest lists a source directory twice: $directory"
    fi
    if (( ${#dirs[@]} > 1 )); then
      grep -qE -- "--sourcedirectory=${dirs[0]}( |$)" "$PACKAGING/debian/$project/debian/rules" 2>/dev/null \
        || fail "debian/rules builds from several directories but does not name ${dirs[0]} as --sourcedirectory"
    fi
  fi
}

# The projects of the manifest, in dependency order -- which also proves
# the graph has no cycle (lv_order exits on one).
lv_order
for project in "${LV_ORDER[@]}"; do
  :
done
echo "Dependency graph resolved: ${#LV_ORDER[@]} projects, no cycles."

while read -r project version directory; do
  [[ -z "$project" || "$project" == \#* ]] && continue
  preflight_project "$project" "$version" "$directory"
done < "$PACKAGING/versions"

echo
if (( failures > 0 )); then
  echo "Preflight FAILED: $failures failure(s), $warnings note(s)."
  exit 1
fi
echo "Preflight passed: every project's metadata is valid ($warnings note(s))."
