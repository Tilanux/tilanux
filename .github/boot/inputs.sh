#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs tree evidence
revision=1e449dcdd5d8501c33fd5270deba798af8e01e1e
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
fetch images 49828420968 "$revision" 17015821085 3f4d314f197045d492ac3323e4f34215783f8a24b8873f5f0e6ec88fd0e29d77 inputs
fetch images 49828420968 "$revision" 17015403220 d75da42cb5321973997cd53076800a1676ba20ad544c658a49e608ddfa50c640 inputs
read -r role workflow run artifact commit digest < <(grep '^tree ' Distribution/Images/versions)
fetch "$workflow" "$run" "$commit" "$artifact" "$digest" tree
(cd tree && sha256sum -c SHA256SUMS)
cmp tree/SHA256SUMS inputs/tree.SHA256SUMS
echo "$GITHUB_SHA" > evidence/revision
