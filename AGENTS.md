<!-- Copyright (c) 2026 Asaad Khan. All rights reserved.
Part of Tilanux. See LICENSE and NOTICE at the repository root. -->
# Tilanux engineering

## Authority and continuation

At the start of work and after interruption or compaction, read in full
[Tilanux-System-Architecture-and-Lifecycle-Plan.md](Tilanux-System-Architecture-and-Lifecycle-Plan.md)
(technical authority), [prompt.md](prompt.md) (execution mandate), applicable
agent instructions, [tasklist.md](tasklist.md) and [TASKS.md](TASKS.md).
The mandate's historical `Task.md` is tracked here as `TASKS.md`. Keep it
strictly read-only, including its name. Use its findings and evidence only.
Its decisions, phase numbers, authorizations and completion states have expired.

Inspect the branch, HEAD, worktrees, index, local changes, source, consumers
and actual CI evidence. Preserve contributor work. Resume the unfinished
authorized phase in place. Reconcile conflicting guidance against the plan.
Material changes to the plan require explicit maintainer approval.

Follow plan §17 in order, one authorized phase at a time. Check the preceding
gate. Implement only that phase and necessary prerequisites. Integrate all
affected targets, resources, services, packages and interfaces. Verify the
applicable §§16–17 contracts, resolve failures and record evidence in
`tasklist.md`, the sole active register. Update grouped entries in place.
Commit coherent work, report per mandate §17 and **stop**. Wait for explicit
continuation. A blocked gate stays open. Continue it before advancing.

## Engineering boundaries

- Follow plan §2, local CMake conventions and `Documentation/engineering.md`.
  Preserve the desktop, public SDK and normal PAM lifecycle. Reuse working
  code, move shared capabilities below consumers and remove superseded paths
  with their dependencies. Avoid private application imports, parallel
  implementations, speculative layers and unrelated rewrites.
- Keep WindowServer independent of composition. DesktopShell and RecoveryShell
  have separate owners. Recovery must run without the installed system.
  Prove separation through links, packages, units and boot. SetupAssistant
  belongs to the installed system. Share one installation engine across
  policies and one Recovery deployment implementation with APT maintenance.
- Use native C++20, RAII, explicit lifetimes, typed operations and errors,
  checked arithmetic and bounded inputs. Keep I/O off UI threads. Coordinate
  cancellation, callbacks, concurrency, durable state and teardown.
- Privileged code validates callers, intent, authenticated artifacts, capacity,
  device and mount identity, ownership and current consent before writes.
  Protect the running source, foreign partitions and EFI, and the last usable
  Recovery. Preservation failure must never trigger erasure. Clean reinstall
  needs separate confirmation. Fail closed on missing mounts or trust errors.
  Respect encryption and authentication. Keep secrets out of logs and artifacts.
- Follow LICENSE, NOTICE, per-file and package copyright and plan §14.3.
  Credit original Tilanux work to Asaad Khan where required. Verify upstream
  provenance and redistribution rights. Retain attribution, licenses, notices
  and corresponding source obligations. Use original or licensed assets.

## Evidence and delivery

Use existing GitHub Actions for required builds and OS integration. Inspect
triggers, permissions and publication effects first. Use disposable isolated
disks, firmware variables and test keys. Never modify real host storage or boot
configuration. Exercise actual success, refusal and interruption paths. Do not
repeat settled feasibility studies or substitute mocks for integration.
Record revisions, environment, runs, artifacts, results, skips, hardware limits
and blockers. Historical passes cannot certify changed code.

Preserve `lifecycle/reconstruction` and history. Keep repository instructions,
plans and registers out of product payloads. No history rewrite, force push,
merge into main, publication, promotion or public release without explicit
authorization. Delivery automation belongs to Phase 9.
