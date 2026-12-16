#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs
while read -r name workflow run artifact revision sha; do
  [[ -z $name || $name == '#'* ]] && continue
  # Retain a verified output only while its entire source subtree agrees.
  case "$name" in
    packages) paths=(System Distribution/Installer Distribution/Debian Distribution/Boot/Plymouth) ;;
    kernel) paths=(Distribution/Kernel) ;;
    tree) paths=(Distribution/Images/ostree) ;;
    *) exit 1 ;;
  esac
  git merge-base --is-ancestor "$revision" HEAD
  gh api "repos/$GITHUB_REPOSITORY/actions/runs/$run" | jq -e --arg sha "$revision" --arg workflow "$workflow" '
    .head_branch=="lifecycle/reconstruction" and .head_sha==$sha and .event=="push"
    and .conclusion=="success" and .path==(".github/workflows/"+$workflow+".yml")'
  gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/$artifact" | jq -e --argjson run "$run" --arg sha "$sha" '
    .workflow_run.id==$run and .expired==false and .digest==("sha256:"+$sha)'
  gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/$artifact/zip" >"$name.zip"
  echo "$sha  $name.zip" | sha256sum -c -
  unzip -q "$name.zip" -d "inputs/$name"
  git rev-parse "${paths[@]/#/HEAD:}" HEAD:Distribution/Images/snapshot.sh | diff -u - "inputs/$name/inputs"
  if [[ $name == packages ]]; then
    grep -Fx "# revision: $revision" inputs/packages/dists/trixie-candidate/manifest.tsv
    gpgv --keyring "$PWD/inputs/packages/construction.gpg" inputs/packages/dists/trixie-candidate/InRelease
  else
    (cd "inputs/$name" && grep -Fx "$revision" revision && sha256sum -c SHA256SUMS)
  fi
done <Distribution/Images/versions
