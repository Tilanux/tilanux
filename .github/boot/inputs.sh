#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=5a302c7fe03266880575da74f82a3e90ba63bfb6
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
fetch images 50010920993 "$revision" 17096106722 393feffb71d01f41010c9b4f5462041481208b643e27bb45125f20a5782d28f9 inputs
fetch images 50010920993 "$revision" 17096452640 99a8e6874a24b86d0fc5b4ea67f52014083e286ca374950b23fee5946b03b464 inputs
echo "$revision 11001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
