# Implementation Plan: Installer Shell Integration

## Overview

Three task groups, in order: (1) source organization and responsibility boundaries, (2) installer shell integration, functional completion and installed-system isolation, (3) comprehensive verification, defect correction and candidate delivery. Work happens on `integration/installer-shell`, starting from `e8783bbd`. Builds, analysis, sanitizers and VM runs execute through GitHub Actions dispatched on the integration branch, because the workstation lacks CMake, Clang, Cppcheck, QEMU and KVM. Every subtask ends with focused verification and a meaningful commit. Pre-existing unstaged deletions in the working tree are never staged. The approved mandate, `requirements.md` and `design.md` are authoritative over `plan/*.txt`.

## Tasks

- [ ] 1. Source organization and responsibility boundaries
  - [-] 1.1 Establish steering, plan supersession, diagnostics baseline and relocation build support
    - Commit `.kiro/steering` and this spec. Prepend supersession notices to `plan/implementation.txt`, `plan/design.txt`, `plan/tasks.txt` and `plan/rules.txt`, naming the withdrawn behaviors (ordinary desktop installer window, quitting after Try Tilanux, Utilities dropdown, Quit Installer).
    - Add dispatch-only `.github/workflows/diagnostics.yml`: compile databases through `Developer/Tools/build.sh`, Clang-Tidy with Clang Static Analyzer and correctness check sets, Cppcheck, GCC `-fanalyzer`, ASan+UBSan and TSan jobs using `--sanitize`, and libFuzzer jobs. Failures are reported as failing results.
    - Dispatch it on the unchanged tree (`e8783bbd`) and store the baseline findings as a workflow artifact for later delta comparison.
    - Extend the component manifest format to `dir[,dir…]` in `debian/build.sh`, `libversion.sh`, `fingerprint.sh`, `preflight.sh` and the components workflow resolver. The archive keeps repository-relative paths, and the fingerprint covers every listed directory. Add example tests for single- and multi-directory entries.
    - Add the TilanuxUI explicit header map that stages `ui/*.h` in the build tree and installs it at unchanged SDK paths. Add `librapidcheck-dev` as a test-only build dependency where property tests are added.
    - _Requirements: 1.1, 1.4, 3.3, 20.1, 20.2, 20.3, 20.5, 21.1_

  - [ ] 1.2 Relocate `System/Library` into the target system branches with history
    - Use `git mv` into `System/Frameworks`, `System/Graphics` (`Compositor`, `CoreGraphics`), `System/Shells`, `System/Services` (`Session`, `DisplayManager`, `FileServices`, `DesktopPortals`, `ComputerUse`), `System/Protocols`, `System/Compatibility` and `System/Resources`, following the design table. Remove `System/Library`.
    - Update CMake roots and relative paths, Debian manifest and packaging, Skia cache and third-party paths, translation extraction, resource installation, Developer/Tools, workflows, test fixtures, SDK examples and documentation in the same change.
    - Preserve every copyright, SPDX and upstream notice. Add a check that compares each moved file's header with its original blob.
    - Verify that `git log --follow` works, that packaging preflight passes, and that `dpkg -c` package contents and the installed header list equal the baseline.
    - _Requirements: 1.2, 2.1, 2.2, 2.9, 3.1, 3.2, 3.4_

  - [ ] 1.3 Organize compositor and shell components by ownership
    - Split the former `SystemUIServer/shell` into the `System/Shells` components: Hosting, Composition, Desktop, Installation, Menus, SystemIndicators, Wallpaper, Notifications, Clipboard, ApplicationTracking, ScreenCapture, AuthorizationPrompts, OnScreenDisplay, NotResponding and SecurePresentation. Redistribute `shell/common` to its owners and remove it.
    - Rename vague compositor groups (`core`, `embedded`) after their contents. Move shell construction and accelerator targets out of `CompositorShell` into `Shells/Composition`. Rename static library targets per component, with no behavior change.
    - Add an include-graph check: no shell includes another presentation's private headers, and compositor internals include no installation code. Run the compositor and shell GPU suites through the components workflow.
    - _Requirements: 2.3, 2.4, 2.6, 2.7, 5.1, 5.2, 5.3, 5.4_

  - [ ] 1.4 Correct framework, service and application responsibilities
    - Split `BlockDeviceLock.h` into disk locking and `LiveSessionReservation.h` over one locking primitive, and migrate the Disk Utility, Session and installer consumers. Group TilanuxUI sources by responsibility through the header map, and move `src/wayland` to `platform`.
    - Name SystemServices `SystemConfiguration` domains, keeping exported targets and include paths. Rename `CoreServices` after its system-information contents. Extract shared account validation into `Accounts` and shared storage identity, description and capacity into `Storage`, limited to the logic that the installer, Disk Utility and Files actually share.
    - Organize Session service sources by responsibility within their existing processes. In Files, separate desktop-surface ownership from browsing. In Disk Utility, separate discovery, planning, execution and presentation. Make System Settings consume the shared clients. Preserve the Terminal engine. Review the remaining applications and change them only where justified.
    - Run the affected component suites and the independent SDK client verification.
    - _Requirements: 2.5, 2.8, 3.5, 3.6, 4.1, 4.2, 4.3, 4.4, 4.5, 4.6, 15.6_

  - [ ] 1.5 Organize the installer application and installation service
    - Restructure `Distribution/Installer` into `application/`, `contracts/`, `service/`, `data/`, `po/` and `tests/`. Rename `Backend` to `InstallationClient`. Extract `InstallationWorkflow`, `DestinationDiscovery`, `LanguageConfiguration` and `RegionalConfiguration` from the window.
    - Decompose `InstallJob` into the named service units (`InstallationExecution`, `TargetPreparation`, `PartitionCreation`, `TargetMounts`, `SystemImageExtraction`, `TargetConfiguration`, `AccountCreation`, `LivePackageRemoval`, `BootloaderInstallation`, `InitramfsGeneration`), with direct orchestration and unchanged semantics. Rename `Disks`, `Layout`, `Plan` and `KeepAwake` after their responsibilities.
    - Update CMake, translations (`.pot` regenerated, existing translations preserved), packaging install paths and tests. Run the installer, plan, partitioning and keep-awake suites.
    - _Requirements: 6.1, 6.2, 6.3, 6.4, 6.5_

  - [ ] 1.6 Write property test for account suggestions
    - **Property 9: Account suggestions are valid**
    - **Validates: Requirements 4.5**

  - [ ] 1.7 Write property test for request and layout encoding
    - **Property 6: Request and layout encoding round trip**
    - **Validates: Requirements 16.1, 22.1**

  - [ ] 1.8 Write property test for partition plan safety
    - **Property 7: Partition plan safety**
    - **Validates: Requirements 16.2, 16.3, 16.5**

  - [ ] 1.9 Write property test for live package selection
    - **Property 8: Live package selection is exact**
    - **Validates: Requirements 17.2**

  - [ ] 1.10 Checkpoint - source organization verified
    - Build every component and run every component suite through the components workflow on the integration branch, along with the SDK verification. Compare the diagnostics delta against the baseline and fix the defects the reorganization introduced. Confirm unchanged package names, executables, identifiers, D-Bus names, headers and CMake exports. Ask the user if questions arise.
    - _Requirements: 2.8, 3.2, 3.6, 23.1_

- [ ] 2. Installer shell integration, functional completion and installed-system isolation
  - [ ] 2.1 Add Window_Manager presentation scope and utility stack mechanics
    - Add `PresentationScope` on windows and an active scope on `WindowManager`, using an independent visibility flag. Filter hit testing, focus, activation, MRU, switcher, overview, task lists and window menus. Refuse activation from out-of-scope windows. Children inherit their parent's scope. Assign System scope to System_Surfaces by their trusted roles.
    - Add utility stack mechanics: token-based membership recorded through the shell activation tokens, the `placeUtility` placement function, stacking above the installer, move and minimize disabled, resize and maximize limited to the work area, focus return on close, and release of the constraints on Desktop commit.
    - Add unit and example tests with the existing headless WindowManager fixtures.
    - _Requirements: 11.2, 12.1, 12.2, 12.3, 12.4, 12.5, 15.1, 15.2, 15.3, 15.5_

  - [ ] 2.2 Write property test for presentation scope
    - **Property 3: Presentation scope invariant and round trip**
    - **Validates: Requirements 11.2, 12.1, 12.2, 12.3, 12.4**

  - [ ] 2.3 Write property test for utility stack trust
    - **Property 4: Utility stack membership requires trusted activation**
    - **Validates: Requirements 12.5**

  - [ ] 2.4 Write property test for utility placement and focus
    - **Property 5: Utility stack placement and focus**
    - **Validates: Requirements 15.1, 15.3**

  - [ ] 2.5 Implement reversible shell compositions and ShellTransition
    - Implement the `PresentationTransition` model and `ShellTransition` (generations, joined waiters, failure deadline used only for failure detection, the commit order from the design, deferred retirement).
    - Build `InstallationPresentation` (installer association with a PID start-time guard, installation menu commands, static wallpaper policy, recovery surface, `launchUtility`) and `DesktopPresentation` (Dock, Launchpad, clipboard picker, notification UI, desktop commands, Files surface request, readiness) with explicit prepare, commit and retire.
    - Keep the shared components in `ShellComposition` and move clipboard history storage there. Make `MenuBarWindow::setConfiguration` bidirectional and replace `AppMenusModel::setInstallation` with contextual command sets: no Utilities dropdown, a direct Terminal heading, Window limited to installation windows, Try Tilanux, Restart and Shut Down disabled unless the job is idle.
    - Route accelerators through `ShellComposition` and remove the captured `DesktopShell*`. Extend `org.tilanux.LiveShell` per the design, and remove `desktopActive`. Derive `JobState` from the service, adding a read-only `State` property only if `Running` cannot represent authorization.
    - Verify that no flash, duplicate bar, stale work area or wallpaper re-decode occurs, using captures and counters.
    - _Requirements: 5.5, 7.1, 7.2, 7.3, 7.4, 8.1, 8.2, 8.3, 8.4, 8.5, 8.6, 8.7, 8.8, 9.2, 9.4, 9.5, 9.6, 9.7, 10.2, 10.3, 11.3, 11.4, 11.5, 13.1, 13.2, 13.3, 13.4, 14.1, 14.2, 14.3, 14.4, 14.5, 14.7, 18.1, 19.1, 19.2, 19.3, 19.4_

  - [ ] 2.6 Write property test for the transition model
    - **Property 1: Transition model safety**
    - **Validates: Requirements 5.5, 8.1, 8.3, 8.4, 8.5, 8.6, 8.7, 9.2, 9.7, 18.5**

  - [ ] 2.7 Integrate the installer application with reversible presentation
    - Converge all activation routes in `Main.cpp` on `requestInstallation()`, through the existing `org.tilanux.InstallerWindow` single instance. Remove `openLive` and the ordinary-window mode. On non-live systems, exit with a clear message.
    - Implement `InstallationWorkflow::restore`, the handling of `InstallationRequested` and `installationPrepared` after a frame commit, a storage refresh on restore, and the Result page after success.
    - In `tryDesktop`, confirm before abandoning configured choices and keep the process alive on success. Remove Quit Installer from the menu. Make Ctrl+Q and Ctrl+W follow the state-specific behavior. Launch Disk Utility through `launchUtility`, with failure alerts. Clear credentials on restore and on leaving the workflow.
    - Update the installer window tests and captures.
    - _Requirements: 9.1, 9.3, 10.1, 10.4, 10.5, 10.6, 10.7, 11.1, 11.6, 14.6, 15.4, 15.7, 18.5_

  - [ ] 2.8 Write property test for workflow restore
    - **Property 2: Workflow restore discards sensitive state**
    - **Validates: Requirements 10.5, 10.7**

  - [ ] 2.9 Harden the installation engine and isolate the installed system
    - In the Installation_Service: revalidate destination identity and layout immediately before destructive stages; use overflow-checked geometry arithmetic; check every subprocess exit status; give mounts, inhibitors and reservations RAII ownership; report partial target state truthfully; report success only after the final sync; enforce lock and reservation conflicts before writes.
    - Audit and correct isolation. The `tilanux-installer` package contents (executables, launchers, autostart entries, D-Bus activation files, systemd units, polkit policy) must be purged from the target. Live-config overlay writes must be confined to the live system. `/usr/lib/live`, the medium APT list and installation state and credentials must be removed. The LiveShell object must be absent without `/run/live/medium`. Shared packages must be retained.
    - Add fault-injection tests for each failing stage, plus example tests for locks, reservations and refusal of session termination during a job.
    - _Requirements: 16.1, 16.2, 16.3, 16.4, 16.5, 16.6, 16.7, 17.1, 17.2, 17.3, 17.4, 17.5, 18.2, 18.3, 18.4, 18.6, 19.5, 19.6_

  - [ ] 2.10 Extend shell lifecycle integration and stress tests
    - Update the existing handoff test so that desktop relaunch requires restoration of the installation presentation.
    - Add GPU shell tests for every Requirement 23.2 case, with post-transition assertions on input acceptance, disconnected shortcuts and callbacks, work areas and installation privileges.
    - Add a 20-cycle bidirectional stress test under ASan+UBSan. It samples memory, file descriptors, threads, embedded and Wayland surfaces, subscriptions, timers, shortcuts, D-Bus names, work areas and graphics resources after warm-up, and fails on unbounded growth.
    - Add example tests for menu command sets and for quit and close behavior per state.
    - _Requirements: 14.1, 14.2, 14.3, 14.6, 23.2, 23.3, 23.4, 23.5, 23.6_

  - [ ] 2.11 Checkpoint - reversible presentation verified
    - Run all component, GPU shell and installer suites, and the installed-desktop startup suite, through the components and diagnostics workflows. Confirm that installed-system startup is unaffected and that the diagnostics delta is clean. Ask the user if questions arise.
    - _Requirements: 7.1, 17.5, 23.1_

- [ ] 3. Comprehensive verification, defect correction and candidate delivery
  - [ ] 3.1 Run static analysis and correct defects
    - Run Clang-Tidy with Clang Static Analyzer, Cppcheck, GCC `-fanalyzer` and the GCC and Clang warning builds over the affected components and their relevant dependencies. Triage findings against the baseline, correct credible in-scope defects with regression tests, and document justified exclusions individually.
    - _Requirements: 19.5, 19.6, 20.1, 20.2, 20.3, 20.4, 20.5_

  - [ ] 3.2 Run sanitizer and fuzzing campaigns and correct defects
    - Run ASan+UBSan with LSan, and TSan separately, over the compositor, shells, installer, Session, storage and framework suites and the lifecycle tests.
    - Review `Developer/Tools/lsan-suppressions` so each entry stays narrowly scoped and documented.
    - Run the libFuzzer targets for request decoding, layout and plan validation, sfdisk and lsblk parsing, D-Bus variant conversion, settings and property-list parsing, desktop entry parsing and the existing protocol fuzzer. Commit corpora and reproducers as fixtures, with regression tests for each defect. Use Valgrind and GDB for targeted investigation.
    - _Requirements: 21.1, 21.2, 21.3, 21.4, 21.5, 22.1, 22.2, 22.3_

  - [ ] 3.3 Adapt candidate pipelines and extend VM verification
    - In `candidate-vm.yml`, accept ISO runs whose `head_sha` equals the dispatched commit and whose branch equals the dispatched ref. Keep the checksum, provenance and signature checks.
    - Make the build and live-iso workflows produce integration-branch candidates as signed test repositories and test ISOs, with production deploy and snapshot publication restricted to `main`.
    - In `boot.py`, separate the firmware and partitioning dimensions. Add the `reversible` and `failures` scenarios, disposable-disk fixtures (empty, protected partitions, existing filesystems, unallocated space, secondary disk) with content hashing, a host-disk guard, guest-side PID, start-time, session and compositor identity evidence, pre-boot target inspection, and media-free installed boot with login, wrong-password rejection and functional checks.
    - _Requirements: 16.8, 24.1, 24.2, 24.3, 24.4, 24.5, 24.6, 24.7, 24.8, 25.1, 25.2, 25.3, 27.2, 27.3_

  - [ ] 3.4 Build the candidate and run the complete verification matrix
    - Build production-configured candidate packages and the AMD64 Candidate_ISO from the exact integration commit, and verify provenance and package versions.
    - Run the full component regression, the diagnostics workflow, and the VM matrix: UEFI and BIOS, each with automatic and manual partitioning, for the installation, reversible and failures scenarios.
    - Correct every defect found, with regression coverage, and rebuild only when provenance requires it.
    - _Requirements: 23.1, 24.1, 24.2, 24.3, 24.5, 24.6, 24.7, 25.1, 25.2, 25.3, 27.1_

  - [ ] 3.5 Clean up, document and deliver evidence
    - Remove residue: one-way activation code, the desktop relaunch path, duplicate commands, obsolete flags and subscriptions, dead code, unused resources and translations, stale references, redundant targets and debugging code.
    - Confirm that the visual appearance is unchanged by comparing captures. Update `Documentation/architecture.md`, `PROVENANCE.md`, `SDK.md` and steering.
    - Push the integration branch without force. Report the commit, branch, results classified as passed, failed, skipped or unverified, the ISO artifact and SHA-256, the package manifest, provenance and the remaining physical-hardware checks.
    - _Requirements: 1.3, 26.1, 26.2, 26.3, 26.4, 27.4, 27.5_

  - [ ] 3.6 Final checkpoint - candidate delivered
    - Confirm that every task, requirement and verification result is recorded and `main` is unchanged. Ask the user to perform physical hardware verification and make the merge decision.
    - _Requirements: 1.1, 1.3, 27.4, 27.5_

## Notes

- Property tests use RapidCheck through `rc::gtest`, with at least 100 iterations each. Each test is tagged `Feature: installer-shell-integration, Property N`.
- Destructive tests run only on disposable virtual disks or isolated fixtures.
- Physical hardware checks (USB boot, GPU acceleration, Wi-Fi, battery, brightness, keyboard, touchpad, external displays and hotplug, suspend and resume, NVMe and SATA) are reported as unverified unless they are actually executed.

## Task Dependency Graph

```json
{
  "waves": [
    { "id": 0, "tasks": ["1.1"] },
    { "id": 1, "tasks": ["1.2"] },
    { "id": 2, "tasks": ["1.3", "1.4"] },
    { "id": 3, "tasks": ["1.5"] },
    { "id": 4, "tasks": ["1.6", "1.7", "1.8", "1.9"] },
    { "id": 5, "tasks": ["1.10"] },
    { "id": 6, "tasks": ["2.1"] },
    { "id": 7, "tasks": ["2.2", "2.3", "2.4", "2.5"] },
    { "id": 8, "tasks": ["2.6", "2.7"] },
    { "id": 9, "tasks": ["2.8", "2.9"] },
    { "id": 10, "tasks": ["2.10"] },
    { "id": 11, "tasks": ["2.11"] },
    { "id": 12, "tasks": ["3.1", "3.3"] },
    { "id": 13, "tasks": ["3.2"] },
    { "id": 14, "tasks": ["3.4"] },
    { "id": 15, "tasks": ["3.5"] },
    { "id": 16, "tasks": ["3.6"] }
  ]
}
```
