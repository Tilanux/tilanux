#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs tree evidence
revision=16448d8a4948492c58a54466ad3f1f9895d72730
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
fetch images 49885099624 "$revision" 17038764184 bd115c9991f7eabca7b30252686d98006d9e737bdb9ae6320c17812458cd92f0 inputs
fetch images 49885099624 "$revision" 17040787272 ae72a96102050d339fc87595d2aa0c31e24444552e23cc5b4314f6509c269ba3 inputs
read -r role workflow run artifact commit digest < <(grep '^tree ' Distribution/Images/versions)
fetch "$workflow" "$run" "$commit" "$artifact" "$digest" tree
(cd tree && sha256sum -c SHA256SUMS)
cmp tree/SHA256SUMS inputs/tree.SHA256SUMS
echo "$GITHUB_SHA" > evidence/revision
