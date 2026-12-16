#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Docker verifies the same pinned Debian manifest on every registry.
set -euo pipefail
digest=sha256:8aa5a7bf5a1955bddbe7d74fcdd0b91ab30e74362a8b73af672b0481b35b44a0
for repository in debian mirror.gcr.io/library/debian public.ecr.aws/docker/library/debian; do
  if docker pull "$repository@$digest" >&2; then
    echo "$repository@$digest"
    exit 0
  fi
done
exit 1
