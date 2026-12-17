#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=519405a928f8a6c021d3578fe06be7f67758918d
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
fetch images 50018721414 "$revision" 17100181072 2abf03902fc3153414dd838b9c741463fd84a30ccbd8b7f64a93b9cd4fe3ba80 inputs
fetch images 50018721414 "$revision" 17099232523 e652f6d52098897751c7659fd87d6a6e98026884753937b5645cb39c19cf5a85 inputs
echo "$revision 13001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
