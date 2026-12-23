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

- The workstation lacks CMake, Clang, Cppcheck, QEMU and `/dev/kvm`, and has 4 CPUs and 3 GB RAM. Run builds, and any optional test or VM runs, by dispatching the GitHub Actions workflows (`components.yml`, `build.yml`, `live-iso.yml`, `candidate-vm.yml`) on the integration branch with `gh`. Then inspect logs and artifacts.
- Do not rebuild the ISO for small internal changes. Reuse an artifact only when its provenance matches the commit under test.

## Storage and security safety

- Destructive tests use only explicitly designated disposable virtual disks or isolated fixtures. Never select or modify a host physical disk.
- The installation service validates every request independently, revalidates identity and layout immediately before writes, protects the installation medium, protected partitions and unrelated disks, respects locks and reservations, and reports partial state truthfully. It never claims a rollback that does not exist.
- Do not add passwordless shortcuts, global polkit exceptions, authentication bypasses or a root graphical installer. Live-only behavior stays on the installation medium.
- Uncertain installation state never permits a new destructive operation or an unsafe session termination.

## Verification standards

- Scope (maintainer decision): implementation tasks add no new test suites, property tests, fuzz targets, static-analysis or sanitizer infrastructure. Exception: shared account validation tests and account creation regression tests for the installer and System Settings (Requirement 4.12).
- Keep existing tests valid. Update their source references when files move, and update expectations only where they encode superseded behavior. Do not delete or weaken existing tests to get a pass.
- The mandatory final check is a full build of every component through the components workflow, plus packaging preflight. Fix the underlying cause of every build error.
- Existing test suites, lifecycle stress testing and candidate ISO VM verification are optional and run only on request.
- Classify every reported case as passed, failed, skipped or unverified. Report anything not run as unverified. Never fabricate hardware evidence, and never claim the system is bug-free.
