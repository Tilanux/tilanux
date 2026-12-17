#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=379e17a753813229581c125aa9740936f81f9775
git merge-base --is-ancestor "$revision" HEAD
git diff --exit-code "$revision" HEAD -- Distribution/{Images,Releases,RecoveryDeployment,Debian,Boot/Plymouth,LiveImage/config/includes.chroot} System Recovery LICENSES/CC-BY-SA-4.0.txt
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
fetch images 50140816647 "$revision" 17156534633 ab70585ff320d024dffd9d48e12f059c709dd975564567885894a9738ef8d892 inputs
fetch images 50140816647 "$revision" 17157985689 51380f547d84e17839e89fe31fc8e885196350a737a45008b4b0184cdca5430d inputs
echo "$revision 19001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
