<!-- Copyright (c) 2026 Asaad Khan. All rights reserved. See LICENSE and NOTICE. -->
# Tilanux engineering

## Start and resume

At the beginning of each implementation session and after interruption or context
compaction, locate and read this file, applicable nested instructions and **all**
of the following files at the repository root. They do not load automatically.

- `Tilanux-Boot-Installation-Recovery-Update-Architecture.md`
- `prompt.md`
- `TASKS.md`

Inspect Git status, branch, HEAD, worktrees, current code, consumers, CI and
artifacts. Reconcile prior work with evidence. Resume unfinished work without
resetting the checkout or losing contributor changes. A summary or checkbox
cannot establish acceptance.

Within environment and safety boundaries, follow current owner instructions,
then the owner-approved architecture for technical requirements, the mandate
for execution and verification, compatible agent instructions, validated
decisions, task order and finally supplementary plans including Kiro. Report
genuine conflicts. Never rewrite the specification to fit the implementation.
Keep all four control files out of packages, images, deployments, media,
website and binary artifacts.

Execute only the single explicitly authorized phase. Confirm its prerequisite
gate, track dependencies, dispositions, actual evidence, limitations and
blockers in TASKS.md. Fix failures at their source, verify and commit coherent
milestones. Report per prompt §67 and **stop**. No advance or preliminary work
without explicit owner authorization. “Continue to the next phase” resumes a
blocked or interrupted phase first. Carry forward all outstanding checks.

## Engineering

- Follow Documentation/engineering.md, component contracts and existing CMake,
  namespace, naming, header/source, formatting, logging and test conventions.
  Use English and concise comments on non-obvious invariants. Use C++20 for
  native code, Foundation, typed D-Bus, SystemServices and TilanuxUI. Preserve
  WindowServer, embedded SystemUIServer, LoginWindow, applications, SDK,
  accessibility, branding and acceleration. Keep shell/Python to appropriate
  construction and verification work.
- Preserve, reuse, simplify, refactor, rewrite unsuitable code, then remove
  superseded paths after migrating consumers. One owner per responsibility.
  Avoid speculative layers, parallel authorities, unrelated redesigns and
  scope additions. Observe architecture §§7–9 and 55. Prove G0 before any
  dependent production work.
- Prefer const values, RAII and unique ownership. Justify shared lifetimes,
  guard borrowed references and callbacks, avoid cycles. Release every
  resource on partial failure, cancellation and teardown. Check arithmetic,
  conversions, bounds, initialization, geometry, parsing and allocation.
- Keep UI loops responsive. Bound worker lifetimes, queues, I/O, streaming,
  retries and storage. Handle disconnects, stale results and shutdown.
  Serialize conflicting operations. Use stable IDs, typed transitions,
  durable checkpoints and real disk/boot reconciliation. Propagate specific
  errors, verify completion and report actual progress. Never mask failures.
- Validate caller, authorization, plan, topology and current state in the
  privileged service. Use narrow typed operations and explicit argument
  vectors. Protect credentials, encryption, identities, user data, shared
  EFI paths, foreign systems and last usable recovery. Confirm destructive
  scope and revalidate immediately before mutation. Test only on disposable
  isolated disks. Never change the development host's storage or boot.
- Separate firmware, release, runtime integrity, channel and local trust.
  Fail closed. Keep private keys and secrets out of code, logs, clients and
  untrusted jobs. No authentication shortcuts or unverified activation.
- Read LICENSE, NOTICE, Documentation/{COPYRIGHT,LICENSING,PROVENANCE}.md
  and package copyright. Credit original work to Asaad Khan with the correct
  year and repository notice. Retain upstream authors, SPDX, license texts,
  modification notices, compatible terms and corresponding source. No agent
  branding or invented attribution. Prefer maintained upstream tools. Pin
  and verify provenance, licensing, actual trixie versions and capabilities,
  dependencies and reproducible acquisition. Justify patches and vendoring.

## Verification and delivery

Use GitHub Actions for builds, packages, images and system integration.
Preserve manifest ordering, fingerprints, caches, signing, exact publication
checks and independent SDK verification. Check triggers and permissions before
pushing. Isolate test signing and candidates from production. Exercise real
services, negative cases and recovery from interruption. Use actual OVMF
media and disk boots with isolated variables for firmware evidence. Separate
static review, component, package, VM and owner hardware results. Record
skips and failures honestly. Critical failures block integration.

Work on a dedicated reconstruction branch. Keep main intact. Use configured
Git identity and concise English commits. Push required candidate changes
for CI. No destructive cleanup, force pushes, secrets, personal paths, build
caches or disks in Git. No merge, public OS release, production signing,
promotion or client channel switch without separate owner authorization.
