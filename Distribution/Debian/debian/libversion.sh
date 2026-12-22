#!/usr/bin/env bash
# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

# Shared version and fingerprint library of the packaging.
#
# Sourced by debian/build.sh and debian/fingerprint.sh; both must derive
# exactly the same numbers from exactly the same inputs, so package reuse
# across CI runs is decided by one implementation.
#
# One monorepo checkout is the source of everything; the fingerprint of a
# component is the content of what it builds, not the revision of a
# repository around it:
#
#   version       = base version + ".<stamp>+t<pkg8>", where pkg8 covers the
#                   project's packaging tree, its pins, the toolchain and
#                   the exact versions of the Tilanux packages it builds
#                   against (so an ABI-relevant dependency change produces
#                   a new version, never an overwrite of an old one).
#                   A component built from the monorepo carries its source
#                   tree's hash in the snapshot part of the version:
#                   <base>~tree<stamp>.<source8>-<revision>+t<pkg8>.
#                   The stamp is what orders versions: pkg8 is a hash, and
#                   compared as text a new hash sorts below an old one about
#                   half the time, which APT would refuse as a downgrade. A
#                   stamp is the newest of the source's last change (tree
#                   kinds), the packaging's last change and the dependencies'
#                   stamps; a released package carries it in its revision;
#   fingerprint   = sha256 over the component's tracked source-directory
#                   contents, every directory the manifest lists for it
#                   (its documentation is not a build input, so
#                   documentation changes rebuild nothing), its packaging
#                   tree, its pins, the toolchain and the fingerprints of
#                   its Tilanux dependencies.
#
# A project whose fingerprint matches a previously published row was built
# from identical inputs and its published packages are reused; anything
# else is rebuilt. A change to one application therefore rebuilds only
# that application and what depends on it, and a change to the root
# documentation or the website rebuilds nothing.
#
# Environment:
#   LV_PACKAGING   the packaging directory (required)
#   LV_MONOREPO    the monorepo checkout (default: the packaging's
#                  grandparent — Distribution/Debian sits two levels
#                  below the root)
#   LV_TOOLCHAIN   the toolchain fingerprint (image digest, build script,
#                  build environment; required)

# ---------------------------------------------------------------- graph

lv_versions() {
  # PROJECT VERSION DIRECTORY rows of the versions file.
  [[ -n "${LV_PACKAGING:-}" ]] || { echo "LV_PACKAGING is not set" >&2; exit 1; }
  while read -r project version directory; do
    [[ -z "$project" || "$project" == \#* ]] && continue
    echo "$project $version ${directory:--}"
  done < "$LV_PACKAGING/versions"
}

lv_source_dirs() {
  # The monorepo directories a project's source builds from, one per line,
  # or nothing. The manifest lists them as dir[,dir...]: the first is the
  # CMake source root, the others are compiled into the same build (a
  # package whose sources span several branches of the tree).
  awk -v p="$1" '$1 == p { if ($3 != "-") { n = split($3, dirs, ","); for (i = 1; i <= n; i++) print dirs[i] } exit }' \
    "$LV_PACKAGING/versions"
}
lv_source_dir() {
  # The CMake source root of a project (its first source directory), or
  # empty.
  awk -v p="$1" '$1 == p { if ($3 != "-") { split($3, dirs, ","); print dirs[1] } exit }' "$LV_PACKAGING/versions"
}
lv_tree_root() {
  # Where the CMake source root sits inside the source package's tree: the
  # tree itself for a single directory, whose archive carries its contents
  # at the top; the root's repository-relative path for several, whose
  # archive keeps repository-relative paths so the directories keep their
  # relative positions.
  local dirs=()
  mapfile -t dirs < <(lv_source_dirs "$1")
  (( ${#dirs[@]} > 1 )) && echo "${dirs[0]}"
  return 0
}
lv_source_archive() {
  # Writes the tracked contents of a project's source directories at HEAD
  # to the tar file $3, under the prefix $2, laid out as lv_tree_root says.
  local project="$1" prefix="$2" out="$3" dirs=()
  mapfile -t dirs < <(lv_source_dirs "$project")
  (( ${#dirs[@]} > 0 )) || { echo "Error: $project has no source directory" >&2; return 1; }
  if (( ${#dirs[@]} == 1 )); then
    git -C "${LV_MONOREPO:?}" archive --prefix="$prefix" -o "$out" "HEAD:${dirs[0]}"
  else
    git -C "${LV_MONOREPO:?}" archive --prefix="$prefix" -o "$out" HEAD -- "${dirs[@]}"
  fi
}
lv_changed_projects() {
  # The projects whose source directories contain any of the
  # repository-relative paths on standard input, each once, in manifest
  # order.
  local paths=() project dir path
  mapfile -t paths
  while read -r project _ _; do
    while read -r dir; do
      for path in "${paths[@]}"; do
        if [[ "$path" == "$dir"/* ]]; then
          echo "$project"
          continue 3
        fi
      done
    done < <(lv_source_dirs "$project")
  done < <(lv_versions)
}

lv_packages() {
  # The binary package names of a project, from its control file.
  awk '/^Package:/ { print $2 }' "$LV_PACKAGING/debian/$1/debian/control"
}

lv_dependencies() {
  # The other Tilanux projects a project names in its Build-Depends or
  # Depends, each once, in versions-file order.
  local project="$1" word
  declare -A owner=()
  local p
  while read -r p _ _; do
    [[ -z "$p" || "$p" == \#* ]] && continue
    local pkg
    while read -r pkg; do owner["$pkg"]="$p"; done < <(lv_packages "$p")
  done < "$LV_PACKAGING/versions"
  awk '/^[A-Za-z-]+:/ { field = ($1 == "Build-Depends:" || $1 == "Build-Depends-Indep:" || $1 == "Depends:") }
       field { sub(/^[A-Za-z-]+:/, ""); gsub(/\([^)]*\)|\[[^]]*\]|<[^>]*>|[,|]/, " "); print }' \
    "$LV_PACKAGING/debian/$project/debian/control" \
    | tr -s ' \t' '\n' | while read -r word; do
        [[ -n "$word" ]] || continue
        [[ -n "${owner[$word]:-}" && "${owner[$word]}" != "$project" ]] && echo "${owner[$word]}"
      done | awk '!seen[$0]++'
}

lv_order() {
  # Every project in dependency order (dependencies first), keeping the
  # versions-file order among ties. Sets LV_ORDER as an array.
  local all=() project dependency
  while read -r project _ _; do all+=("$project"); done < <(lv_versions)
  LV_ORDER=()
  local -A state=()
  _lv_visit() {
    local project="$1" dependency
    [[ "${state[$project]:-}" == done ]] && return
    if [[ "${state[$project]:-}" == visiting ]]; then
      echo "Error: dependency cycle through $project" >&2
      exit 1
    fi
    state[$project]=visiting
    while read -r dependency; do _lv_visit "$dependency"; done < <(lv_dependencies "$project")
    state[$project]=done
    LV_ORDER+=("$project")
  }
  for project in "${all[@]}"; do _lv_visit "$project"; done
}

# ---------------------------------------------------------------- hashing

lv_file_hash() {
  # The content hash of a single file.
  sha256sum "$1" | cut -d' ' -f1
}

lv_tree_hash() {
  # A stable content hash of a directory: sorted relative paths and the
  # sha256 of each file's contents.
  (cd "$1" && find . -type f -printf '%P\n' | LC_ALL=C sort | while read -r file; do
    printf '%s\n%s\n' "$file" "$(sha256sum "$file" | cut -d' ' -f1)"
  done) | sha256sum | cut -d' ' -f1
}

lv_source_hash() {
  # The content hash of a project's tracked source directories: the files
  # Git tracks under them, minus the documentation no build consumes
  # (READMEs, markdown, docs/ directories, .gitignore) -- a documentation
  # change is not a build input and rebuilds nothing. Symlinks hash by
  # their target path, the way the archive carries them.
  local project="$1" dirs=()
  mapfile -t dirs < <(lv_source_dirs "$project")
  (( ${#dirs[@]} > 0 )) || return 1
  (cd "${LV_MONOREPO:?LV_MONOREPO is not set}" && git ls-files -z -- "${dirs[@]}" \
    | LC_ALL=C sort -z \
    | while IFS= read -r -d '' file; do
        case "$file" in
          *.md|*README*|*/docs/*|*/.gitignore) continue ;;
        esac
        if [[ -L "$file" ]]; then
          printf '%s\nlink %s\n' "$file" "$(readlink "$file")"
        else
          printf '%s\n%s\n' "$file" "$(sha256sum "$file" | cut -d' ' -f1)"
        fi
      done) | sha256sum | cut -d' ' -f1
}

lv_source_stamp() {
  # The UTC author date of the last commit that touched the project's
  # build inputs, YYYYMMDDHHMMSS -- the stamp names snapshot versions and
  # must move only when the inputs do: the pathspec exclusions are the
  # hash's documentation exclusions, so a documentation-only change
  # leaves the stamp, and with it the version, exactly as it was.
  local dirs=()
  mapfile -t dirs < <(lv_source_dirs "$1")
  (( ${#dirs[@]} > 0 )) || return 1
  (cd "${LV_MONOREPO:?}" && TZ=UTC0 git log -1 --date=format-local:%Y%m%d%H%M%S \
      --format=%cd \
      -- "${dirs[@]}" \
      ':(exclude,glob)**/*.md' ':(exclude,glob)**/*README*' \
      ':(exclude,glob)**/docs/**' ':(exclude,glob)**/.gitignore') | tail -n 1
}

lv_packaging_stamp() {
  # The newest of the UTC date of the last commit that touched the
  # project's packaging and the stamps in its dependencies' versions ($2,
  # "project<TAB>version" rows): a package whose inputs moved gets a
  # stamp at least as new as theirs.
  local project="$1" rows="$2" own deps
  own="$(cd "${LV_MONOREPO:?}" && TZ=UTC0 git log -1 --date=format-local:%Y%m%d%H%M%S --format=%cd \
      -- "Distribution/Debian/debian/$project" \
         Distribution/Debian/debian/{build.sh,libversion.sh,toolchain.sh,build-env.txt} | tail -n 1)"
  deps="$( [[ -n "$rows" && -s "$rows" ]] && grep -oE '(tree|\.)[0-9]{14}' "$rows" | grep -oE '[0-9]{14}' || true)"
  printf '%s\n%s\n' "${own:-0}" "$deps" | grep -E '^[0-9]+$' | sort -n | tail -n 1
}
# ---------------------------------------------------------------- kinds

lv_kind() {
  # tree | native | released
  if [[ -f "$LV_PACKAGING/debian/$1/upstream" ]]; then echo released
  elif [[ "$(cat "$LV_PACKAGING/debian/$1/debian/source/format" 2>/dev/null)" == "3.0 (native)" ]]; then echo native
  else echo tree
  fi
}

lv_changelog_field() {
  dpkg-parsechangelog -l "$LV_PACKAGING/debian/$1/debian/changelog" -S "$2"
}

# ---------------------------------------------------------------- versions

lv_pkg8() {
  # The 8-hex packaging fingerprint embedded in the version: packaging
  # tree, pins, vendor file, toolchain and the exact versions of the
  # Tilanux dependencies, which are in $2 as "project<TAB>version" rows.
  local project="$1" rows="$2"
  {
    echo "project $project"
    echo "pkg $(lv_tree_hash "$LV_PACKAGING/debian/$project")"
    echo "pins $([[ -f "$LV_PACKAGING/debian/$project/upstream" ]] && lv_file_hash "$LV_PACKAGING/debian/$project/upstream" || echo -)"
    echo "vendor $([[ -f "$LV_PACKAGING/debian/$project/vendor" ]] && lv_file_hash "$LV_PACKAGING/debian/$project/vendor" || echo -)"
    echo "toolchain ${LV_TOOLCHAIN:?LV_TOOLCHAIN is not set}"
    [[ -n "$rows" ]] && sort "$rows" || true
  } | sha256sum | cut -c1-8
}

lv_version() {
  # The snapshot version of a project. $2 and $3 are the dependency
  # "project<TAB>version" and "project<TAB>fingerprint" row files of the
  # current pass; prints "<version> <pkg8>".
  local project="$1" dep_versions="$2" dep_fingerprints="$3"
  local kind version upstream rev pkg8
  kind="$(lv_kind "$project")"
  version="$(lv_changelog_field "$project" Version)"
  upstream="${version%-*}"
  rev="${version##*-}"
  pkg8="$(lv_pkg8 "$project" "$dep_versions")"
  case "$kind" in
    native)
      version="$upstream.$(lv_packaging_stamp "$project" "$dep_versions")+t$pkg8" ;;
    released)
      version="$upstream-$rev.$(lv_packaging_stamp "$project" "$dep_versions")+t$pkg8" ;;
    tree)
      local source stamp short
      source="$(lv_source_hash "$project")"
      stamp="$(lv_source_stamp "$project")"
      # A rebuild for a dependency alone moves the stamp too.
      [[ -n "$stamp" ]] && stamp="$(printf '%s\n%s\n' "$stamp" "$(lv_packaging_stamp "$project" "$dep_versions")" \
          | sort -n | tail -n 1)"
      [[ -n "$source" && -n "$stamp" ]] \
        || { echo "Error: no source tree of $project in the monorepo" >&2; exit 1; }
      short="${source:0:8}"
      version="$upstream~tree$stamp.$short-$rev+t$pkg8" ;;
  esac
  echo "$version $pkg8"
}

lv_fingerprint() {
  # The build fingerprint of a project over its inputs, including the
  # fingerprints of its Tilanux dependencies ($3, "project<TAB>fpr").
  local project="$1" kind="$2" dep_fingerprints="$3"
  {
    echo "project $project"
    case "$kind" in
      tree)
        echo "source $(lv_source_hash "$project")" ;;
      released)
        echo "pins $(lv_file_hash "$LV_PACKAGING/debian/$project/upstream")" ;;
      native)
        echo "native" ;;
    esac
    echo "pkg $(lv_tree_hash "$LV_PACKAGING/debian/$project")"
    echo "toolchain ${LV_TOOLCHAIN:?LV_TOOLCHAIN is not set}"
    [[ -n "$dep_fingerprints" ]] && sort "$dep_fingerprints" || true
  } | sha256sum | cut -d' ' -f1
}

# ---------------------------------------------------------------- manifest

lv_compute_manifest() {
  # Computes the manifest of the current inputs and writes it to $1:
  # a "# build" header and "<project><TAB>source<TAB>version<TAB>fingerprint"
  # rows in dependency order. Requires LV_ORDER to be set (lv_order).
  # Any project names after $1 limit the manifest to their rows -- the
  # dependency closure of a selected build; none means every project.
  local out="$1"; shift
  local project kind source version pkg8 fingerprint
  local -A wanted=()
  for project in "$@"; do wanted[$project]=1; done
  if (( ${#wanted[@]} == 0 )); then
    for project in "${LV_ORDER[@]}"; do wanted[$project]=1; done
  fi
  : > "$out"
  local work
  work="$(mktemp -d)"
  trap 'rm -rf "$work"' RETURN
  for project in "${LV_ORDER[@]}"; do
    [[ -n "${wanted[$project]:-}" ]] || continue
    kind="$(lv_kind "$project")"
    source="$(lv_changelog_field "$project" Source)"
    # Only the project's own Tilanux dependencies, in the order they were
    # resolved by this pass (their rows are complete already).
    : > "$work/deps.v" ; : > "$work/deps.f"
    while read -r dependency; do
      printf '%s\t%s\n' "$dependency" "$(cut -f3 "$work/$dependency.row" 2>/dev/null)" >> "$work/deps.v"
      printf '%s\t%s\n' "$dependency" "$(cut -f4 "$work/$dependency.row" 2>/dev/null)" >> "$work/deps.f"
    done < <(lv_dependencies "$project")
    read -r version pkg8 <<< "$(lv_version "$project" "$work/deps.v" "$work/deps.f")"
    fingerprint="$(lv_fingerprint "$project" "$kind" "$work/deps.f")"
    printf '%s\t%s\t%s\t%s\n' "$project" "$source" "$version" "$fingerprint" > "$work/$project.row"
    cat "$work/$project.row" >> "$out"
  done
}
