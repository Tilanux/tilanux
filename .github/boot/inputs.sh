#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=7b81cf6882ba3ccc414b92eb648dfb4abbb9e4b8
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
fetch images 50816855538 "$revision" 17444228308 0dbcd10bee7f06130fddda458b310f5def30c83db41e58817a973394b2fdce83 inputs
fetch images 50816855538 "$revision" 17445246732 aad18ceadd92ed0268200b59c2ce55ac5ed4c94b69660ca237e30b3f9cba522f inputs
echo "$revision 36001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
