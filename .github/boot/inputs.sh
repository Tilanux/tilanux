#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=f472315fce1ec4e129416b316cd7f5d5934ffe15
git merge-base --is-ancestor "$revision" HEAD
git diff --exit-code "$revision" HEAD -- Distribution/{Images,Releases,Debian,Boot/Plymouth,LiveImage/config/includes.chroot} System Recovery LICENSES/CC-BY-SA-4.0.txt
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
fetch images 50134206088 "$revision" 17153474412 9b7eaf60f603ed7161362d944e41a8e6fbc35d4403f170643ddc7a33fb4f462f inputs
fetch images 50134206088 "$revision" 17151584891 bc4073361d753407dc4e642bfbd05ae8a81afd98d1ef119706c930d0267d0892 inputs
echo "$revision 18001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
