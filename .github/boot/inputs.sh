#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs evidence
revision=1ef6488004123b0ae88779ee16b8484e36632dc4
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
fetch images 50066223646 "$revision" 17122477770 6ea958a9609c4538c3d3fbef93d22a1fe2dcdf7fffb88588a8b071a109a1c9f8 inputs
fetch images 50066223646 "$revision" 17124111190 12011b1b7d8c944b3bdf7456dc70520e6c0433dd590c0882119c5c00f2b26b4b inputs
echo "$revision 14001" >evidence/construction
echo "$GITHUB_SHA" >evidence/revision
