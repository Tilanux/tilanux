# Implementation Plan: Installer Shell Integration

## Overview

Three task groups, in order: (1) source organization and responsibility boundaries, (2) installer shell integration, functional completion and installed-system isolation, (3) cleanup, build verification and delivery. Work happens on `integration/installer-shell`, starting from `e8783bbd`. The approved mandate, `requirements.md` and `design.md` are authoritative over `plan/*.txt`.

Verification scope (maintainer decision): implementation tasks add no new test suites, analysis or sanitizer infrastructure. Existing tests whose expectations encode superseded behavior are updated so they stay valid. The final mandatory check is a full build ("syntax test") of every component through the components workflow. Candidate ISO, VM scenarios and lifecycle stress testing are optional tasks.

## Tasks

- [x] 1. Source organization and responsibility boundaries
  - [x] 1.1 Record spec, steering, plan supersession and relocation build support
    - Commit `.kiro/steering`, this spec and supersession notices in `plan/*.txt`.
    - Extend the component manifest format to `dir[,dir…]` in `debian/build.sh`, `libversion.sh`, `preflight.sh`, `Developer/Tools/build.sh` and the components workflow resolver.
    - Add the TilanuxUI explicit header map that stages `ui/*.h` in the build tree and installs it at unchanged SDK paths.
    - Remove the diagnostics workflow, static-analysis script, RapidCheck dependencies and new packaging and header tests, per the reduced verification scope.
    - _Requirements: 1.1, 1.4, 3.3_

  - [x] 1.2 Relocate `System/Library` into the target system branches with history
    - Use `git mv` into `System/Frameworks`, `System/Graphics` (`Compositor`, `CoreGraphics`), `System/Shells`, `System/Services` (`Session`, `DisplayManager`, `FileServices`, `DesktopPortals`, `ComputerUse`), `System/Protocols`, `System/Compatibility` and `System/Resources`, following the design table. Remove `System/Library`.
    - Update CMake roots and relative paths, the Debian manifest and packaging, Skia cache and third-party paths, translation extraction, resource installation, Developer/Tools, workflows, test fixtures, SDK examples and documentation in the same change.
    - Preserve every copyright, SPDX and upstream notice.
    - _Requirements: 1.2, 2.1, 2.2, 2.9, 3.1, 3.2, 3.4_

  - [x] 1.3 Organize compositor and shell components by ownership
    - Split the former `SystemUIServer/shell` into the `System/Shells` components: Hosting, Composition, Desktop, Installation, Menus, SystemIndicators, Wallpaper, Notifications, Clipboard, ApplicationTracking, ScreenCapture, AuthorizationPrompts, OnScreenDisplay, NotResponding and SecurePresentation. Redistribute `shell/common` to its owners and remove it.
    - Rename vague compositor groups (`core`, `embedded`) after their contents. Move shell construction and accelerator targets out of `CompositorShell` into `Shells/Composition`. Rename static library targets per component, with no behavior change.
    - _Requirements: 2.3, 2.4, 2.6, 2.7, 5.1, 5.2, 5.3, 5.4_

  - [x] 1.4 Correct framework, service and application responsibilities
    - Split `BlockDeviceLock.h` into disk locking and `LiveSessionReservation.h` over one locking primitive, and migrate the Disk Utility, Session and installer consumers. Group TilanuxUI sources by responsibility through the header map, and move `src/wayland` to `platform`.
    - Name SystemServices `SystemConfiguration` domains, keeping exported targets and include paths. Rename `CoreServices` after its system-information contents. Extract shared account validation into `Accounts` and shared storage identity, description and capacity into `Storage`, limited to the logic that the installer, Disk Utility and Files actually share.
    - Organize Session service sources by responsibility within their existing processes. In Files, separate desktop-surface ownership from browsing. In Disk Utility, separate discovery, planning, execution and presentation. Make System Settings consume the shared clients. Preserve the Terminal engine. Change the remaining applications only where justified.
    - Make the Accounts module the one authoritative account creation validation: user-name format, length, reserved names and universal password requirements. Keep offline-installation restrictions (`chpasswd` separators) separate and applied only by the installer. Make System Settings Add User validate with it and show field-level feedback, while AccountsService stays authoritative for creation, authorization and duplicate detection. Keep the installer's offline creation mechanism. Remove redundant validation. Existing accounts are unaffected. Add shared validation tests and account creation regression tests for both consumers.
    - _Requirements: 2.5, 2.8, 3.5, 4.1, 4.2, 4.3, 4.4, 4.5, 4.6, 4.7, 4.8, 4.9, 4.10, 4.11, 4.12, 15.6_

  - [x] 1.5 Organize the installer application and installation service
    - Restructure `Distribution/Installer` into `application/`, `contracts/`, `service/`, `data/`, `po/` and `tests/`. Rename `Backend` to `InstallationClient`. Extract `InstallationWorkflow`, `DestinationDiscovery`, `LanguageConfiguration` and `RegionalConfiguration` from the window.
    - Decompose `InstallJob` into the named service units (`InstallationExecution`, `TargetPreparation`, `PartitionCreation`, `TargetMounts`, `SystemImageExtraction`, `TargetConfiguration`, `AccountCreation`, `LivePackageRemoval`, `BootloaderInstallation`, `InitramfsGeneration`), with direct orchestration and unchanged semantics. Rename `Disks`, `Layout`, `Plan` and `KeepAwake` after their responsibilities.
    - Update CMake, translations, packaging install paths and existing test source references.
    - _Requirements: 6.1, 6.2, 6.3, 6.4, 6.5_

- [ ] 2. Installer shell integration, functional completion and installed-system isolation
  - [ ] 2.1 Add Window_Manager presentation scope and utility stack mechanics
    - Add `PresentationScope` on windows and an active scope on `WindowManager`, using an independent visibility flag. Filter hit testing, focus, activation, MRU, switcher, overview, task lists and window menus. Refuse activation from out-of-scope windows. Children inherit their parent's scope. Assign System scope to System_Surfaces by their trusted roles.
    - Add utility stack mechanics: membership through recorded shell activation tokens, `placeUtility` placement, stacking above the installer, move and minimize disabled, resize and maximize limited to the work area, focus return on close, and release of the constraints on Desktop commit.
    - _Requirements: 11.2, 12.1, 12.2, 12.3, 12.4, 12.5, 15.1, 15.2, 15.3, 15.5_

  - [ ] 2.2 Implement reversible shell compositions and ShellTransition
    - Implement the `PresentationTransition` model and `ShellTransition` (generations, joined waiters, failure deadline used only for failure detection, the commit order from the design, deferred retirement).
    - Build `InstallationPresentation` (installer association with a PID start-time guard, installation menu commands, static wallpaper policy, recovery surface, `launchUtility`) and `DesktopPresentation` (Dock, Launchpad, clipboard picker, notification UI, desktop commands, Files surface request, readiness) with explicit prepare, commit and retire.
    - Keep the shared components in `ShellComposition` and move clipboard history storage there. Make `MenuBarWindow::setConfiguration` bidirectional and replace `AppMenusModel::setInstallation` with contextual command sets: no Utilities dropdown, a direct Terminal heading, Window limited to installation windows, Try Tilanux, Restart and Shut Down disabled unless the job is idle.
    - Route accelerators through `ShellComposition` and remove the captured `DesktopShell*`. Extend `org.tilanux.LiveShell` per the design, and remove `desktopActive`. Derive `JobState` from the service, adding a read-only `State` property only if `Running` cannot represent authorization.
    - _Requirements: 5.5, 7.1, 7.2, 7.3, 7.4, 8.1, 8.2, 8.3, 8.4, 8.5, 8.6, 8.7, 8.8, 9.2, 9.4, 9.5, 9.6, 9.7, 10.2, 10.3, 11.3, 11.4, 11.5, 13.1, 13.2, 13.3, 13.4, 14.1, 14.2, 14.3, 14.4, 14.5, 14.7, 18.1, 19.1, 19.2, 19.3, 19.4_

  - [ ] 2.3 Integrate the installer application with reversible presentation
    - Converge all activation routes in `Main.cpp` on `requestInstallation()`, through the existing `org.tilanux.InstallerWindow` single instance. Remove `openLive` and the ordinary-window mode. On non-live systems, exit with a clear message.
    - Implement `InstallationWorkflow::restore`, the handling of `InstallationRequested` and `installationPrepared` after a frame commit, a storage refresh on restore, and the Result page after success.
    - In `tryDesktop`, confirm before abandoning configured choices and keep the process alive on success. Remove Quit Installer from the menu. Make Ctrl+Q and Ctrl+W follow the state-specific behavior. Launch Disk Utility through `launchUtility`, with failure alerts. Clear credentials on restore and on leaving the workflow.
    - Update existing installer window and compositor handoff tests whose expectations encode the superseded behavior (desktop relaunch now restores installation presentation).
    - _Requirements: 9.1, 9.3, 10.1, 10.4, 10.5, 10.6, 10.7, 11.1, 11.6, 14.6, 15.4, 15.7, 18.5, 23.6_

  - [ ] 2.4 Harden the installation engine and isolate the installed system
    - In the Installation_Service: revalidate destination identity and layout immediately before destructive stages; use overflow-checked geometry arithmetic; check every subprocess exit status; give mounts, inhibitors and reservations RAII ownership; report partial target state truthfully; report success only after the final sync; enforce lock and reservation conflicts before writes.
    - Audit and correct isolation. Purge the `tilanux-installer` package contents (executables, launchers, autostart entries, D-Bus activation files, systemd units, polkit policy) from the target. Keep live-config overlay writes confined to the live system. Remove `/usr/lib/live`, the medium APT list and installation state and credentials. Publish no LiveShell object without `/run/live/medium`. Retain shared packages.
    - _Requirements: 16.1, 16.2, 16.3, 16.4, 16.5, 16.6, 16.7, 17.1, 17.2, 17.3, 17.4, 17.5, 18.2, 18.3, 18.4, 18.6, 19.5, 19.6_

- [ ] 3. Cleanup, build verification and delivery
  - [ ] 3.1 Clean up and update documentation
    - Remove residue: one-way activation code, the desktop relaunch path, duplicate commands, obsolete flags and subscriptions, dead code, unused resources and translations, stale references, redundant targets and debugging code.
    - Update `Documentation/architecture.md`, `PROVENANCE.md`, `SDK.md` and steering to match the delivered organization.
    - _Requirements: 26.1, 26.2, 26.3, 26.4_

  - [ ] 3.2 Build every component (syntax test)
    - Build all components in manifest order through the components workflow on the integration branch, plus packaging preflight. Fix every compile, link, CMake and packaging error. Report the run and its result.
    - _Requirements: 3.1, 3.2, 3.6_

  - [ ]* 3.3 Run existing component test suites
    - Run the existing component, GPU shell and installer suites and the SDK client verification through the components workflow, and fix regressions.
    - _Requirements: 23.1_

  - [ ]* 3.4 Run shell lifecycle stress testing
    - Exercise at least 20 bidirectional transitions with resource-growth monitoring, optionally under ASan+UBSan.
    - _Requirements: 23.2, 23.3, 23.4, 23.5_

  - [ ]* 3.5 Build the candidate ISO and run VM verification
    - Adapt candidate workflows to integration-branch provenance without weakening checks. Build candidate packages and the ISO, then run the installation and reversible VM scenarios under BIOS and UEFI on disposable disks.
    - _Requirements: 24.1, 24.2, 24.3, 24.5, 25.1, 25.2, 25.3, 27.1, 27.2, 27.3_

  - [ ] 3.6 Push and report
    - Push the integration branch without force. Report the commit, branch, what was built and run with results classified as passed, failed, skipped or unverified, and the verification that remains.
    - _Requirements: 1.3, 27.4, 27.5_

## Notes

- Tasks marked `*` are optional and run only on request.
- Destructive tests, if run, use only disposable virtual disks or isolated fixtures.
- Unexecuted verification, including all physical-hardware checks, is reported as unverified.

## Task Dependency Graph

```json
{
  "waves": [
    { "id": 0, "tasks": ["1.1"] },
    { "id": 1, "tasks": ["1.2"] },
    { "id": 2, "tasks": ["1.3", "1.4"] },
    { "id": 3, "tasks": ["1.5"] },
    { "id": 4, "tasks": ["2.1"] },
    { "id": 5, "tasks": ["2.2"] },
    { "id": 6, "tasks": ["2.3", "2.4"] },
    { "id": 7, "tasks": ["3.1"] },
    { "id": 8, "tasks": ["3.2"] },
    { "id": 9, "tasks": ["3.3", "3.4", "3.5"] },
    { "id": 10, "tasks": ["3.6"] }
  ]
}
```
