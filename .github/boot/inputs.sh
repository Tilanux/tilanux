#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs tree evidence
revision=9a9fdd72203b41456578b716cb4acaffe6b37966
git merge-base --is-ancestor "$revision" HEAD
# The disk fixture uses the accepted G1 tree until the updated settings package passes construction.
git diff --exit-code "$revision" 7d2e0735 -- Distribution/{Images,Kernel,Debian,Boot/Plymouth} System
git diff --exit-code 9cfda9f1 HEAD -- Distribution/{Images,Kernel,Debian,Boot/Plymouth} System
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
fetch images 49795913457 "$revision" 16998479718 978daecbc5862815bc95229ed0fd23877e21b5dadc4fa61afaa2e30983eda748 inputs
fetch images 49795913457 "$revision" 16996594609 487c556a69b6a8b02926fcdfa29757bb34c57ec0ca884a3c5c8d7981741167df inputs
read -r role workflow run artifact commit digest < <(grep '^tree ' Distribution/Images/versions)
fetch "$workflow" "$run" "$commit" "$artifact" "$digest" tree
(cd tree && sha256sum -c SHA256SUMS)
cmp tree/SHA256SUMS inputs/tree.SHA256SUMS
echo "$GITHUB_SHA" > evidence/revision
