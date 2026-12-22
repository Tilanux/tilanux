---
inclusion: always
---

# Verification, safety and completion

## Git and publication

- Work only on `integration/installer-shell`. Make meaningful commits and push without force.
- Never rewrite unrelated history, merge into `main`, publish production packages, tag, or create a public release without explicit authorization.
- Stage files by name. Never stage the pre-existing unstaged deletions (`.gitignore`, `.github/FUNDING.yml`, `build.yml`, `live-iso.yml`, `release.yml`, `smoke-test.yml`, `website.yml`) unless the user asks.
- Candidate packages, test repositories, test ISOs and verification artifacts are authorized. Production deploy and snapshot publication stay restricted to `main`. Never weaken origin, signature, checksum or source-revision checks.

## Execution environment

- The workstation lacks CMake, Clang, Cppcheck, QEMU and `/dev/kvm`, and has 4 CPUs and 3 GB RAM. Run builds, tests, analysis, sanitizers, fuzzing and VM scenarios by dispatching the GitHub Actions workflows (`components.yml`, `diagnostics.yml`, `build.yml`, `live-iso.yml`, `candidate-vm.yml`) on the integration branch with `gh`. Then inspect logs and artifacts.
- Do not rebuild the ISO for small internal changes. Reuse an artifact only when its provenance matches the commit under test.

## Storage and security safety

- Destructive tests use only explicitly designated disposable virtual disks or isolated fixtures. Never select or modify a host physical disk.
- The installation service validates every request independently, revalidates identity and layout immediately before writes, protects the installation medium, protected partitions and unrelated disks, respects locks and reservations, and reports partial state truthfully. It never claims a rollback that does not exist.
- Do not add passwordless shortcuts, global polkit exceptions, authentication bypasses or a root graphical installer. Live-only behavior stays on the installation medium.
- Uncertain installation state never permits a new destructive operation or an unsafe session termination.

## Verification standards

- A task is complete only when its intended tests actually ran and passed. A successful configure, compile, package, ISO build, screenshot or single crash-free run is not enough.
- Fix the underlying defect and add regression coverage. Do not weaken assertions, disable tests, globally suppress diagnostics or sanitizer reports, exclude files without justification, add delays, or wrap undefined behavior in handlers.
- Static analysis is measured against the `e8783bbd` baseline. Report new findings separately and use correctness-relevant checks only.
- Run ASan+UBSan (with LSan) and TSan separately. Report coverage only for code that was instrumented and executed. Never ship instrumented packages.
- Fuzz targets use in-memory inputs only. Commit reproducers as fixtures.
- Shell lifecycle verification includes at least 20 bidirectional transitions with resource-growth monitoring.
- VM verification uses the normally built candidate ISO from the exact commit. Process continuity is proven from guest-side identifiers, not screenshots.
- Classify every reported case as passed, failed, skipped or unverified. Never fabricate hardware evidence, and never claim the system is bug-free. List the remaining physical-hardware checks explicitly.
