#!/usr/bin/env bash
# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

# Builds and installs the dependencies, then builds the components and runs
# their tests, leaving out those labelled timing. The build runs against one
# monorepo checkout: every component resolves to its directory through
# Distribution/Debian/versions, the one component manifest.
#
# Usage: build.sh [--no-tests] [--sanitize <list>] <component> [component...]
#
# A component is named as in the versions manifest (tilanux-toolkit,
# ...). The dependency closure of the selection is built and installed
# first, in the manifest's dependency order, then the selection itself with
# its tests, which run as an unprivileged user on a private session bus.
# With --test-only-deps the dependencies are built but the named components
# compile without tests (the package pipeline's own path).
#
# --sanitize <list> compiles the first-party components with Clang/GCC
# sanitizer flags (address,undefined,...); the fetched third-party builds
# (Skia, PDFium) keep their own configurations. A separate build directory
# per configuration would double the disk; the sanitizer build reuses the
# same one, so a later unsanitized build should reconfigure from clean.
set -Eeuo pipefail

usage() {
  echo "Usage: $0 [--no-tests] [--sanitize <list>] <component> [component...]" >&2
  exit 2
}

TESTS=true
SANITIZE=""
while [[ $# -ge 1 ]]; do
  case "${1:-}" in
    --no-tests)
      TESTS=false
      shift
      ;;
    --sanitize)
      (( $# >= 2 )) || usage
      SANITIZE="$2"
      shift 2
      ;;
    --)
      shift
      break
      ;;
    -*)
      usage
      ;;
    *)
      break
      ;;
  esac
done
(( $# >= 1 )) || usage

# The sanitizer flags of the configuration, as C and C++ compiler and
# linker flags of every first-party component.
sanitize_options=()
if [[ -n "$SANITIZE" ]]; then
  flags=""
  IFS=, read -ra sanitizer_list <<<"$SANITIZE"
  for sanitizer in "${sanitizer_list[@]}"; do
    flags+=" -fsanitize=$sanitizer"
  done
  # The stack-use-after-return and pointer-overflow checks need their own
  # switches beside the sanitizer itself; halt on error so a finding fails
  # the build's test run rather than passing silently. Debug info rides
  # along: a sanitizer report without exact source-line symbolization is a
  # question, not an answer, and the reports this configuration exists to
  # produce have named the wrong function through nearest-symbol guesses
  # before.
  flags+=" -g -fno-omit-frame-pointer -fno-sanitize-recover=all"
  # The sanitizer compiles link the fetched, uninstrumented Skia
  # libraries, and SkTArray's layout carries a poison-tracking member
  # under SK_SANITIZE_ADDRESS -- which GCC's -fsanitize=address predefines
  # through __SANITIZE_ADDRESS__, and which -U cannot unset -- so the
  # first-party code would lay out every Skia class that carries one
  # differently than the library that allocates them (SkSVGSVG: 848
  # against 840 bytes, the viewBox one byte past the allocation). The
  # vendored SkASAN.h carries the opt-out the patch of that name applies
  # (System/Library/Frameworks/TilanuxUI/scripts/skia-consumer-layout.patch), and the
  # toolkit's icon loader pins the boundary with static_asserts.
  flags+=" -DSK_ASAN_UNINSTRUMENTED_SKIA"
  sanitize_options=(-DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags")
  echo "Building with sanitizers: $SANITIZE"
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PACKAGING="$ROOT/Distribution/Debian"
JOBS=$(nproc)
TEST_USER=tilanux-ci

# LeakSanitizer runs with AddressSanitizer at every process exit -- the
# test runs' and the test discovery's alike -- and a leak it reports
# fails the run. The suppressions file names the system libraries whose
# process-global caches are not this project's defects; a leak allocated
# through first-party code matches nothing there and still fails.
if [[ -n "$SANITIZE" ]]; then
  export LSAN_OPTIONS="suppressions=$ROOT/Developer/Tools/lsan-suppressions"
fi

# The metadata preflight: a broken control file fails here, before any
# dependency is resolved or compiled.
bash "$PACKAGING/debian/preflight.sh" >/dev/null || {
  echo "The package metadata preflight failed; fix it before building." >&2
  exit 1
}

# shellcheck source=../Distribution/Debian/debian/libversion.sh
source "$PACKAGING/debian/libversion.sh"
LV_PACKAGING="$PACKAGING"
LV_MONOREPO="$ROOT"

# Each component's CMake source root: the first of its manifest
# directories, which compiles the others into the same build.
declare -A DIRS=()
while read -r project version directory; do
  [[ -z "$project" || "$project" == \#* ]] && continue
  [[ "$directory" == "-" ]] && continue
  DIRS[$project]="${directory%%,*}"
done < "$PACKAGING/versions"

for name in "$@"; do
  [[ -n "${DIRS[$name]:-}" ]] || { echo "Error: $name has no source directory in versions" >&2; exit 1; }
done

# The dependency closure of the selection, dependencies first, in the
# manifest's own order.
lv_order
SELECTION=("$@")
CLOSURE=()
declare -A _seen=()
_lv_visit() {
  local project="$1" dependency
  [[ -n "${_seen[$project]:-}" ]] && return
  _seen[$project]=1
  while read -r dependency; do _lv_visit "$dependency"; done < <(lv_dependencies "$project")
  CLOSURE+=("$project")
}
for project in "${SELECTION[@]}"; do _lv_visit "$project"; done

# Each test runs in user namespaces of its own with a fresh /run/user, the
# build listing tests too. The runner's AppArmor otherwise leaves an
# unprivileged user's namespace without the rights to map its IDs.
restrict=/proc/sys/kernel/apparmor_restrict_unprivileged_userns
if [[ -e "$restrict" ]]; then
  echo 0 > "$restrict"
fi
install -d -m 755 /run/user

launcher_options=()
if command -v ccache >/dev/null; then
  launcher_options=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
fi

build_component() {
  local project="$1" testing="$2"
  local dir="${DIRS[$project]}"
  local src="$ROOT/$dir"
  local build="$ROOT/build/$project"

  echo "::group::$project ($dir)"

  # Asset-only components (the Plymouth theme) carry no compiled build:
  # their files are packaged as they are, so there is nothing to
  # configure, compile or test here -- the package build is their
  # verification.
  if [[ ! -f "$src/CMakeLists.txt" ]]; then
    echo "  $project carries no CMake build; nothing to compile."
    echo "::endgroup::"
    return 0
  fi

  # Skia (tilanux-toolkit) and PDFium (tilanux-framework), at their pinned
  # revisions, fetched into the component's own tree.
  for fetch in "$src"/scripts/fetch-skia.sh "$src"/scripts/fetch-pdfium.sh; do
    if [[ -x "$fetch" ]]; then
      "$fetch"
    fi
  done

  cmake -S "$src" -B "$build" -G Ninja \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING="$testing" \
    "${launcher_options[@]}" \
    "${sanitize_options[@]}"
  cmake --build "$build" --parallel "$JOBS"
  cmake --install "$build"

  echo "::endgroup::"
}

# The tarball-pinned packages of the closure (tilanux-ghostty-vt): built
# from their pins and installed before the components that link them, with
# the same scripts the package builds use -- the pinned Zig, the
# SHA-256-checked, minisign-verified release tarballs.
build_released() {
  local project="$1"
  echo "::group::$project (pinned tarball)"
  export DEBIAN_FRONTEND=noninteractive
  apt-get install -y -q --no-install-recommends \
    build-essential devscripts equivs minisign xz-utils >/dev/null
  if [[ -x "$PACKAGING/debian/$project/fetch-zig.sh" ]]; then
    export PATH="$("$PACKAGING/debian/$project/fetch-zig.sh" /opt):$PATH"
  fi
  DEB_BUILD_OPTIONS=nocheck \
    LV_PACKAGING="$PACKAGING" LV_MONOREPO="$ROOT" \
    "$PACKAGING/debian/build.sh" --install "$project"
  echo "::endgroup::"
}

# The first-party components the selection's enabled test suites need,
# from their test-dependencies files: built and installed from source
# before the tests that use them, like every dependency of the closure.
# The files name Debian packages -- the namespace Developer/Tools/build-deps.sh
# reads, and one a first-party component shares with the binary package
# it builds into -- so a name resolves to its project through the same
# manifest mapping the dependency closure uses (tilanux-icon-theme, the
# binary package, to icons, the project). A project's own name resolves
# directly; anything else is a Debian package the CI installs there,
# not one this script builds.
declare -A OWNER=()
while read -r project version directory; do
  [[ -z "$project" || "$project" == \#* ]] && continue
  while read -r pkg; do OWNER["$pkg"]="$project"; done < <(lv_packages "$project")
done < "$PACKAGING/versions"
declare -A TESTDEPS=()
for project in "${SELECTION[@]}"; do
  deps_file="$PACKAGING/debian/$project/test-dependencies"
  [[ -f "$deps_file" ]] || continue
  while read -r name; do
    [[ -z "$name" || "$name" == \#* ]] && continue
    if [[ -n "${DIRS[$name]:-}" ]]; then
      TESTDEPS["$name"]=1
    elif [[ -n "${OWNER[$name]:-}" ]]; then
      TESTDEPS["${OWNER[$name]}"]=1
    fi
  done < "$deps_file"
done

test_dirs=()
declare -A BUILT=()
for project in "${CLOSURE[@]}"; do
  [[ -n "${BUILT[$project]:-}" ]] && continue
  BUILT["$project"]=1
  kind="$(lv_kind "$project")"
  if [[ "$kind" == released ]]; then
    # A pinned external source, not a monorepo component: built and
    # installed from its packaging's pins.
    build_released "$project"
    continue
  fi
  # Packages without a source directory (the native ones) are packaging
  # artifacts, not components to compile.
  [[ "$kind" == tree ]] || continue
  if [[ " ${SELECTION[*]} " == *" $project "* ]]; then
    build_component "$project" "$TESTS"
    if [[ "$TESTS" == true && -d "$ROOT/build/$project" ]]; then
      test_dirs+=("$ROOT/build/$project")
      # Session suites build private copies of their daemons under isolated buses.
      if [[ "$project" == tilanux-core ]]; then
        session="$ROOT/${DIRS[$project]}"
        for suite in "$session"/*/tests "$session"/tests/*; do
          [[ -f "$suite/CMakeLists.txt" ]] || continue
          target="$ROOT/build/$project/${suite#"$session"/}"
          cmake -S "$suite" -B "$target" -G Ninja -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_INSTALL_PREFIX=/usr "${launcher_options[@]}" "${sanitize_options[@]}"
          cmake --build "$target" --parallel "$JOBS"
          test_dirs+=("$target")
        done
      fi
    fi
  else
    build_component "$project" OFF
  fi
done
# The tests' own first-party dependencies, built and installed from
# source like every dependency, without their own tests.
for project in "${!TESTDEPS[@]}"; do
  [[ -n "${BUILT[$project]:-}" ]] && continue
  BUILT["$project"]=1
  kind="$(lv_kind "$project")"
  if [[ "$kind" == released ]]; then
    build_released "$project"
  elif [[ "$kind" == tree ]]; then
    build_component "$project" OFF
  fi
done

if [[ "$TESTS" != true ]]; then
  echo "Built without tests, as asked."
  exit 0
fi

if ! id "$TEST_USER" >/dev/null 2>&1; then
  useradd --create-home "$TEST_USER"
fi
uid=$(id -u "$TEST_USER")
runtime_dir=/run/user/$uid
install -d -m 700 -o "$TEST_USER" -g "$TEST_USER" "$runtime_dir"
# An asset-only selection builds nothing with tests; there is nothing to
# hand over then.
if (( ${#test_dirs[@]} > 0 )); then
  chown -R "$TEST_USER:" "${test_dirs[@]}"
fi

# The locale a desktop session has; the bare C locale is not what the tests
# expect.
sed -i 's/^# *\(en_US.UTF-8 UTF-8\)/\1/' /etc/locale.gen
locale-gen >/dev/null
echo "LANG=en_US.UTF-8" > /etc/default/locale

# A city's time zone, as a desktop has, rather than the container's UTC.
ln -sf /usr/share/zoneinfo/Asia/Singapore /etc/localtime
echo "Asia/Singapore" > /etc/timezone

# The font settings a Tilanux session writes, which the text tests measure
# against.
fontconfig_dir=/home/$TEST_USER/.config/fontconfig/conf.d
install -d -o "$TEST_USER" -g "$TEST_USER" "/home/$TEST_USER/.config" \
  "/home/$TEST_USER/.config/fontconfig" "$fontconfig_dir"
install -m 644 -o "$TEST_USER" -g "$TEST_USER" "$(dirname "${BASH_SOURCE[0]}")/99-tilanux.conf" "$fontconfig_dir"

status=0
for dir in "${test_dirs[@]}"; do
  # The integration label names the tests that need real system services
  # a component build does not carry -- PackageKit's daemon, a configured
  # Flatpak -- and that skip themselves without them; they run in the
  # disposable systems of the integration workflow instead.
  # LSAN_OPTIONS rides along explicitly: the sanitizer run's suppression
  # of the system libraries' own exit-time caches must reach the test
  # processes whatever the setuid transition does with the environment.
  sanitizer_env=()
  [[ -n "${LSAN_OPTIONS:-}" ]] && sanitizer_env+=(LSAN_OPTIONS="$LSAN_OPTIONS")
  runuser -u "$TEST_USER" -- env HOME="/home/$TEST_USER" XDG_RUNTIME_DIR="$runtime_dir" \
    LANG=en_US.UTF-8 \
    "${sanitizer_env[@]}" \
    dbus-run-session -- \
    ctest --test-dir "$dir" --label-exclude 'timing|integration' --output-on-failure --parallel "$JOBS" || status=1
done
exit "$status"
