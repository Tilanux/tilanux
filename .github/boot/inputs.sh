#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs tree evidence
revision=9b31b25f55dbb8611c0b52844fe4052b3e4cb1c0
git merge-base --is-ancestor "$revision" HEAD
git diff --exit-code "$revision" HEAD -- Distribution/{Images,Kernel,Debian,Installer,Boot/Plymouth} System
fetch() {
  local workflow=$1 run=$2 sha=$3 artifact=$4 digest=$5 destination=$6
  local api="repos/$GITHUB_REPOSITORY/actions"
  gh api "$api/runs/$run" | jq -e --arg sha "$sha" --arg workflow "$workflow" '
    .head_branch=="lifecycle/reconstruction" and .head_sha==$sha and .event=="push"
    and .conclusion=="success" and .path==(".github/workflows/"+$workflow+".yml")'
  gh api "$api/artifacts/$artifact" | jq -e --argjson run "$run" --arg digest "$digest" '
    .workflow_run.id==$run and .expired==false and .digest==("sha256:"+$digest)'
  gh api "$api/artifacts/$artifact/zip" > "$artifact.zip"
  echo "$digest  $artifact.zip" | sha256sum -c -
  unzip -qn "$artifact.zip" -d "$destination"
}
fetch images 49876785996 "$revision" 17037631034 6c915590a23b489d4709e793149fe991f13ccb41699141faa1fa5eb97599b0d8 inputs
fetch images 49876785996 "$revision" 17037441428 9916073edfa647b73f2607cdc0d864e061f8c45ad6b73679b9ea60d4225338da inputs
read -r role workflow run artifact commit digest < <(grep '^tree ' Distribution/Images/versions)
fetch "$workflow" "$run" "$commit" "$artifact" "$digest" tree
(cd tree && sha256sum -c SHA256SUMS)
cmp tree/SHA256SUMS inputs/tree.SHA256SUMS
echo "$GITHUB_SHA" > evidence/revision
