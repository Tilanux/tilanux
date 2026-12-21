#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=270cb5dc15753175af8f90900f3edf2c23a17da5
git merge-base --is-ancestor "$revision" HEAD
paths=(Distribution/{Images,Releases,RecoveryDeployment,Debian,Boot,LiveImage/config/includes.chroot} System Recovery LICENSES/CC-BY-SA-4.0.txt)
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
fetch images 50753374492 "$revision" 17418366108 6b90fec153651cd3c78b7017bcffe16006632d6ca8a32df135591ca6c7d118d9 inputs
fetch images 50753374492 "$revision" 17417074311 ea4c3f11902e77e637864bcf00210ffc85e52cf6b01a7fc0a3e0b662fee3c73b inputs
echo "$revision 34001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
