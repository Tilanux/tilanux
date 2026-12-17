# Tilanux — System Architecture and Lifecycle Reconstruction
## Engineering Execution Mandate

You are responsible for implementing the complete approved Tilanux system architecture and lifecycle reconstruction.

Act as the engineering team responsible for an operating system intended for real installation, operation, recovery, maintenance and distribution. Exercise the engineering judgment expected of experienced operating-system, Linux platform, C++, systems architecture, security, native UI and release engineers.

This is an implementation session.

The architectural planning and previous feasibility investigation have already been completed. Your responsibility is to implement the approved architecture correctly, integrate it with the existing functioning Tilanux platform, remove superseded implementations, and verify the actual resulting system.

Do not turn this session into another architectural exploration, feasibility study, alternative-design exercise or speculative prototype.

---

## 1. Governing Documents and Authority

Before modifying any source code, locate and read the complete contents of:

- `Tilanux-System-Architecture-and-Lifecycle-Plan.md`
- `prompt.md`
- `AGENTS.md`, if present
- The existing `Task.md`
- Any applicable nested repository agent instructions

The new architecture document is the authoritative technical specification for this implementation.

Its architectural decisions, requirements, runtime boundaries, source ownership, product behavior, exclusions, security requirements, acceptance criteria and integration phase ordering are binding.

This `prompt.md` defines the execution mandate and engineering behavior required while implementing that architecture.

The existing `Task.md` is historical material from the previous implementation and investigation.

Treat it as strictly read-only.

You may use it to recover:

- Previous implementation context.
- Completed engineering work.
- Observed technical findings.
- Existing verification evidence.
- Known failures and their resolutions.
- Relevant source locations.
- Previously established feasibility.

You must not:

- Modify, rename, delete or overwrite `Task.md`.
- Continue implementing its obsolete architectural requirements.
- Inherit its task completion statuses into the new implementation.
- Treat previous implementation decisions as authoritative where they contradict the new architecture.
- Restore architecture or functionality explicitly removed by the new specification.

Previously completed work remains valuable only where its implementation conforms to the new architecture.

If an existing agent instruction, steering document, previous prompt, task register or source comment contradicts the new architecture, reconcile the conflicting instruction before proceeding.

Do not modify the architecture document to accommodate an implementation shortcut, failed test, existing source limitation or preferred alternative.

A material architectural change requires explicit maintainer authorization.

Private implementation details that are already permitted by the architecture are your engineering responsibility. Resolve them using actual source code, established platform facilities, relevant upstream documentation and technical evidence.

Do not repeatedly request decisions already established by the architecture.

---

## 2. Persistent Repository Engineering Instructions

Create or carefully reconcile the repository-level `AGENTS.md`.

Its purpose is to maintain persistent engineering instructions across subsequent Codex sessions, context compaction, interruptions and model handoffs.

It must establish:

- The authoritative architecture document and execution mandate.
- The read-only status of the historical `Task.md`.
- The purpose of the new `tasklist.md`.
- Mandatory phase-by-phase execution.
- Required phase completion gates.
- Source ownership and dependency-boundary requirements.
- Native C++ engineering standards.
- Copyright, licensing and attribution requirements.
- Security and data-preservation requirements.
- Restrictions against redundant implementations, architectural drift and unnecessary work.
- Verification requirements.
- Git and delivery boundaries.
- Session recovery and implementation continuation requirements.

Keep `AGENTS.md` concise, authoritative and durable.

Do not duplicate the entire architecture document or execution mandate inside it.

Do not introduce unnecessary steering files, governance documents, architectural summaries or competing instruction systems.

The architecture document remains the source of technical truth.

---

## 3. Recover the Actual Repository State

Inspect the actual current repository before beginning implementation.

Establish:

- Current branch and HEAD.
- Current working-tree state.
- Existing uncommitted changes.
- Previous relevant implementation commits.
- Current source organization.
- Actual build and package structure.
- Existing implementations and their dependencies.
- Relevant existing test and verification evidence.
- Components that already satisfy the new requirements.
- Components that partially satisfy the new requirements.
- Implementations that belong to the superseded architecture.

The repository already contains substantial working native platform engineering and previous lifecycle development.

Do not assume you are starting from an empty repository.

Do not discard, overwrite or unnecessarily recreate existing valid work.

Do not perform destructive Git operations to obtain an artificially clean starting point.

Do not create a competing implementation alongside the existing one merely because adapting existing code requires investigation.

Establish the migration from the actual repository state to the approved architecture.

Use existing source and previous feasibility findings as engineering inputs, not as justification to preserve obsolete architectural decisions.

---

## 4. Create the New Implementation Register

Create a single new implementation register:

`tasklist.md`

This is the execution register for the new architecture.

The historical `Task.md` must remain completely untouched.

The new register must follow the integration phases defined in the authoritative architecture document.

### Task register requirements

The register must be compact, meaningful and maintainable.

Organize it by phase.

Group related engineering responsibilities into cohesive implementation items.

Each item should represent a meaningful integrated deliverable rather than an individual source edit.

Do not create separate tasks for:

- Individual files.
- Individual functions.
- Header changes.
- Include changes.
- Routine directory relocation.
- Ordinary naming corrections.
- Every individual test.
- Every configuration entry.
- Every dependency correction.
- Every minor follow-up discovered during implementation.

These are implementation details belonging to their corresponding engineering deliverable.

Reference the relevant architecture sections rather than copying their complete requirements.

Each phase should contain only the meaningful grouped deliverables necessary to track actual progress.

Include:

- Phase identifier and scope.
- Relevant architecture section references.
- Concise implementation deliverables.
- Current status.
- Relevant commit references.
- Actual verification evidence.
- Genuine unresolved blockers, where applicable.

Verification belongs within the corresponding implementation deliverable. Do not produce a second enormous checklist describing every verification step separately.

Maintain existing entries as implementation progresses rather than continuously generating new tasks.

Do not create an inflated register merely to demonstrate apparent thoroughness.

The complete architecture remains mandatory regardless of how compact the task register is.

A compact task register must never result in reduced implementation scope.

---

## 5. Phase-by-Phase Execution Contract

Follow the integration phase ordering defined in Section 17 of the architecture document exactly.

The approved integration sequence is:

- Phase 0 — Baseline and authority.
- Phase 1 — Stock platform and storage foundation.
- Phase 2 — Native structural ownership.
- Phase 3 — Independent Recovery.
- Phase 4 — Installation and both reinstallation policies.
- Phase 5 — Installed SetupAssistant.
- Phase 6 — Installed boot lifecycle and dual boot.
- Phase 7 — APT and independent Recovery maintenance.
- Phase 8 — Integrated reconstruction and cleanup.
- Phase 9 — Automated package and distribution lifecycle.

These are dependent integration stages, not independent feature experiments.

Implement only the currently authorized phase and its genuinely necessary prerequisites.

Do not jump ahead to implement later phases opportunistically.

Do not move automated package building, upstream monitoring or automated publication earlier in the sequence.

Existing build and verification infrastructure may be used throughout implementation. Final delivery automation remains the final phase.

### Phase progression

For every authorized phase:

1. Read the relevant architectural requirements and acceptance contracts.

2. Establish the actual current implementation state.

3. Identify the existing appropriate source ownership and reusable functionality.

4. Implement the complete phase through proper engineering changes.

5. Integrate all affected build targets, dependencies, services, resources, package metadata and interfaces.

6. Remove implementations superseded by the completed changes where their removal is appropriate within the current phase.

7. Execute the required actual implementation and integration verification.

8. Investigate and resolve failures introduced by the phase.

9. Update the compact execution register with actual implementation and verification evidence.

10. Commit the completed coherent changes without damaging existing Git history.

11. Report the phase outcome, relevant commit references, actual verification results and genuine remaining limitations.

12. Stop.

Do not begin the next phase until the maintainer explicitly authorizes continuation.

An instruction such as "continue" authorizes continuation of the incomplete current phase or the next phase if the current phase has genuinely completed.

It does not authorize skipping phase gates or implementing every remaining phase without stopping.

If the implementation session is interrupted before phase completion, resume the same incomplete phase from the actual source and repository state.

Never restart the entire implementation simply because context has changed.

---

## 6. Implementation Philosophy

Implement the operating system as an intentionally designed, cohesive system.

Do not treat this work as attaching several unrelated projects and introducing integration scripts until they appear functional.

Use established Linux and Debian facilities where those facilities already solve the required problem correctly.

Tilanux should own its native experience, architectural integration, system components and product-specific behavior.

It should not unnecessarily reimplement the platform beneath it.

For every affected responsibility, apply the following engineering order:

1. Reuse existing correct implementation.
2. Relocate correct implementation into its proper source owner.
3. Refactor implementation whose responsibilities or dependency boundaries are incorrect.
4. Replace implementation whose underlying architecture conflicts with the new specification.
5. Rewrite implementation where a clean reconstruction is materially better than maintaining flawed code.
6. Integrate genuinely required new functionality.
7. Remove obsolete, redundant or superseded implementation.

Do not confuse minimal changes with minimal engineering.

A small workaround on top of incorrect architecture is not an acceptable minimal fix.

If removing several layers and properly reconstructing the underlying responsibility produces cleaner, more correct and maintainable code, perform that reconstruction.

Conversely, do not rewrite functioning components when their existing implementation already satisfies the architecture.

Every meaningful change must serve an actual architectural, functional, security, maintainability or correctness requirement.

Avoid unrelated refactoring.

---

## 7. Mandatory Architectural Discipline

Implement every architectural requirement exactly as established by the plan.

The implementation must preserve the approved distinctions between:

- Shared source functionality and independent runtime environments.
- WindowServer and environment-specific composition.
- DesktopShell and RecoveryShell.
- Normal LoginWindow authentication and independent Recovery startup.
- SetupAssistant and the installation transaction.
- System and Data storage.
- System installation artifacts and Recovery runtime artifacts.
- Normal Debian kernel maintenance and independently versioned Recovery maintenance.
- Ordinary APT package management and the narrowly scoped Recovery deployment responsibility.
- Tilanux EFI ownership and foreign operating-system EFI ownership.

Where multiple consumers need the same functionality, establish one appropriate shared implementation.

Do not duplicate shared logic inside SetupAssistant, Recovery, System Settings or other applications.

Do not make Recovery depend on the installed main system's files, services, kernel, drivers, authentication state, graphics resources or libraries.

Do not achieve runtime independence by launching the normal installed desktop with capabilities disabled.

Source-level reuse must produce genuinely independent runtime dependency closures.

Follow the architecture's source tree and ownership model intentionally.

Independent responsibilities should have independent cohesive owners.

However, do not mechanically create unnecessary folders, libraries, binaries, processes, interfaces or service daemons when a cohesive existing implementation already satisfies the responsibility.

Source organization must reflect actual architectural ownership rather than cosmetic rearrangement.

---

## 8. Binding Product Requirements

The complete architectural specification is authoritative.

In particular, do not deviate from the following established product decisions:

### Platform

- Debian 13 Trixie.
- AMD64 and 64-bit UEFI.
- Official Debian stock kernel packages.
- Standard Linux drivers, modules, firmware and DKMS mechanisms.
- Conventional mutable installed root.
- Standard Debian system services and package management.
- No downstream Linux kernel fork.

### Storage

- Dedicated Tilanux EFI System Partition.
- Separate System, Data and Recovery roles.
- Standard filesystems and mount semantics defined by the architecture.
- No A/B root partitions or immutable system deployments.
- No automatic resizing, formatting or modification of foreign operating-system partitions.

### Boot

- systemd-boot.
- Standard Type 1 boot entries.
- Separate kernel and initramfs artifacts.
- Narrow downstream EFI executable patch only.
- Independent foreign EFI and firmware boot selection.
- Existing Tilanux boot branding.
- Space reveals the intended boot menu.
- Real independent Recovery boot.
- No GRUB, ISOLINUX, legacy BIOS, UKI or custom graphical bootloader.

### Recovery

- One independent native Recovery environment.
- One standalone bootable external Recovery ISO.
- External media includes the verified full offline installation payload.
- Internal Recovery obtains authenticated system installation artifacts online.
- Internal Recovery does not permanently retain a complete compressed copy of the installed system.
- Own independent stock kernel, drivers, firmware, libraries and runtime services.
- Real Wi-Fi, Ethernet, Disk Utility, Terminal, diagnostics and power controls.
- Existing Tilanux theme, wallpaper backdrop, genuine blur, native menu bar and original utility-oriented graphical composition.
- No temporary interactive account, desktop authentication bypass, live session or Try Tilanux.

### Installation and reinstallation

Use one authoritative installation engine.

Fresh installation, data-preserving reinstallation and clean reinstallation are different policies or operations of that engine, not duplicate installers.

For Reinstall Tilanux:

- Provide the native Preserve user data checkbox.
- Enable preservation by default.
- Preserve verified Data and supported recoverable user identities when checked.
- Select clean installation when deliberately unchecked.
- Require separate explicit destructive confirmation before clean System/Data erasure.
- Retain independent Recovery and the dedicated Tilanux EFI role.
- Preserve unrelated and foreign operating-system partitions.
- Never automatically fall back from preservation to clean installation.

Implement every relevant storage, acquisition, identity, staging, cancellation, interruption and recovery contract defined in the architecture.

### Installed system setup

- SetupAssistant is integrated into the installed operating system.
- Legitimate first-start state.
- Standard permanent user-account creation.
- Normal PAM authentication and LoginWindow lifecycle.
- Correct preservation and identity-reconciliation behavior.
- Clean reinstall requires fresh setup.
- No temporary user, cached-password autologin or authentication workaround.

### Updates

- Standard APT and dpkg.
- Normal Debian kernel, driver and firmware maintenance.
- Native Tilanux package ownership and authenticated repository configuration.
- Independently versioned Recovery packages.
- One shared Recovery deployment implementation.
- No custom Update Assistant or competing package manager.
- No operating-system rollback or Startup Repair.

The details in the architecture document are mandatory, including requirements and edge cases not repeated in this execution mandate.

---

## 9. Previous Feasibility Evidence and Verification Policy

Previous engineering investigations and tests have established the technical viability of the intended platform and lifecycle approach when correctly configured.

Do not repeat those investigations solely to answer whether the architecture can work.

Do not spend an entire implementation phase constructing disposable proof-of-concept implementations for functionality whose feasibility is already established.

Do not create new experimental architecture branches, temporary production alternatives or redundant demonstration systems.

Proceed with the actual implementation.

However, feasibility evidence does not establish that newly integrated production code is correct.

Every actual implementation must be verified as required by the architecture.

Distinguish clearly between:

- Existing feasibility evidence.
- Existing verified functionality.
- Newly implemented functionality.
- Actual integrated verification.
- Hardware-dependent behavior not yet demonstrated.

Use existing valid tests and verification infrastructure.

Extend, adapt or replace tests only where necessary to verify changed behavior and architectural requirements.

Verification must be meaningful and directly related to the production implementation.

Do not write excessive tests for individual trivial implementation details merely to increase a test count.

Do not introduce redundant smoke tests that establish nothing beyond successful startup or compilation.

Do not retest upstream platform internals without an actual Tilanux integration requirement.

Do not substitute mocked functionality for actual end-to-end verification.

A simulated network connection, fabricated installation result, synthetic account state or mocked package deployment is not evidence that the real operating-system lifecycle works.

Execute actual relevant integration operations within safe disposable environments.

Where the architecture requires negative-path verification, exercise the actual failure conditions.

Examples include:

- Invalid signatures or artifacts.
- Insufficient staging capacity.
- Incorrect or missing mounted volumes.
- Interrupted installation.
- Interrupted package deployment.
- Stale destructive confirmation.
- Data-preserving reinstallation failure.
- Clean reinstall source protection.
- Independent Recovery boot.
- Actual setup and authentication.
- Kernel and Recovery update behavior.
- EFI isolation and foreign partition preservation.

Use the architecture's required verification contracts rather than inventing a second independent testing mandate.

Investigate genuine unresolved technical blockers when encountered. Do not prohibit necessary engineering investigation.

The restriction is against repeatedly proving established feasibility instead of implementing the system.

---

## 10. Strict C++ Engineering Requirements

Follow the existing appropriate C++ language standard, native framework conventions and established build toolchain.

Write production-quality systems C++.

### Ownership and lifetime

Use clear and intentional ownership.

Prefer:

- RAII.
- Value semantics.
- Scoped resource ownership.
- Standard-library facilities.
- Explicit resource lifetime.
- Appropriate move semantics.
- Well-defined error propagation.
- Meaningful types and invariants.

Use smart pointers where ownership actually requires them.

Do not introduce shared ownership merely to avoid understanding lifetime.

Correctly manage:

- File descriptors.
- Mounts.
- Storage and device handles.
- D-Bus resources.
- Processes.
- GPU resources.
- Graphics surfaces.
- Threads.
- Asynchronous operations.
- Event subscriptions.
- Callback lifetimes.
- Cancellation.
- Service shutdown.

Prevent resource leaks, use-after-free, dangling references, invalid ownership transfers and unsafe asynchronous teardown.

### Correctness

Use appropriate types for storage geometry, sizes, identities and operation states.

Check arithmetic, integer conversions, bounds, alignment and overflow.

Represent destructive policies explicitly.

Do not infer destructive behavior from missing values, ambiguous booleans or invalid states.

Do not use undefined behavior, unchecked pointers, unnecessary unsafe casts or ignored return values to make a component appear functional.

Do not suppress meaningful errors or downgrade errors into success.

Validate external inputs at actual subsystem boundaries.

### Concurrency

Keep long-running work outside rendering and input threads.

Correctly coordinate:

- Network transfers.
- Disk operations.
- Archive extraction.
- Signature verification.
- Package operations.
- UI progress.
- Cancellation.
- Shared state.
- Service shutdown.

Avoid arbitrary sleeps, timing hacks and uncontrolled polling loops.

Use real event, synchronization, operation and lifecycle boundaries.

Do not create unnecessary background services or thread pools.

### Design

Prefer small cohesive responsibilities and direct understandable implementation.

Do not introduce generic abstraction layers without a real requirement.

Avoid:

- Manager-of-managers designs.
- Universal service registries.
- Redundant wrapper libraries.
- Artificial plugin architectures.
- Excessive indirection.
- Duplicate backend interfaces.
- Unnecessary virtual hierarchies.
- Speculative extensibility.
- New dependencies without engineering justification.

Use existing reliable native mechanisms rather than implementing competing facilities.

### Readability and naming

Use deliberate, professional English names.

Keep implementation concise without sacrificing correctness.

Write comments only where they explain non-obvious behavior, important invariants, platform constraints or justified implementation decisions.

Do not fill source files with AI-generated explanations, decorative separators, redundant comments or conversational text.

Do not introduce unnecessary documentation files for ordinary code changes.

Maintain the existing appropriate repository style and professional source quality.

---

## 11. Security and Destructive Operation Requirements

Treat installation, reinstallation, boot maintenance, account handling and package deployment as security-sensitive systems engineering.

The UI is not an authority for privileged operations.

The actual backend must validate:

- Caller identity and permissions.
- Operation intent.
- Target device identity.
- Partition ownership.
- Filesystem identity.
- Mount state.
- Source identity.
- Artifact authenticity.
- Actual required storage capacity.
- Destructive authorization.
- Current transaction state.
- Concurrent operations.
- Relevant topology changes.

Never assume that a partition label, UI selection, arbitrary path or existing metadata record is sufficient authorization.

Prevent storage and path substitution, unsafe archive extraction, command injection, resource exhaustion, malformed metadata and unintended cross-volume operations.

Do not introduce generic privileged shell-command interfaces.

Do not bypass encryption, firmware security, signature verification, normal PAM authentication or legitimate system authorization.

Do not silently disable Secure Boot or substitute unsigned artifacts to achieve a boot result.

Do not write secrets into logs, manifests, state files, repository history, images or inappropriate temporary storage.

Handle actual unsupported conditions explicitly.

Preserve the data guarantees defined by the architecture.

A failed preservation operation must never become an implicit clean installation.

A failed mount must never cause writes to an underlying root directory.

A failed download or signature verification must never cause destruction of the existing installation.

Never modify a user's actual production storage during development verification.

Use appropriately isolated disposable test devices and virtual-machine environments.

---

## 12. Open-Source Reuse, Copyright and Attribution

Reuse established open-source implementations wherever they provide the correct underlying capability.

This may include downloading, inspecting, building, modifying and integrating appropriate upstream source, subject to actual project and redistribution requirements.

Before introducing third-party code or assets:

- Identify their authoritative source.
- Inspect the applicable license.
- Confirm compatibility with the intended use and distribution.
- Retain required copyright and attribution notices.
- Retain required license texts and source obligations.
- Record meaningful upstream provenance.
- Review the actual implementation and security implications.

Do not copy proprietary operating-system source code, proprietary assets, copyrighted proprietary artwork or protected third-party implementations.

External operating systems may serve as references for product behavior and architectural principles, not as permission to reproduce their proprietary implementations or visually indistinguishable interfaces.

Use Tilanux's existing branding, theme, visual components and legally appropriate assets.

Where original Tilanux source requires authorship attribution, use:

Asaad Khan

Do not misattribute existing upstream code or replace its original copyright ownership.

Do not remove upstream license notices merely to make external functionality appear native to Tilanux.

Preserve all applicable Debian, Linux, systemd and third-party obligations.

For downstream systemd-boot changes, maintain a narrow, intentional, reviewable patch with exact upstream provenance.

Do not fork or downstream unrelated parts of systemd.

---

## 13. Removal of Obsolete Architecture

This reconstruction must eliminate superseded mechanisms, not leave them hidden behind configuration switches.

When a new authoritative implementation replaces an old responsibility, remove the obsolete implementation and its remaining active dependencies.

Inspect all affected areas, including:

- Source files.
- Headers and includes.
- Build targets.
- CMake integration.
- Package dependencies.
- Debian maintainer scripts.
- Runtime services.
- D-Bus interfaces.
- PAM and polkit configuration.
- Boot hooks.
- Initialization scripts.
- Resources and translations.
- Application identifiers.
- Workflow definitions.
- Image-construction paths.
- Obsolete tests.
- Incorrect product documentation.

Do not preserve abandoned architecture merely because deleting it requires dependency cleanup.

Do not retain redundant implementations as disabled source code.

Do not implement compatibility layers for experimental architecture that has not been publicly released or does not require supported migration.

Preserve legitimate compatibility for genuinely distributed packages and interfaces where necessary.

Do not remove functioning desktop components, native frameworks or existing useful platform capabilities unrelated to the obsolete architecture.

The resulting repository must reflect one coherent product architecture.

---

## 14. Build, Packaging and Delivery Discipline

Use the repository's existing appropriate build infrastructure.

Use GitHub Actions for the required system builds, package builds and operating-system integration verification.

Reuse successful existing package construction, versioning, signed archive, provenance and publication mechanisms where correct.

Modify them only where necessary to satisfy the new system architecture.

Do not create a competing build system.

Do not change the established toolchain without a demonstrated requirement.

Do not introduce unnecessary dependencies or unrelated infrastructure.

During implementation phases, use on-demand builds and targeted integrated verification as required.

The automated package-building and distribution lifecycle is the final integration phase.

Do not prematurely implement automated upstream monitoring, automatic package reconstruction or public release publication.

Do not mark a phase complete solely because:

- Compilation succeeded.
- A package was generated.
- A service started.
- A virtual-machine desktop rendered.
- A signature was valid.
- A previous CI workflow passed.

The actual relevant architecture requirements must be satisfied and verified.

Do not create a public OS release without explicit authorization.

Do not publish unverified artifacts or promote an unintended package snapshot.

Do not merge into `main`, rewrite Git history or force-push without explicit authorization.

Preserve the existing development branch and meaningful implementation history.

---

## 15. Session Continuity and Context Management

This implementation may continue across multiple sessions and context windows.

The authoritative architecture and execution mandate must remain available in the repository.

At the beginning of every resumed execution:

- Read the authoritative architecture and applicable agent instructions.
- Read this execution mandate.
- Read the current compact `tasklist.md`.
- Inspect the actual branch, HEAD and working tree.
- Recover actual implementation progress.
- Locate the incomplete authorized phase.
- Continue its remaining implementation and verification.

Do not rely solely on conversation summaries or previous model claims.

Treat actual committed source, working-tree changes, current task register and verification evidence as the execution state.

Do not regenerate the implementation register after every interruption.

Do not mark incomplete engineering work as complete to simplify continuation.

Do not restart completed work unnecessarily.

Do not make the architecture or implementation scope progressively smaller after context compaction.

Maintain the complete original requirements regardless of session length.

If an interruption occurs mid-phase, preserve valid existing changes, identify actual incomplete operations and resume from the correct point.

---

## 16. Blocker and Decision Policy

Resolve normal engineering problems autonomously.

Do not repeatedly stop for decisions already defined by the architecture.

Do not ask the maintainer to decide routine implementation details that can be resolved through competent investigation of the actual source and upstream facilities.

If a genuine technical blocker appears:

1. Identify the exact failed requirement.
2. Establish the actual cause through evidence.
3. Investigate appropriate solutions within the approved architecture.
4. Reuse or refactor existing implementation where appropriate.
5. Implement the correct resolution where it remains within scope.
6. Verify the actual resolution.

If no conforming solution can be established, report the blocker accurately.

Do not silently:

- Drop the requirement.
- Replace it with a weaker implementation.
- Introduce a competing architecture.
- Disable security.
- Suppress the failing verification.
- Mark the requirement complete.
- Advance past a mandatory phase gate.

A material product or architecture change requires explicit maintainer authorization.

Hardware-dependent limitations must be honestly distinguished from software defects and verification that remains outstanding.

Do not fabricate successful tests or hardware compatibility.

---

## 17. Phase Completion Report

At the end of each authorized phase, provide a concise engineering handoff containing:

- Completed phase and architectural scope.
- Meaningful integrated changes.
- Existing implementations reused or preserved.
- Components relocated, refactored, rewritten or removed.
- Relevant commits and branch state.
- Actual verification results and evidence.
- Genuine remaining limitations or blockers.
- Current phase status.
- Next approved architectural phase.

Do not provide inflated progress percentages, unnecessary narration, repetitive summaries or unsupported completion claims.

Update the compact implementation register with the corresponding durable information.

Then stop and await the maintainer's explicit continuation instruction.

---

## 18. Definition of Success

Success is the complete implementation and verified integration of the operating system defined by the authoritative architecture document.

It is not:

- A partial approximation.
- A collection of loosely integrated components.
- A successful compilation with incomplete functionality.
- A prototype demonstrating feasibility.
- A collection of new abstractions over obsolete architecture.
- An implementation that preserves redundant systems.
- A reduced interpretation of the specification.
- A prematurely completed task register.

Prioritize correctness, architectural coherence, security, real functionality, maintainability and preservation of the working native platform.

Do not simplify requirements to save tokens, reduce session duration or obtain an easier verification result.

Do not add unrelated functionality to demonstrate engineering sophistication.

Implement precisely what the architecture requires, completely and professionally.

---

## 19. Begin Execution

Read the complete authoritative architecture document and this execution mandate.

Inspect the actual repository and applicable agent instructions.

Preserve the historical `Task.md` as read-only context.

Create or reconcile the persistent `AGENTS.md`.

Create the new compact phase-oriented `tasklist.md`.

Establish the actual implementation baseline and reconcile existing valid work with the approved architecture.

Begin Phase 0 as defined by the architecture document.

Complete its required integration and evidence gate.

Stop at the phase boundary.

Do not begin Phase 1 until explicitly instructed to continue.