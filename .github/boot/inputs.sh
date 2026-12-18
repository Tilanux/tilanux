#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=6e3a56abcff604aee1ea477ef58d1d8df3de2f3c
git merge-base --is-ancestor "$revision" HEAD
paths=(Distribution/{Images,Releases,RecoveryDeployment,Debian,Boot/Plymouth,LiveImage/config/includes.chroot} System Recovery LICENSES/CC-BY-SA-4.0.txt)
if [[ ${COMPONENT_ONLY:-false} == true ]]; then
    paths+=(':(exclude)Recovery/Installation' ':(exclude)Distribution/RecoveryDeployment' ':(exclude)Distribution/Releases/native')
    echo "Installer component test on candidate $revision. Full image gate outstanding." >evidence/component
fi
git diff --exit-code "$revision" HEAD -- "${paths[@]}"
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
  unlink "$artifact.zip"
}
fetch images 50242103243 "$revision" 17202298596 18ffe34118d696e46183116ac23d962e1626ab3b11302ead0ab9c3721ca128e2 inputs
fetch images 50242103243 "$revision" 17202154659 b25b9567b2e2b5b36578583f2a7fd612196e3d257ba03f3a500b6018ff59927e inputs
echo "$revision 28001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
