#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=efc1d3c646f3515c120eff64ad156d8e8c98eac2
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
fetch images 50248781603 "$revision" 17206200744 7aa6788f524405141e05abd3ce64c99dd32320b0e8762e070d45067aa0624df6 inputs
fetch images 50248781603 "$revision" 17206160918 1d8e08192ba8a50d1ab4430794992a6faff9e920cb439dbee5c62fd8a0d1b350 inputs
echo "$revision 29001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
