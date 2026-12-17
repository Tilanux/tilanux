#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=87d7936b88eb693f021eb7d0f57077d4d4bcf06a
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
fetch images 50120889547 "$revision" 17148104529 e0f9b7757261553b4432e2b9c70c89b76a2913c1d8e82046cdbe67d2b1fcb656 inputs
fetch images 50120889547 "$revision" 17148126530 880eb641796d22f2cc03218b369ae9410a9a10beb310f1839f7e86c300cc4df5 inputs
echo "$revision 17001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
