#!/usr/bin/env bash
# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

# Builds Debian source and binary packages from the monorepo checkout this
# runs against. Packages are built in dependency order, taken from the
# Build-Depends and Depends in their control files. Each package is built
# from its component's tracked source directory (one monorepo checkout,
# every component under its own directory, per the versions manifest); the
# results go to out/debian/. A native package, such as the
# tilanux-desktop metapackage, has no source directory and is built from
# its packaging alone. A package with a debian/<project>/upstream file,
# such as tilanux-ghostty-vt, is built from the release tarballs it pins,
# downloaded and checked against their SHA-256 and minisign signatures
# (against the SHA-256 alone for a release its pins declare unsigned, such
# as grub-btrfs).
#
# Snapshot versions and build fingerprints are derived by debian/libversion.sh,
# content-addressed over each component's source-directory contents; see
# that file. Identical inputs always produce the identical version, so a
# package's published files are never overwritten with different content
# under the same version.
#
#   debian/build.sh                            # every package
#   debian/build.sh tilanux-core settings     # just these
#   debian/build.sh --install                  # every package, each installed
#                                              # before the ones that need it
#   debian/build.sh --snapshot                 # versioned after the component
#                                              # source tree, e.g.
#                                              # 1.0~tree20261202090000.1a2b3c4d-1+t3f9a2b1c
#                                              # (a native package: 1.0+t3f9a2b1c)
#   debian/build.sh --snapshot --resume DIR    # reuse the packages of the
#                                              # projects DIR holds at their
#                                              # current version, installing
#                                              # them instead of rebuilding
#   debian/build.sh --skip tilanux-installer     # every package but this one
#
# --resume works with debian/fingerprint.sh: CI restores the reusable
# projects of the last published repository into DIR, one subdirectory per
# project holding its .deb, .dsc and tarballs, and this script picks each
# of them up at exactly the version the current inputs call for.
set -Eeuo pipefail

PACKAGING="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MONOREPO="${LV_MONOREPO:-$(cd "$PACKAGING/../.." && pwd)}"
OUT="$PACKAGING/out/debian"

INSTALL=false
SNAPSHOT=false
RESUME=
EMIT_MANIFEST=
SKIP=()
while [[ "${1:-}" == --* ]]; do
  case "$1" in
    --install) INSTALL=true ;;
    --snapshot) SNAPSHOT=true ;;
    --resume) RESUME="${2:?--resume needs a directory}"; shift ;;
    --emit-manifest) EMIT_MANIFEST="${2:?--emit-manifest needs a file}"; shift ;;
    --skip) SKIP+=("${2:?--skip needs a project}"); shift ;;
    *) echo "Error: unknown option $1" >&2; exit 1 ;;
  esac
  shift
done

# The metadata preflight: a broken control file fails here, before any
# package is prepared or compiled.
"$PACKAGING/debian/preflight.sh" >/dev/null || {
  echo "The package metadata preflight failed; fix it before building." >&2
  exit 1
}

# shellcheck source=debian/libversion.sh
source "$PACKAGING/debian/libversion.sh"
LV_PACKAGING="$PACKAGING"
LV_MONOREPO="$MONOREPO"
LV_TOOLCHAIN="$("$PACKAGING/debian/toolchain.sh")"

ALL=()
declare -A VERSIONS=()
declare -A DIRECTORIES=()
while read -r project version directory; do
  [[ -z "$project" || "$project" == \#* ]] && continue
  ALL+=("$project")
  VERSIONS[$project]="$version"
  DIRECTORIES[$project]="$directory"
done < "$PACKAGING/versions"

for name in "$@" "${SKIP[@]}"; do
  [[ -n "${VERSIONS[$name]:-}" ]] || { echo "Error: $name is not in versions" >&2; exit 1; }
done

# The full build order, dependencies first (the library's), then the
# selection of this run.
lv_order
PROJECTS=()
for project in "${LV_ORDER[@]}"; do
  [[ " ${SKIP[*]} " == *" $project "* ]] && continue
  if (( $# == 0 )) || [[ " $* " == *" $project "* ]]; then
    PROJECTS+=("$project")
  fi
done

echo "Build order: ${PROJECTS[*]}"

# The manifest of the current inputs: the version every project of this
# build's dependency closure would have now. A build of every project
# resolves every project; a selected build resolves only what it builds
# and what that depends on. Computed once, used for the resume decisions
# and for publication.
CLOSURE=()
declare -A _in_closure=()
_lv_visit_closure() {
  local project="$1" dependency
  [[ -n "${_in_closure[$project]:-}" ]] && return
  _in_closure[$project]=1
  while read -r dependency; do _lv_visit_closure "$dependency"; done < <(lv_dependencies "$project")
  CLOSURE+=("$project")
}
for project in "${PROJECTS[@]}"; do _lv_visit_closure "$project"; done
for project in "${CLOSURE[@]}"; do
  if [[ "$(lv_kind "$project")" == tree ]]; then
    [[ "${DIRECTORIES[$project]}" != "-" ]] \
      || { echo "Error: $project has no source directory" >&2; exit 1; }
    while read -r dir; do
      [[ -d "$MONOREPO/$dir" ]] \
        || { echo "Error: $MONOREPO/$dir is not the source of $project" >&2; exit 1; }
    done < <(lv_source_dirs "$project")
  fi
done
MANIFEST="$(mktemp)"
lv_compute_manifest "$MANIFEST" "${CLOSURE[@]}"
version_of() {
  awk -F'\t' -v p="$1" '$1 == p { print $3; exit }' "$MANIFEST"
}
if [[ -n "$EMIT_MANIFEST" ]]; then
  mkdir -p "$(dirname "$EMIT_MANIFEST")"
  : > "$EMIT_MANIFEST"
  for project in "${PROJECTS[@]}"; do
    awk -F'\t' -v p="$project" '$1 == p' "$MANIFEST" >> "$EMIT_MANIFEST"
  done
fi

SUDO=(sudo)
if (( EUID == 0 )); then
  SUDO=()
fi

if [[ "$INSTALL" == true ]]; then
  command -v mk-build-deps >/dev/null && dpkg -s equivs >/dev/null 2>&1 \
    || { echo "Error: --install needs devscripts and equivs" >&2; exit 1; }
  "${SUDO[@]}" true
fi

mkdir -p "$OUT"
[[ -n "$RESUME" ]] && mkdir -p "$OUT/restored"

# Downloads the tarballs debian/$1/upstream pins as the .orig tarballs of
# $2 $3, unless they are there already, and checks each one: its SHA-256 and
# its minisign signature with the pinned key. The line named orig is the main
# tarball, each other line a component of its name. A release whose upstream
# publishes no signatures (grub-btrfs) says so with a line reading
# "unsigned" instead of a key, and is checked against its SHA-256 alone; a
# pins file with neither, or with both, is refused.
fetch_upstream() {
  local pins="$PACKAGING/debian/$1/upstream" source="$2" upstream="$3"
  local key unsigned name url sha256 file
  key="$(awk '$1 == "minisign-key" { print $2 }' "$pins")"
  unsigned="$(awk '$1 == "unsigned" { print "yes" }' "$pins")"
  if [[ -n "$key" && -n "$unsigned" ]] || [[ -z "$key" && -z "$unsigned" ]]; then
    echo "Error: $pins must pin either a minisign-key or declare the release unsigned" >&2
    exit 1
  fi
  if [[ -n "$key" ]]; then
    command -v minisign >/dev/null || { echo "Error: $1 needs minisign to check its tarballs" >&2; exit 1; }
  fi
  while read -r name url sha256; do
    [[ -z "$name" || "$name" == \#* || "$name" == minisign-key || "$name" == unsigned ]] && continue
    file="$OUT/${source}_$upstream.orig.tar.gz"
    [[ "$name" == orig ]] || file="$OUT/${source}_$upstream.orig-$name.tar.gz"
    if ! echo "$sha256  $file" | sha256sum --check --quiet --status 2>/dev/null; then
      curl -fsSL -o "$file" "$url"
      echo "$sha256  $file" | sha256sum --check --quiet
    fi
    if [[ -n "$key" ]]; then
      curl -fsSL -o "$file.minisig" "$url.minisig"
      minisign -Vq -P "$key" -m "$file" -x "$file.minisig"
      rm -f "$file.minisig"
    fi
  done < "$pins"
}

# Unpacks the tarballs fetch_upstream left, the components into directories
# of their names, as dpkg-source unpacks them.
unpack_upstream() {
  local project="$1" source="$2" upstream="$3" tree="$4" name
  mkdir -p "$tree"
  tar -xzf "$OUT/${source}_$upstream.orig.tar.gz" -C "$tree" --strip-components=1
  while read -r name _; do
    [[ -z "$name" || "$name" == \#* || "$name" == minisign-key || "$name" == unsigned || "$name" == orig ]] && continue
    mkdir -p "$tree/$name"
    tar -xzf "$OUT/${source}_$upstream.orig-$name.tar.gz" -C "$tree/$name" --strip-components=1
  done < "$PACKAGING/debian/$project/upstream"
}

# Reduces DEBS (an array of .deb paths, one source's binaries) to the set
# that can be installed together. A binary whose Conflicts applies to a
# sibling binary of the same set is mutually exclusive with it by design
# (tilanux-installation-environment never shares a system with
# tilanux-system), so it is left out of the shared installation and named;
# the repository's Install job checks its own installation. Versioned
# relations are evaluated, so only a conflict that applies excludes.
co_installable() {
  local -A version_of_binary=()
  local deb kept=() relation name op required excluded
  local versioned='\(([<>=]+)[[:space:]]*([^)[:space:]]+)[[:space:]]*\)'
  for deb in "${DEBS[@]}"; do
    version_of_binary["$(dpkg-deb -f "$deb" Package)"]="$(dpkg-deb -f "$deb" Version)"
  done
  for deb in "${DEBS[@]}"; do
    excluded=
    while read -r relation; do
      [[ -n "$relation" ]] || continue
      name="${relation%%[ (]*}"
      name="${name%%:*}"
      [[ -n "${version_of_binary[$name]:-}" ]] || continue
      if [[ "$relation" =~ $versioned ]]; then
        op="${BASH_REMATCH[1]}"
        required="${BASH_REMATCH[2]}"
        case "$op" in
          "<<") op=lt ;; "<=") op=le ;; "=") op=eq ;; ">=") op=ge ;; ">>") op=gt ;;
          *) echo "Error: $deb declares an invalid relation: Conflicts: $relation" >&2; exit 1 ;;
        esac
        dpkg --compare-versions "${version_of_binary[$name]}" "$op" "$required" || continue
      fi
      excluded="$name"
      break
    done < <(dpkg-deb -f "$deb" Conflicts | tr ',' '\n' | sed 's/^[[:space:]]*//; s/[[:space:]]*$//')
    if [[ -n "$excluded" ]]; then
      echo "==> $(dpkg-deb -f "$deb" Package) conflicts with $excluded of the same build; not installed beside it"
    else
      kept+=("$deb")
    fi
  done
  (( ${#kept[@]} > 0 )) || { echo "Error: no binary of the set can be installed" >&2; exit 1; }
  DEBS=("${kept[@]}")
}

# Installs the binary packages just built for $source $version.
install_built() {
  [[ "$INSTALL" == true ]] || return 0
  local deb
  DEBS=()
  while read -r deb; do
    [[ "$deb" == *-dbgsym_* ]] || DEBS+=("$deb")
  done < <(dcmd --deb "$OUT/${source}_${version}_$(dpkg-architecture -qDEB_HOST_ARCH).changes")
  co_installable
  "${SUDO[@]}" apt-get install --yes --reinstall "${DEBS[@]}"
}

# A reusable package set of the last publication: install its binaries and
# take its files over into out/debian/restored for publication.
resume() {
  local project="$1" source="$2" version="$3" rdir="$RESUME/$1"
  [[ -d "$rdir" ]] || return 1
  # apt accepts a .deb argument only by a path that names a file
  # unambiguously — absolute, or ./ or ../ relative — so whatever
  # --resume was given, the binaries enter the install absolutely.
  rdir="$(cd "$rdir" && pwd)"
  [[ -f "$rdir/${source}_${version}.dsc" ]] || return 1
  local deb
  DEBS=()
  shopt -s nullglob
  # Every binary of the source at exactly the version the manifest calls
  # for, whatever the binary packages are named: a source's binaries do
  # not carry the source's name necessarily (tilanux-ghostty-vt's only
  # binary is tilanux-ghostty-vt-dev, for example).
  for deb in "$rdir"/*_"${version}"_*.deb; do
    [[ "$deb" == *-dbgsym_* ]] || DEBS+=("$deb")
  done
  shopt -u nullglob
  (( ${#DEBS[@]} > 0 )) || { echo "Error: $rdir has the source of $source $version but no binaries" >&2; exit 1; }
  if [[ "$INSTALL" == true ]]; then
    co_installable
    # resume runs as an if condition, where set -e is suspended: a failed
    # install must fail the build here, at its cause, not at the first
    # package that needed these binaries.
    if ! "${SUDO[@]}" apt-get install --yes --reinstall "${DEBS[@]}"; then
      echo "Error: installing the reused binaries of $source $version failed" >&2
      exit 1
    fi
  fi
  mkdir -p "$OUT/restored"
  cp -a "$rdir"/. "$OUT/restored"/
  return 0
}

for project in "${PROJECTS[@]}"; do
  dir="${DIRECTORIES[$project]}"
  # The CMake source root, the first of the manifest's directories.
  src="$MONOREPO/${dir%%,*}"
  packaging="$PACKAGING/debian/$project/debian"
  changelog="$packaging/changelog"

  native=false
  if [[ "$(cat "$packaging/source/format" 2>/dev/null)" == "3.0 (native)" ]]; then
    native=true
  fi
  released=false
  if [[ -f "$PACKAGING/debian/$project/upstream" ]]; then
    released=true
  fi

  source="$(dpkg-parsechangelog -l "$changelog" -S Source)"
  changelog_version="$(dpkg-parsechangelog -l "$changelog" -S Version)"
  upstream="${changelog_version%-*}"
  if [[ "$upstream" != "${VERSIONS[$project]}" ]]; then
    echo "Error: $project's changelog is at $changelog_version, versions says ${VERSIONS[$project]}" >&2
    exit 1
  fi

  version="$(version_of "$project")"

  echo
  echo "==> [$project] $source $version"

  # A previously published package set of exactly this version is reused.
  if [[ -n "$RESUME" ]] && resume "$project" "$source" "$version"; then
    echo "==> [$project] reused"
    continue
  fi

  if [[ "$INSTALL" == true ]]; then
    (cd "$OUT" && "${SUDO[@]}" mk-build-deps -i -r \
      -t "apt-get --yes --no-install-recommends" "$packaging/control")
  fi

  if [[ "$released" == true ]]; then
    tree="$OUT/$source-$upstream"
    rm -rf "$tree"
    fetch_upstream "$project" "$source" "$upstream"
    unpack_upstream "$project" "$source" "$upstream" "$tree"
    cp -a "$packaging" "$tree/debian"
    (cd "$tree" && DEBEMAIL="$(dpkg-parsechangelog -l debian/changelog -S Maintainer)" \
      dch --newversion "$version" --distribution UNRELEASED "Package the inputs of this snapshot.")
    (cd "$tree" && dpkg-buildpackage -us -uc)
    rm -rf "$tree"
    install_built
    echo "==> [$project] OK"
    continue
  fi

  if [[ "$native" == true ]]; then
    tree="$OUT/$source-$version"
    rm -rf "$tree"
    mkdir -p "$tree"
    cp -a "$packaging" "$tree/debian"
    if [[ "$source" == tilanux-desktop ]]; then
      # Resolve only the first-party Depends of the system product. The
      # generated control file also travels in the native source package.
      while read -r dependency; do
        required="$(version_of "$dependency")"
        [[ -n "$required" ]] || { echo "No version for $dependency" >&2; exit 1; }
        while read -r binary; do
          BINARY="$binary" REQUIRED="$required" perl -i -pe '
            $product = /^Package: tilanux-system$/ if /^Package:/;
            $depends = /^Depends:/ if /^[A-Za-z-]+:/;
            if ($product && $depends) {
              s/(?<![\w.-])\Q$ENV{BINARY}\E(?=,|$)/$ENV{BINARY} (= $ENV{REQUIRED})/g;
            }
          ' "$tree/debian/control"
        done < <(lv_packages "$dependency")
      done < <(lv_dependencies "$project")
    fi
    # Payload the debian/ directory references outside itself, such as the
    # keyring package's keys/ or the release package's os-release.d/.
    for sibling in "$PACKAGING/debian/$project"/*; do
      [[ -e "$sibling" ]] || continue
      name="$(basename "$sibling")"
      [[ "$name" == debian ]] && continue
      cp -a "$sibling" "$tree/$name"
    done
    (cd "$tree" && DEBEMAIL="$(dpkg-parsechangelog -l debian/changelog -S Maintainer)" \
      dch --newversion "$version" --distribution UNRELEASED \
          "Snapshot of the packaging inputs $(printf '%s' "$version" | sed "s/.*+t/+t/").")
    (cd "$tree" && dpkg-buildpackage -us -uc)
    rm -rf "$tree"
    install_built
    echo "==> [$project] OK"
    continue
  fi

  # The snapshot's upstream part: the orig tarball, the source tree and the
  # .changes all carry it, so dch finds the tree under the name it expects
  # and dpkg-source the tarball it hashes. The tree is the component's
  # tracked contents -- exactly what its fingerprint covers. A component
  # built from several directories keeps their repository-relative paths,
  # and its debian/rules names the CMake root among them (the preflight
  # checks that it does).
  upstream="${version%%-*}"
  tree="$OUT/$source-$upstream"
  rm -rf "$tree"
  lv_source_archive "$project" "$source-$upstream/" "$OUT/${source}_$upstream.orig.tar"
  root="$(lv_tree_root "$project")"
  # Trees the component fetches rather than tracks, such as a pinned
  # library's sources, are taken from the working tree.
  vendor="$PACKAGING/debian/$project/vendor"
  if [[ -f "$vendor" ]]; then
    paths=()
    excludes=(--exclude=.git)
    while read -r path; do
      [[ -z "$path" || "$path" == \#* ]] && continue
      if [[ "$path" == !* ]]; then
        excludes+=("--exclude=${path#!}")
      elif [[ -d "$src/$path" ]]; then
        paths+=("$path")
      else
        echo "Error: $src/$path is missing; fetch it first" >&2
        exit 1
      fi
    done < "$vendor"
    # The S flag keeps symlink targets as they are: they are relative to the
    # link, so prefixing them would point them elsewhere and can overflow
    # tar's link-name field.
    tar -rf "$OUT/${source}_$upstream.orig.tar" -C "$src" "${excludes[@]}" \
      --owner=0 --group=0 --numeric-owner --transform="s|^|$source-$upstream/${root:+$root/}|S" "${paths[@]}"
  fi
  xz -T0 -f "$OUT/${source}_$upstream.orig.tar"
  tar -xf "$OUT/${source}_$upstream.orig.tar.xz" -C "$OUT"
  # The tracked tree carries no debian/ of its own; the packaging is the one.
  rm -rf "$tree/debian"
  cp -a "$packaging" "$tree/debian"
  # A snapshot sorts before the release it leads up to, which dch only
  # writes when forced.
  (cd "$tree" && DEBEMAIL="$(dpkg-parsechangelog -l debian/changelog -S Maintainer)" \
    dch --force-bad-version --newversion "$version" --distribution UNRELEASED \
      "Snapshot of the component tree ${dir} at $(printf '%s' "$version" | sed "s/.*~tree\.\([^-]*\)-.*/\1/").")

  (cd "$tree" && dpkg-buildpackage -us -uc)
  rm -rf "$tree"
  install_built

  echo "==> [$project] OK"
done
