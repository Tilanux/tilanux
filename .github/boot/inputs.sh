#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=798e03fdd791f353fecbd3fa06f887bc9d948bcc
git merge-base --is-ancestor "$revision" HEAD
git diff --exit-code "$revision" HEAD -- Distribution/{Images,Releases,Debian,Installer,Boot/Plymouth,LiveImage/config/includes.chroot} System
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
fetch images 50015466724 "$revision" 17098290947 f4c54d04d0fcef9d662d44bb3d8a8ef31ce46e1bc78feb1ebd51fe491d73f405 inputs
fetch images 50015466724 "$revision" 17099045218 e9f898c0bb6bd7a796df0adf3edcc44113c51aa3743f852f5ef563c32df1abec inputs
echo "$revision 12001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
