#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir inputs tree evidence
revision=0a1741b23d7dad7c8ba73b937aaa2961aa648c3c
git merge-base --is-ancestor "$revision" HEAD
# Keep the pre-presentation fixture pinned for disk fault testing while the
# new WindowServer artifact builds. It cannot certify graphical readiness.
git diff --exit-code 87448a14 HEAD -- Distribution/{Images,Kernel,Debian,Boot/Plymouth} System
git diff --exit-code "$revision" e72da1c1 -- Distribution/{Images,Kernel,Debian,Boot/Plymouth} System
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
fetch images 49807651900 "$revision" 17005028594 b3c47dcb47846a76077a501d2b71ba08f65ffeff1468f7c099557e33304ecde9 inputs
fetch images 49807651900 "$revision" 17005268620 d8006b4e135a19514bdd1df8e5418bca632add8fa57d8c2e8323a5949eef8d16 inputs
read -r role workflow run artifact commit digest < <(grep '^tree ' Distribution/Images/versions)
fetch "$workflow" "$run" "$commit" "$artifact" "$digest" tree
(cd tree && sha256sum -c SHA256SUMS)
cmp tree/SHA256SUMS inputs/tree.SHA256SUMS
echo "$GITHUB_SHA" > evidence/revision
