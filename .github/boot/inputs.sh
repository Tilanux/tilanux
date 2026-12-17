#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=e34f692ec8328a6ac56d1744892da2e134bb20c7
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
fetch images 50163921053 "$revision" 17168411902 c5d6cb255b27f82efe47ae9420a91c170bf8c0fb8348b4d2c43c542db5d6a8f8 inputs
fetch images 50163921053 "$revision" 17168059221 f300e8d398a8ce561a5f98b14f175c6ea1284fbeb5ffdc4d7cf179632fb1edff inputs
echo "$revision 23001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
