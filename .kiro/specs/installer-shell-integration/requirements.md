# Requirements Document

## Introduction

This specification translates the approved mandate "Tilanux — Source Reorganization and Installer Integration" into testable requirements. The mandate remains authoritative; where this document is silent, the mandate applies.

The work evolves the existing Tilanux implementation on branch `integration/installer-shell`, started from `main` at `e8783bbd69a2bd7d8596c5c5b891ff7168497ffd`. It reorganizes the source tree by responsibility, completes an independent installation presentation, adds reversible switching between installation and desktop presentation inside the single existing live graphical session, isolates the installed system from installation-media configuration, and delivers a verified candidate ISO.

This specification supersedes conflicting instructions in `plan/implementation.txt`, `plan/design.txt`, `plan/tasks.txt` and `plan/rules.txt`. In particular, the earlier behavior in which the installer reopens as an ordinary desktop window and quits after a successful Try Tilanux handoff is withdrawn. Still-valid safety, licensing, installation and engineering rules from those files remain in force.

Verification scope (maintainer decision, superseding the mandate's verification sections): Requirements 20, 21 and 22 (static analysis, sanitizers, fuzzing) are withdrawn. Requirements 23, 24 and 25 (lifecycle, stress and VM verification) are optional and run only on request, except 23.6, which keeps the existing handoff test valid. Requirement 4.12 (shared account validation and account creation regression tests) is an explicit maintainer-requested exception. The mandatory final check is a full build of every component.

Visual redesign is out of scope. Existing appearance is preserved except for the narrowly scoped presentation changes required here.

## Glossary

- **Repository**: The Tilanux monorepo at https://github.com/Tilanux/tilanux on branch `integration/installer-shell`.
- **Build_System**: The CMake projects, the component manifest `Distribution/Debian/versions`, the Debian packaging under `Distribution/Debian`, the live image build and the GitHub Actions workflows.
- **Compositor**: The existing `tilanux-compositor` process, which provides the Wayland server, display management, rendering, scene composition, window management, input routing, Xwayland integration, secure presentation and capture.
- **Window_Manager**: The compositor component that owns window lifecycle, geometry, placement, stacking, visibility and activation.
- **Shell_Host**: The embedded shell infrastructure compiled into the Compositor that hosts shell surfaces in the Compositor address space.
- **Installation_Presentation**: The graphical composition that presents installation: static wallpaper policy, installation menu commands, installer window, installation utilities and installation recovery.
- **Desktop_Presentation**: The graphical composition that presents the desktop: Dock, Launchpad, Files desktop surface, desktop menu commands, desktop shortcuts, notification presentation and clipboard history presentation.
- **Shell_Transition**: The component that owns the active presentation state and performs transitions between Installation_Presentation and Desktop_Presentation.
- **Presentation_State**: One of Starting, InstallationActive, PreparingDesktop, DesktopActive, PreparingInstallation or TransitionFailed.
- **Transition_Generation**: A monotonically increasing identifier assigned to each accepted transition, used to reject stale readiness reports and replies.
- **Menu_Bar**: The shared display-edge menu bar rendered by the Shell_Host, whose commands are composed by the active presentation.
- **Installer_Application**: The existing `tilanux-installer` graphical application.
- **Installation_Service**: The existing privileged installation service exposed on the system bus as `org.tilanux.Installer`.
- **Installation_Utility**: A Terminal or Disk Utility window opened for the installation context through a trusted activation issued by Installation_Presentation.
- **Utility_Stack**: The ordered set of Installation_Utility windows and their child windows stacked above the installer window.
- **Files_Application**: The existing Files application, including its resident process and its desktop surface.
- **Files_Desktop_Surface**: The desktop-role surface that the Files_Application maps when the live shell requests it.
- **Ordinary_Application**: Any application window that is neither an installation-context window nor a trusted system surface.
- **System_Surface**: A trusted authorization prompt, secret prompt, critical on-screen display or privacy indicator that must remain functional in every presentation.
- **Live_Session**: The single temporary graphical session of the live user on the installation medium.
- **Installed_System**: The operating system deployed to a target disk by the Installation_Service.
- **Candidate_ISO**: The AMD64 live ISO built by the normal pipeline from the exact candidate commit of the integration branch.
- **Verification_Pipeline**: The component tests, static analysis, sanitizer, fuzzing, lifecycle and virtual machine verification executed through the Repository's workflows and tools.

## Requirements

### Requirement 1: Branch and history discipline

**User Story:** As the maintainer, I want all work isolated on the integration branch with preserved history, so that `main` and production releases stay unaffected until I authorize them.

#### Acceptance Criteria

1. THE Repository SHALL contain all implementation, specification, steering, test and packaging changes of this work on branch `integration/installer-shell` created from the latest synchronized `main`.
2. THE Repository SHALL preserve Git history by recording source relocations as renames in meaningful commits.
3. IF an operation would force-push, rewrite unrelated history, merge into `main`, publish production packages or create a public release, THEN THE Repository workflow SHALL stop and require explicit maintainer authorization.
4. THE Repository SHALL exclude pre-existing uncommitted working-tree changes that this work did not author from its commits.

### Requirement 2: Responsibility-based source organization

**User Story:** As a maintainer, I want the directory hierarchy to communicate ownership, consumers and process boundaries, so that the code base is maintainable and ready for the visual redesign.

#### Acceptance Criteria

1. THE Repository SHALL organize first-party system sources under `System/Applications`, `System/Frameworks`, `System/Graphics`, `System/Shells`, `System/Services`, `System/Protocols`, `System/Compatibility` and `System/Resources`, and distribution sources under `Distribution/Installer`, `Distribution/LiveImage`, `Distribution/Boot` and `Distribution/Debian`.
2. THE Repository SHALL remove the intermediate `System/Library` hierarchy once its contents are relocated.
3. THE Repository SHALL name every significant directory, file, class and build target after its actual responsibility, without generic containers such as Common, Utils, Helpers, Misc, Backend, Frontend, Core, Shared or SystemUIServer used without a specific responsibility.
4. THE Repository SHALL contain no empty directories, speculative modules, one-directory-per-trivial-class layouts or abstractions without a meaningful responsibility.
5. WHEN two independent consumers require the same implementation, THE Repository SHALL place that implementation in an independently owned component that both consumers depend on.
6. THE Repository SHALL keep graphical shells independent of each other's private implementation and applications independent of each other's private implementation.
7. THE Repository SHALL keep operating-system business logic out of window classes and rendering components.
8. THE Repository SHALL preserve existing process, privilege and lifecycle boundaries, keeping independently organized source components compiled into their existing executables where technically appropriate.
9. THE Repository SHALL preserve existing copyright notices, SPDX identifiers, upstream authorship, modification notices and third-party notices on moved, split or combined files, and SHALL credit newly authored first-party code to Asaad Khan following repository conventions.

### Requirement 3: Build, package and public interface preservation

**User Story:** As an SDK consumer and package maintainer, I want relocations to leave runtime and SDK contracts intact, so that installed systems and independently compiled applications keep working.

#### Acceptance Criteria

1. WHEN sources move, THE Build_System SHALL update CMake source lists, include directories, generated headers, translation extraction, resource installation, Debian source mappings, package fingerprints, workflow paths, test references and SDK examples in the same change.
2. THE Build_System SHALL preserve Debian package names, installed executable names, application identifiers, desktop entry identifiers, D-Bus service names, Wayland protocol identifiers, public namespaces, installed header include paths, exported CMake targets, library SONAMEs and installed configuration locations.
3. WHERE a single package builds from more than one source directory, THE Build_System SHALL record every directory in the component manifest and SHALL include every recorded directory in the package source archive and fingerprint.
4. THE Build_System SHALL keep the existing shared private Skia integration between CoreGraphics and TilanuxUI without a duplicate Skia build or additional rendering stack.
5. THE Build_System SHALL contain no permanent internal compatibility copies or forwarding wrappers for code whose consumers are migrated.
6. WHEN the independent SDK verification compiles and runs an external client against the installed SDK, THE Build_System SHALL produce a client that builds and executes successfully.

### Requirement 4: Framework and service responsibility corrections

**User Story:** As a component owner, I want reusable capabilities owned by the correct framework, so that shells and applications consume them without duplicating logic.

#### Acceptance Criteria

1. THE Repository SHALL provide whole-disk locking and live-session termination reservation as separately named Foundation capabilities that preserve the existing coordination contract and security properties without duplicating the locking implementation.
2. THE Repository SHALL organize TilanuxUI sources into responsibility groups for application lifecycle, windows, controls, layout, containers, navigation, menus, dialogs and presentation, text, input, appearance, drawing, animation, accessibility and platform integration while preserving the installed `ui/` include paths.
3. THE Repository SHALL organize system configuration clients by domain, including accounts, network, Bluetooth, audio, appearance, displays, date and time, input configuration, storage, power, application preferences, notifications and document operations.
4. THE Repository SHALL provide storage identity, filesystem information, volume description, mount state and capacity reporting as a shared capability where the Installer_Application, Disk Utility and Files_Application genuinely share that logic.
5. THE Repository SHALL provide one authoritative account creation validation implementation in the SystemServices Accounts module, covering user-name format, user-name length, reserved names and universal password requirements, consumed by both the Installer_Application and System Settings.
6. THE Repository SHALL keep each system service within its existing runtime process and privilege boundary while organizing its sources by responsibility.
7. THE Accounts module SHALL keep restrictions specific to the offline installation mechanism, such as the `chpasswd` input separators, separate from universal account requirements, and SHALL apply those restrictions only to installation account creation.
8. WHEN System Settings creates an account, THE System Settings application SHALL validate the user name and password with the shared Accounts module, present field-level validation feedback, and submit the account through AccountsService, which remains authoritative for authorization, duplicate-account detection and service-side validation.
9. WHEN the Installer_Application creates an account, THE Installation_Service SHALL validate it with the shared Accounts module and create it through the existing offline target-filesystem mechanism.
10. THE Repository SHALL contain no redundant account validation implementation outside the shared Accounts module.
11. THE shared account validation SHALL apply only to account creation and SHALL leave existing accounts unaffected.
12. THE Repository SHALL verify the shared validation with shared validation tests and both consumers with account creation regression tests, as an explicit exception to the reduced verification scope.

### Requirement 5: Compositor and shell ownership

**User Story:** As a compositor maintainer, I want compositor internals and graphical shells owned separately, so that installation and desktop policy never live inside compositor internals.

#### Acceptance Criteria

1. THE Repository SHALL locate the Compositor under `System/Graphics` with source groups for Wayland server, display and output management, rendering, scene composition, window management, input, Xwayland, session state, secure presentation, capture and effects.
2. THE Repository SHALL locate shell hosting, Desktop_Presentation, Installation_Presentation, login presentation, lock-screen presentation, menu presentation, wallpaper presentation, system indicators, application and window tracking, notification presentation, screen-capture presentation, authorization presentation and Shell_Transition under `System/Shells`.
3. THE Compositor SHALL contain no installation pages, disk operations, account forms, desktop application selections or installation-specific business logic in its internals.
4. THE Compositor SHALL keep a single executable, runtime identity and process that hosts the Shell_Host in its address space.
5. WHILE login or lock-screen presentation is active, THE Compositor SHALL apply the existing secure session behavior and SHALL exclude those presentations from Shell_Transition destinations.

### Requirement 6: Installer and installation engine organization

**User Story:** As an installer maintainer, I want installer responsibilities in accurately named units, so that workflow, presentation, service communication and privileged execution are separate.

#### Acceptance Criteria

1. THE Repository SHALL keep the installation system under `Distribution/Installer` with separate units for application startup and activation, installation workflow, page presentation, installer-specific views, Installation_Service communication, destination discovery, storage planning, account configuration, language and regional configuration, request validation, progress, result and error reporting, privileged execution, deployment operations, shared request contracts, resources, translations and tests.
2. THE Repository SHALL rename the existing `Backend` unit to a name describing Installation_Service communication and job synchronization without adding a generic backend layer.
3. THE Installer_Application window SHALL consume workflow and operation state and SHALL own no privileged or storage-planning logic.
4. THE Installation_Service SHALL organize installation execution, target preparation, device discovery, partition planning, partition validation, partition creation, target mount ownership, system image extraction, target configuration, account creation, live package removal, GRUB installation, initramfs generation, progress reporting, logging and cleanup into separately named units with a direct, readable orchestration.
5. THE Installation_Service SHALL preserve the existing automatic and manual partitioning policy, offline installation, static SquashFS extraction, account creation, locale, time zone, GRUB installation, initramfs regeneration, synchronization and progress semantics.

### Requirement 7: Single live session continuity

**User Story:** As a live user, I want installation and desktop to switch inside one session, so that nothing I have running is lost.

#### Acceptance Criteria

1. WHILE the Live_Session is running, THE Compositor SHALL keep one compositor process, one Wayland display, one session bus, one live user identity and one graphical session identity across every Shell_Transition.
2. WHEN a Shell_Transition completes, THE Compositor SHALL have preserved display configuration, system services, network connections, mounted storage, global clipboard state and running Ordinary_Application processes.
3. THE Shell_Transition SHALL perform no logout, authentication, compositor restart, display mode change, global graphics resource reset or new session creation.
4. WHEN the Candidate_ISO boots, THE Shell_Transition SHALL enter InstallationActive as the first committed Presentation_State.

### Requirement 8: Presentation state and transition ownership

**User Story:** As a shell maintainer, I want an explicit, minimal presentation state, so that transitions are coherent, safe and idempotent.

#### Acceptance Criteria

1. THE Shell_Transition SHALL represent the active presentation as exactly one Presentation_State at any time.
2. THE Shell_Transition SHALL determine the active presentation from Presentation_State and SHALL NOT infer it from the existence of a desktop composition object.
3. WHILE a transition is pending, THE Shell_Transition SHALL resolve a repeated request for the same destination to the pending transition.
4. IF a request for the opposite destination arrives while a transition is pending, THEN THE Shell_Transition SHALL reject the conflicting request and keep the pending transition.
5. WHEN a readiness report or reply carries a Transition_Generation other than the pending one, THE Shell_Transition SHALL discard it.
6. THE Shell_Transition SHALL commit a destination presentation only after the destination reports observable readiness.
7. IF destination preparation fails or its failure deadline expires, THEN THE Shell_Transition SHALL keep the source presentation functional and active.
8. THE Shell_Transition SHALL obtain installation job state from the Installation_Service and SHALL NOT duplicate it in shell state.

### Requirement 9: Installation to desktop

**User Story:** As a live user, I want Try Tilanux to bring up the full desktop, so that I can explore Tilanux without installing it.

#### Acceptance Criteria

1. WHEN Try Tilanux is selected, THE Installer_Application SHALL request the Desktop_Presentation through the Shell_Transition.
2. IF the Installation_Service reports an active, authorizing or uncertain installation job, THEN THE Shell_Transition SHALL reject the transition to Desktop_Presentation.
3. WHILE the installation workflow holds partially configured choices, WHEN Try Tilanux is selected, THE Installer_Application SHALL obtain user confirmation before requesting the transition.
4. WHEN a transition to Desktop_Presentation is accepted, THE Shell_Transition SHALL prepare Dock, Launchpad, desktop menu commands, desktop shortcuts, work areas, notification presentation, clipboard history presentation and desktop wallpaper policy, and SHALL request the Files_Desktop_Surface, while the Installation_Presentation remains usable.
5. WHEN every prepared Desktop_Presentation component reports readiness, THE Shell_Transition SHALL commit visibility, menu command ownership, shortcuts, work areas and input focus in a single scene update.
6. WHEN the Desktop_Presentation is committed, THE Shell_Transition SHALL retire installation-only presentation resources and SHALL suspend the installer window without terminating the Installer_Application.
7. IF Desktop_Presentation preparation fails, THEN THE Shell_Transition SHALL release the partially prepared desktop components, keep the Installation_Presentation active and present an actionable error with a retry.

### Requirement 10: Desktop to installation

**User Story:** As a live user on the temporary desktop, I want Install Tilanux to return me to the installation presentation, so that I can install without losing my session.

#### Acceptance Criteria

1. WHEN the installer is activated through the desktop launcher, the application launcher, direct executable invocation, existing application activation or repeated invocation, THE Installer_Application SHALL request the Installation_Presentation through one shared operation.
2. WHEN a transition to Installation_Presentation is accepted, THE Shell_Transition SHALL prepare the installer window, installation menu commands and static wallpaper policy while the Desktop_Presentation remains usable.
3. WHEN the Installation_Presentation is committed, THE Shell_Transition SHALL suspend desktop-only presentation, withdraw the Files_Desktop_Surface request, withdraw desktop work-area reservations, disable desktop-only shortcuts, preserve running Ordinary_Application processes and focus the installer window.
4. WHEN the Installation_Presentation is restored, THE Installer_Application SHALL refresh device and storage information and SHALL present the installation chooser.
5. WHEN the Installation_Presentation is restored, THE Installer_Application SHALL preserve the selected language and non-sensitive preferences and SHALL discard account credentials, destructive storage plans and cached device identities.
6. WHERE an installation completed successfully during the Live_Session, THE Installer_Application SHALL present the installation result with Restart Now and Keep Trying when the Installation_Presentation is restored.
7. THE Installer_Application SHALL NOT enter destination selection automatically because the Desktop_Presentation was previously active.

### Requirement 11: Installer window continuity

**User Story:** As a live user, I want one installer instance that survives presentation changes, so that I never see duplicate installer windows.

#### Acceptance Criteria

1. WHILE the Live_Session is running, THE Installer_Application SHALL maintain at most one process and one primary installer window.
2. WHILE the Desktop_Presentation is active, THE Window_Manager SHALL keep the installer window hidden and excluded from task switching, Dock tracking, window menus and ordinary activation.
3. WHEN the Installation_Presentation is restored and the Installer_Application is running, THE Shell_Transition SHALL restore the existing installer window instead of creating a second window.
4. IF the Installer_Application process has exited or crashed, THEN THE Shell_Transition SHALL allow its recreation through the existing activation mechanism within the same Live_Session and Compositor.
5. IF the Installer_Application exits while the Installation_Presentation is active, THEN THE Installation_Presentation SHALL present the existing recovery surface offering retry and Try Tilanux.
6. THE Installer_Application SHALL NOT reconfigure itself as an ordinary desktop window.

### Requirement 12: Ordinary application continuity and window scoping

**User Story:** As a live user, I want my desktop applications to keep running while I use the installer, so that unsaved work and terminal sessions survive.

#### Acceptance Criteria

1. WHILE the Installation_Presentation is active, THE Window_Manager SHALL hide Ordinary_Application windows from the scene, input routing, task switching and activation without closing, minimizing or unmapping them.
2. WHEN the Desktop_Presentation is restored, THE Window_Manager SHALL restore previously visible Ordinary_Application windows with their geometry, stacking and the most recent desktop focus.
3. WHILE either presentation is active, THE Window_Manager SHALL keep System_Surface windows visible and interactive.
4. IF a hidden Ordinary_Application requests activation, THEN THE Window_Manager SHALL refuse to raise it above the active presentation.
5. THE Window_Manager SHALL grant installation presentation privileges only to windows associated through a trusted Compositor-issued activation and SHALL NOT grant them based on a client-supplied application identifier or window title.

### Requirement 13: Transition quality

**User Story:** As a live user, I want transitions to look seamless, so that switching feels native.

#### Acceptance Criteria

1. WHEN a Shell_Transition commits, THE Compositor SHALL present no black, white or empty-wallpaper intermediate frame, no duplicate Menu_Bar, no Dock artifact and no desktop surface above installation content.
2. WHEN a Shell_Transition commits, THE Compositor SHALL leave no stale work area, stale input region or invalid surface reference.
3. THE Shell_Transition SHALL synchronize on observable readiness and frame events and SHALL NOT use sleep-based delays.
4. THE Shell_Transition SHALL reuse decoded wallpaper resources across transitions.

### Requirement 14: Installation menu bar

**User Story:** As a live user in installation presentation, I want a focused menu bar without redundant commands, so that the next action is obvious.

#### Acceptance Criteria

1. WHILE the Installation_Presentation is active, THE Menu_Bar SHALL present the Tilanux system menu with About Tilanux, Try Tilanux, Restart and Shut Down, the installer application menu, the Edit menu, a direct Terminal command, the keyboard input source, Wi-Fi, battery where hardware reports one, and the clock.
2. WHILE the Installation_Presentation is active, THE Menu_Bar SHALL present no Utilities dropdown, no Disk Utility command and no Quit Installer command.
3. THE Menu_Bar SHALL offer exactly one command that enters the Desktop_Presentation.
4. WHILE the Installation_Presentation is active, THE Menu_Bar SHALL omit desktop-only commands.
5. WHILE the Installation_Service reports an active job, THE Menu_Bar SHALL disable Try Tilanux, Restart and Shut Down.
6. WHEN a quit or close keyboard request reaches the Installer_Application during installation presentation, THE Installer_Application SHALL apply the state-specific behavior: ignore it during an active job, confirm before discarding configured choices, and otherwise offer Try Tilanux.
7. THE Menu_Bar SHALL keep keyboard navigation, responsiveness and focus restoration working in both presentations.

### Requirement 15: Installation utilities

**User Story:** As a live user, I want Terminal and Disk Utility to stay organized above the installer, so that I can use them and return to installation reliably.

#### Acceptance Criteria

1. WHEN Terminal or Disk Utility is launched from the Installation_Presentation, THE Window_Manager SHALL add its windows to the Utility_Stack above the installer window with controlled initial placement within the display bounds.
2. WHILE a window belongs to the Utility_Stack, THE Window_Manager SHALL disable interactive dragging and minimizing, keep resizing and maximizing within the work area, and keep its dialogs reachable above it.
3. WHEN the last Utility_Stack window closes, THE Window_Manager SHALL return focus to the installer window.
4. IF a utility fails to start, THEN THE Installation_Presentation SHALL report the failure and keep the installer window focused.
5. WHEN the Desktop_Presentation is committed, THE Window_Manager SHALL return Utility_Stack windows to ordinary desktop behavior.
6. THE Repository SHALL reuse the existing Terminal and Disk Utility applications without installer-specific forks.
7. THE Installer_Application SHALL keep Disk Utility accessible from the installation chooser.

### Requirement 16: Storage safety

**User Story:** As a user installing Tilanux, I want destructive operations strictly validated, so that unrelated data is never damaged.

#### Acceptance Criteria

1. WHEN the Installation_Service receives an installation request, THE Installation_Service SHALL validate it independently of the Installer_Application.
2. WHEN a destructive operation is about to start, THE Installation_Service SHALL revalidate destination identity and layout and SHALL reject a stale plan.
3. THE Installation_Service SHALL protect the installation medium, protected partitions and unrelated disks from modification.
4. IF a device lock, session reservation or conflicting storage operation is held, THEN THE Installation_Service SHALL refuse the installation before writing.
5. THE Installation_Service SHALL validate capacity, offsets, sizes and partition boundaries with overflow-checked arithmetic.
6. IF a subprocess fails or exits with a non-zero status, THEN THE Installation_Service SHALL stop the installation, release mounts and inhibitors and report the partial target state truthfully.
7. THE Installation_Service SHALL report success only after every required installation operation has completed.
8. THE Verification_Pipeline SHALL run destructive tests only on explicitly designated disposable virtual disks or isolated fixtures and SHALL never select a host physical disk.

### Requirement 17: Installed-system isolation

**User Story:** As an owner of an installed Tilanux system, I want no installation-media components in my system, so that it boots and behaves as a normal installation.

#### Acceptance Criteria

1. THE Installation_Service SHALL deploy the Installed_System from the original static SquashFS image and SHALL NOT copy the live writable overlay.
2. THE Installed_System SHALL contain no installer executables, installer launchers, installer autostart entries, installer D-Bus activation files, installer systemd units, installer polkit policies, temporary authorization overrides, live accounts, temporary autologin, live authentication changes, temporary no-lock or power configuration, live-only packages, installation-only resources, temporary installation state or installation credentials.
3. THE Installed_System SHALL retain the shared packages required for normal operation.
4. WHEN the Installed_System boots without installation media, THE Installed_System SHALL reach its normal login and desktop flow without contacting installation-only services.
5. WHILE the Compositor runs on the Installed_System, THE Compositor SHALL expose no live installation activation path.

### Requirement 18: Session behavior and authorization

**User Story:** As a security-conscious user, I want existing protections intact, so that convenience in the live session never weakens the installed system.

#### Acceptance Criteria

1. THE Shell_Transition SHALL require no authentication.
2. THE Installation_Service SHALL keep its authorization independent of presentation state.
3. THE Repository SHALL add no blanket passwordless access, global polkit exceptions, authentication bypasses or root graphical installer.
4. WHILE an installation job is active, THE Live_Session SHALL refuse session termination, reboot and shutdown requests that would interrupt it.
5. IF the Installation_Service disappears or its state is uncertain, THEN THE Installer_Application and the Shell_Transition SHALL refuse to begin another destructive operation and SHALL refuse to terminate the Live_Session unsafely.
6. THE Repository SHALL keep live-only behavior confined to the installation medium.

### Requirement 19: C++ engineering quality

**User Story:** As a maintainer, I want production-quality C++, so that lifecycle changes introduce no memory, lifetime or concurrency defects.

#### Acceptance Criteria

1. THE Repository SHALL manage owned resources with RAII and SHALL give raw pointers and references explicit observer semantics with valid lifetimes.
2. WHEN a component is destroyed, THE Repository SHALL disconnect its callbacks and subscriptions and cancel its pending asynchronous operations first.
3. THE Repository SHALL retain no callback that captures a destructible presentation object beyond that object's lifetime.
4. THE Repository SHALL perform graphical mutations on their owning thread and release graphics resources on their owning context.
5. THE Repository SHALL validate sizes, indices, conversions, arithmetic, optional values, D-Bus replies and externally supplied data before use.
6. IF an operation fails, THEN THE Repository SHALL handle the failure at its source, preserve actionable diagnostics and exclude credentials and private account data from logs.
7. THE Repository SHALL use the existing C++ standard and toolchain configuration of each component.

### Requirement 20: Static analysis

**User Story:** As a maintainer, I want static analysis to find real defects, so that inherited and introduced issues are distinguished and fixed.

#### Acceptance Criteria

1. THE Verification_Pipeline SHALL generate compilation databases from the actual component CMake builds.
2. THE Verification_Pipeline SHALL run Clang-Tidy with Clang Static Analyzer checks, Cppcheck, and the GCC and Clang compiler diagnostics on the affected components and their relevant dependencies.
3. THE Verification_Pipeline SHALL record a baseline from `e8783bbd` and SHALL report findings introduced relative to that baseline separately.
4. WHEN a credible finding affects code within scope, THE Repository SHALL correct the defect.
5. THE Verification_Pipeline SHALL enable correctness-relevant checks and SHALL NOT enable purely stylistic rules indiscriminately.

### Requirement 21: Runtime sanitizers

**User Story:** As a maintainer, I want instrumented execution of real lifecycle paths, so that memory and threading defects surface.

#### Acceptance Criteria

1. THE Verification_Pipeline SHALL run component and lifecycle tests under combined AddressSanitizer and UndefinedBehaviorSanitizer with LeakSanitizer, and separately under ThreadSanitizer for concurrency-sensitive targets that support it.
2. WHEN a sanitizer reports a finding, THE Verification_Pipeline SHALL fail the run.
3. THE Verification_Pipeline SHALL apply no global sanitizer suppression and SHALL document each narrowly scoped suppression with its verified external cause.
4. THE Verification_Pipeline SHALL report sanitizer coverage only for code that was instrumented and executed.
5. THE Build_System SHALL NOT distribute sanitizer-instrumented packages.

### Requirement 22: Fuzzing and regression coverage

**User Story:** As a maintainer, I want coverage-guided fuzzing of boundary code, so that malformed input cannot corrupt installation or shell state.

#### Acceptance Criteria

1. THE Verification_Pipeline SHALL provide libFuzzer targets for installation request decoding, disk layout and partition plan decoding and validation, storage layout parsing, D-Bus value conversion, configuration parsing and desktop entry parsing.
2. THE Verification_Pipeline SHALL run fuzz targets only on in-memory inputs and isolated fixtures.
3. WHEN fuzzing or testing reveals a defect, THE Repository SHALL store the reproducing input as a regression fixture and SHALL add a regression test.

### Requirement 23: Component and shell lifecycle verification

**User Story:** As a maintainer, I want the full transition lifecycle tested, so that reversible switching is proven rather than assumed.

#### Acceptance Criteria

1. THE Verification_Pipeline SHALL run the existing component test suites for every affected component, including the independent SDK client verification.
2. THE Verification_Pipeline SHALL cover initial installation presentation, Try Tilanux, return to installation, repeated transitions, repeated and direct installer activation, duplicate and conflicting requests, preparation failure, installer startup failure and crash, Files_Desktop_Surface failure and restart, utility startup failure, window closure and application disappearance during transition, D-Bus service disappearance, display configuration change, focus restoration, clipboard, network and application continuity, unsafe transition rejection and Keep Trying.
3. THE Verification_Pipeline SHALL assert after each transition that only active-presentation and System_Surface windows accept input, inactive shortcuts and callbacks are disconnected, work areas match the active presentation and Ordinary_Application windows hold no installation privileges.
4. THE Verification_Pipeline SHALL execute at least 20 consecutive bidirectional transitions under instrumentation while monitoring memory, file descriptors, threads, embedded and Wayland surfaces, subscriptions, pending operations, timers, shortcut and D-Bus registrations, work areas and graphics resources.
5. IF a monitored resource grows without bound across transition cycles, THEN THE Verification_Pipeline SHALL fail the lifecycle test.
6. THE Verification_Pipeline SHALL update the existing handoff expectation so that desktop relaunch requires restoration of Installation_Presentation.

### Requirement 24: End-to-end virtual machine verification

**User Story:** As the maintainer, I want the actual candidate ISO installed and booted in disposable VMs, so that the complete workflow is proven.

#### Acceptance Criteria

1. THE Verification_Pipeline SHALL test the Candidate_ISO built normally from the integration branch and SHALL verify that its provenance and package versions match the candidate commit.
2. THE Verification_Pipeline SHALL execute the installation-first scenario from ISO boot through installation, media removal, independent installed boot, login and working desktop applications.
3. THE Verification_Pipeline SHALL execute the reversible scenario as one run: record compositor and session identity, open Terminal, Try Tilanux, open applications with an unsaved document, return through the desktop launcher, verify installation presentation and living applications, Try Tilanux again, verify restored windows and document state, return through direct executable activation, verify unchanged compositor and session identity, install, remove media, boot and log in.
4. THE Verification_Pipeline SHALL establish process continuity from guest-side process identifiers, start times and session identifiers, and SHALL use screenshots only for graphical behavior.
5. THE Verification_Pipeline SHALL test automatic and manual partitioning independently under both BIOS and UEFI where supported.
6. THE Verification_Pipeline SHALL use fixtures for empty disks, existing protected partitions, existing filesystems, unallocated space and unrelated secondary disks, and SHALL verify by data and partition comparison that only approved regions changed.
7. THE Verification_Pipeline SHALL exercise missing image, insufficient capacity, invalid plan, destination disappearance, busy device, conflicting operation, service unavailability, frontend termination, failed preparation, extraction, configuration and bootloader installation, interrupted installation, failed shell preparation, failed activation and unsafe shutdown during installation at the component or VM level that exercises the actual implementation.
8. THE Verification_Pipeline SHALL add no permanent privileged diagnostic interface to production components for testing.

### Requirement 25: Installed-system verification

**User Story:** As the maintainer, I want the deployed system inspected and booted independently, so that installation success is established by evidence.

#### Acceptance Criteria

1. WHEN an installation completes in a VM, THE Verification_Pipeline SHALL inspect the target partition layout, filesystems, mount configuration, GRUB, initramfs, account, home directory permissions, hostname, locale, time zone, account picture, package database and authentication configuration.
2. WHEN an installation completes in a VM, THE Verification_Pipeline SHALL verify the absence of live-only packages, installer executables, installer service definitions and temporary configuration.
3. WHEN the Installed_System boots with media removed, THE Verification_Pipeline SHALL verify login presentation, successful authentication, rejection of incorrect credentials, desktop, screen locking, authorization prompts, Files, System Settings, Terminal, Disk Utility, application activation, notifications, network configuration, APT configuration, restart and shutdown.

### Requirement 26: Cleanup and scope control

**User Story:** As a maintainer, I want superseded code removed and the visual design untouched, so that one implementation path remains and the redesign can start cleanly.

#### Acceptance Criteria

1. THE Repository SHALL remove one-way activation assumptions, ordinary desktop installer relaunch, duplicate menu and Utility commands, obsolete presentation flags, unused subscriptions, stale work-area reservations, duplicate device queries, dead code, unused resources, obsolete translations, stale source references, superseded wrappers, redundant build targets and temporary debugging code.
2. THE Repository SHALL keep one implementation path for each approved behavior.
3. THE Repository SHALL preserve TilanuxUI visual language, control geometry, typography, icons, decorations, colors, materials, spacing, page layouts, desktop appearance and animation design.
4. THE Repository SHALL update architecture documentation, provenance documentation and steering to match the delivered organization.

### Requirement 27: Candidate delivery and reporting

**User Story:** As the maintainer, I want a verified candidate with accurate evidence, so that I can perform hardware verification and decide on release.

#### Acceptance Criteria

1. THE Build_System SHALL build production-configured candidate Debian packages and the Candidate_ISO from the exact candidate commit of the integration branch.
2. THE Build_System SHALL adapt candidate workflows to accept integration-branch provenance without weakening origin validation, signature checks, checksum checks, source-revision verification or production publication rules.
3. THE Build_System SHALL NOT publish candidate packages to the production archive.
4. WHEN delivery completes, THE Repository SHALL report the candidate commit, branch, static analysis, sanitizer, regression, VM, BIOS, UEFI, automatic and manual partitioning, shell continuity and isolation results, ISO artifact, checksum, package manifest, provenance and remaining physical-hardware limitations.
5. THE Repository SHALL classify every reported case as executed and passed, failed, skipped or unverified, and SHALL claim no unexecuted result.
