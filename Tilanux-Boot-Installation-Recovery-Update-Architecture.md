# Tilanux — Native Boot, Installation, Recovery and System Update

## Architecture and execution specification

Repository: https://github.com/Tilanux/tilanux  
Audited baseline: [e8e86a5709300282815a9ba53d6a1563fb55a9a3](https://github.com/Tilanux/tilanux/commit/e8e86a5709300282815a9ba53d6a1563fb55a9a3)  
Date: 16 December 2026  
Project owner: Asaad Khan  
Status: Engineering proposal for the next implementation phase; not an implementation report.

# Part I — Direction and baseline

## 1. The actual change

Tilanux must cease to be distributed and maintained as a Debian live desktop that can be copied to a disk and subsequently modified by ordinary package upgrades. Debian and Linux remain its upstream engineering foundations. Tilanux owns the installed system's identity, boot contract, immutable release composition, installation, recovery, update transactions, trust, and system/user-software boundaries.

The native desktop reconstruction is the baseline to preserve, not a subsystem to rebuild again. The lifecycle of that desktop is the subject of this phase.

The intended experience is a clean UEFI boot, a distinct installation/recovery environment, a separate first-boot setup, and a system-owned transactional update assistant that completes system changes across a restart. Use Tilanux's own visual language and assets throughout; take inspiration from the lifecycle and interaction principles of established operating systems, not their proprietary artwork, interface layout, or implementation.

A successful phase produces a genuinely different system architecture, not hidden GRUB, a renamed live ISO, a graphical APT frontend, a copied desktop reduced by purge scripts, or a collection of new scripts compensating for an old installation model.

## 2. Decisions carried from the discussion

| Subject | Binding direction |
|---|---|
| Firmware | UEFI only; GPT for new Tilanux installs. No legacy BIOS or CSM paths. |
| Boot | Prefer upstream systemd-boot and signed Unified Kernel Images (UKIs); no GRUB, Syslinux, ISOLINUX or self-written general bootloader. |
| Experience | Existing Tilanux metallic brand mark and Plymouth theme; normal graphical startup, recovery and boot selection available. No misleading progress bars. |
| Media | No live desktop and no Try option. A dedicated offline installation/recovery medium and smaller network recovery medium. |
| Local recovery | Installed independently bootable recovery environment retaining a compressed complete, authenticated offline OS payload. |
| First boot | Separate native Setup Assistant; account setup does not occur inside disk installation. |
| Kernel | Follow a supported upstream Debian kernel stream, own integration configuration and patches, build and distribute Tilanux-approved kernel packages. Do not maintain a needless permanent Linux fork. |
| OS updates | Native system update service and Update Assistant, cumulative authenticated OS releases, background download/staging, restart, health verification, rollback. No host APT transaction under the assistant. |
| Storage | System and data logically separate within one main storage pool. Do not allocate two permanent OS slot partitions. Keep independently bootable recovery. |
| Third-party software | Separate installation and update lifecycle from the OS. Flatpak, supported native bundles, and isolated Debian package environments. No third-party overwrite of OS files. |
| Build | Preserve Debian packages as construction/SDK inputs and reuse the existing package pipeline. Build and integration verification through GitHub Actions. |
| Release | One authoritative release identity across kernel, system, recovery, install and update artifacts. No public OS release without separate authorization. |

These decisions override the earlier reconstruction mandate only where that mandate explicitly excluded this lifecycle work. All other protections, attribution, native platform and quality requirements remain.

## 3. Findings grounded in the repository

The source audit was pinned to the commit above, rather than a mutable branch. I retrieved 88 selected source/configuration/workflow files, covering the main lifecycle implementation and its dependency boundaries, and examined the relevant subtree inventories. This is a source-level architectural audit, not a claim that every application or all transitive Debian package scripts were opened line by line. No builds, disk operations or repository writes were performed for this planning exercise.

The user has confirmed the delivered OS works on their test machine. That is evidence for preserving the existing desktop, not evidence that a new deployment architecture is already working.

| Finding | Current source / evidence | Required disposition |
|---|---|---|
| A real native platform exists | `System/Library/Frameworks/{Foundation,TilanuxUI,SystemServices}`; `CoreServices/WindowServer`, `LoginWindow`, `FileServices`, `DesktopPortals`; `Services/Session` | Preserve and integrate; no replacement desktop toolkit, compositor or shell. |
| Coordinated package graph | `Distribution/Debian/versions` declares 31 source projects and source directories; `tilanux-desktop/debian/control` defines transitional `tilanux-desktop` and `tilanux-system`. | Reuse component versions, build order, fingerprints and SDK packaging; split image composition by purpose. |
| Live image defines product | [Distribution/LiveImage/README.md](https://github.com/Tilanux/tilanux/blob/e8e86a5709300282815a9ba53d6a1563fb55a9a3/Distribution/LiveImage/README.md), `build.sh`, `config/package-lists/desktop.list.chroot` | Replace entire live-image construction path. The installed root and recovery root must be built independently. |
| Kernel is generic upstream | LiveImage README identifies generic Debian kernel; package list describes existing firmware, microcode, Mesa, PipeWire, input and media stack. | Introduce an approved kernel source/config/patch/build pipeline; retain hardware coverage. |
| Live mode modifies authentication | `0086-tilanux-dm` configures autologin; `0087-tilanux-live-session` adds a passwordless PAM rule for the live username and disables blank/idle suspend; README describes compositor lock bypass for `/run/live/medium`. | Remove live-mode checks and hooks from new product, not simply stop displaying the desktop. Never carry those authentication exceptions into installed or recovery systems. |
| Installer is tied to live desktop | `Distribution/Installer/src/Main.cpp` gates autostart on `/run/live/medium`; `Pages.cpp` explicitly offers Try, account and installation settings; `InstallerWindow.cpp` uses session services and returns to live desktop. | Replace lifecycle and UI flow. Retain useful native UI building blocks, localization, validation and backend communication patterns. |
| Disk planning exists but models a mutable root | `common/Partitioning.cpp` supports BIOS boot, swap, ext4/Btrfs/XFS, arbitrary mount roles; `daemon/Layout.cpp` reads sfdisk/lsblk JSON; `Disks.cpp` discovers/excludes disks. | Rework role-based planning; reuse tested parsing and safe low-level storage code where suitable. |
| Installer authorization is insufficient as a new lifecycle boundary | `daemon/InstallerService.cpp` authorizes system bus sender via polkit, rechecks options before execution; current `org.tilanux.installer.policy` allows active sessions. | Keep typed IPC and revalidation concept, redesign restricted recovery access, identity-bound authorization and exact destruction confirmation. |
| Installer copies, mutates, purges | `daemon/InstallJob.cpp` uses unsquashfs on the live image, mounts chroot filesystems, configures locale/host, creates user with useradd/chpasswd, removes live packages, installs GRUB, then updates initramfs. | Replace copy/configure/purge/chroot path with verified deployment activation. Do not run a second OS package install on the target. |
| Boot package install is a separate trust path | `InstallJob.cpp` mounts the live medium into target and writes a temporary `deb [trusted=yes]` file source for bootloader package installation. | Remove from new installer. Every target byte must derive from authenticated release inputs; local media is not automatically trusted. |
| GRUB is pervasive | `Plan.cpp` selects grub-efi-amd64/arm64 or grub-pc; `InstallJob.cpp` uses GRUB bootloader ID debian, enables os-prober; live hooks, package lists, Plymouth maintainer scripts and verification workflows reference GRUB. | Comprehensive removal of executable product and build dependencies, with historical/migration references explicitly distinguished. |
| Branded splash handoff already works | `Distribution/Boot/Plymouth/tilanux-logo`; `LoginWindow/daemon/Daemon.cpp` deactivates Plymouth and quits retaining splash after greeter readiness. | Preserve assets and correct handoff; eliminate GRUB-specific package hooks and integrate into signed boot artifact construction. |
| Update system currently mutates packages | `SystemServices/SystemConfiguration/packagekit/Updates.cpp` calls GetUpdates, RefreshCache and UpdatePackages with trusted flag; `Session/tilanux-services/softwareupdate/SoftwareUpdate.cpp` owns check interval, notification and restart suggestion from session process; current Settings page consumes it. | Remove PackageKit from managed OS update path. Replace user-session authority with one durable privileged system service, keep native Settings surface and session notifications as clients. |
| Existing package installer helper can mutate host | `SystemConfiguration/packagekit/Installer.cpp` resolves and installs packages; `tilanux-system` depends on PackageKit; live list explicitly includes it. | Inventory all consumers, replace host mutation functionality with scoped supported mechanisms or remove obsolete features. |
| Tilanux APT already has signed archive and state verification | `Distribution/Debian/debian/{build,fingerprint,publish,preflight}.sh`; `.github/workflows/build.yml` plan/build/repository/install/deploy/snapshot/verify/upgrade stages. | Preserve and harden construction archive/reuse and installed SDK test; change its authority over a deployed host. Preserve corrected stale-publication rejection. |
| Installed host presently receives Tilanux APT | `tilanux-desktop/debian/tilanux.sources` configures trixie-nightly at tilanux.github.io/apt and Signed-By keyring. | Do not install an active system package source on managed deployments. Retain dedicated build and development environments. |
| Existing app/data integration | `tilanux-core/debian/postinst` creates shared `/Applications` with sudo group/default ACL and `/Volumes` with sticky directory; LaunchServices ApplicationRegistry scans XDG app directories and bundles. | Preserve supported native app install and discovery across updates. Map persistent app storage explicitly; do not invent a second registry or silently change permission model. |
| Disk management already uses UDisks2 | `System/Applications/DiskUtility/src/udisks/{Model,Operations,Guard}.cpp` | Share common disk identity/guard primitives and retain native recovery Disk Utility. Normal disk UI must protect managed volumes. |
| Current ISO checks assume live model | `.github/workflows/live-iso.yml` verifies exact package/revision and uploads ISO, checksums, package manifest, provenance; release workflow publishes ISO. | Replace artifact composition and verification, not the provenance rigor. |
| Existing smoke test does not validate firmware chain | `.github/workflows/smoke-test.yml` extracts GRUB cmdline/kernel/initramfs and boots QEMU using -kernel/-initrd/-append. | New testing boots real media and installed disks via OVMF, including selection, fallback and actual installer. Direct kernel boot no longer counts as lifecycle acceptance. |
| Public instructions describe legacy product | README, Documentation/building.md, architecture.md, SDK.md, Website/install/index.html, Website/download/index.html. | Update only after new architecture works. No premature claims, broken links or new branding. |

All references to code below are relative to this pinned tree. Implementers must use a fresh checkout, verify the revision and reconcile any subsequent changes rather than overwrite or duplicate them.

## 4. What is not being replaced

- Foundation, LaunchServices, CoreGraphics (including its independent link/render contract), TilanuxUI, SystemServices and the native SDK.
- WindowServer, embedded SystemUIServer, menu bar, Dock, application activation, appearance and window lifecycle. Do not split SystemUIServer out to solve recovery.
- FileServices, DesktopPortals, LoginWindow normal authentication, system session, accessibility infrastructure, input, internationalization and settings ownership.
- Files, System Settings, System Information, Activity Monitor, Disk Utility, Terminal, Text Editor, Preview, Video Player, Calculator, Calendar and Clock. Preserve their functionality as integrated OS applications.
- Hardware-driven animation and GPU lifetime fixes, motion wallpaper/AV1 pipeline, cross-application controls, document panels, keyboard and resource measurements.
- Existing branding, source structure rationale, dependency-aware CI, package signing, version transitions, independent SDK client and upstream attribution.

The new product must still deliver and test the complete desktop. Software Update, Disk Utility, app discovery, setup/login, service lifetimes and configuration need targeted changes because the platform contract changes. Do not reopen completed GUI redesigns without a concrete defect.

## 5. Architectural baseline and rejected approaches

Choose one deployment engine, not a chain of overlapping ones. The recommended starting architecture is **OSTree-managed versioned system deployments on one main filesystem, with shared persistent state and independently bootable recovery**. OSTree has native content-addressed objects, immutable deployment identities, versioned deployment/rollback operations, deltas, shared /var and /etc merge semantics. It is not a package manager and does not require two physical root partitions.

Use a conventional well-supported filesystem (ext4 is the initial recommendation) unless tests demonstrate a specific indispensable benefit for Btrfs. Btrfs is not a second rollback engine. If chosen, specify filesystem-level duties only. Do not stack root snapshots, an OSTree rollback, an alternate A/B updater and a custom restore tool over the same state.

systemd-sysupdate is a serious alternative for versioned disk/directory/file resources but is not automatically an incremental content store or a complete mutable-state and rollback design. Evaluate it only if the preferred deployment engine cannot meet the binding boot/integrity/incremental-transfer requirements, and only against identical acceptance gates. No two engines in production; no homemade binary delta format, manual recursive file replacements or custom fragile transaction manager.

The installed OS may retain the current, previous known-good and staged deployments as logical versions using shared blocks or objects. That is not the rejected permanent partition A/B layout. Some duplicate storage is unavoidable: a system cannot promise rollback to an earlier kernel and userland while discarding those bytes.

The precise deployment/UKI integration is a real engineering risk. A standard OSTree install uses deployment-specific boot arguments. A signed generic UKI with an embedded command line does not necessarily accept such arguments from an external entry under Secure Boot. No design may declare that conflict solved by configuration naming alone. The binding prototype in Part III resolves it before implementing the rest of the stack.

## 6. Architecture at a glance

```text
Debian upstream (verified source, package snapshots) + Tilanux source and patches
                         |
             pinned package / kernel construction
                         |
        signed construction archive + exact dependency closure
                         |
              release composition and verification
               /             |              \
    OS deployment commit     recovery root     signed boot artifacts
         |       |                 |                   |
         |     content deltas      +-------------------+
         |       |                 |
         +-- full offline bundle --+-- offline/online media
                 |                  |
           authenticated release metadata
                 |
           shared deployment engine
          /            |             \
     fresh install   OS update      recovery restore
          |            |              |
          +----- versioned system ----+
                 shared persistent data
                 independent recovery
```

Tilanux owns policy, state transitions, interfaces, build composition, UI, recovery orchestration and compatibility. Mature upstream primitives perform storage, cryptography, network transport, hardware discovery, service supervision and deployment mechanics. Calling those primitives is not a weakness; copying their implementations to make them look native is.

# Part II — Engineering governance and source ownership

## 7. Mandatory engineering rules

1. Begin with a baseline inventory and actual source dependency/consumer graph. Record the real reason to preserve, refactor, replace or remove each lifecycle component, not just a proposed file name.
2. Reuse → simplify → refactor → rewrite → remove. Choose the smallest clean architecture that satisfies the complete requirements. Minimal change never means layering extra logic over a fundamentally wrong model.
3. Never suppress symptoms with delay, hidden menu, fake percentage, broad exception, masked service failure, hardcoded machine identifier, shell workaround or duplicated state authority.
4. Address root cause and delete superseded implementations in the same migration, after their last legitimate consumers are migrated. Avoid indefinitely keeping both production paths.
5. Do not invent frameworks, a new package manager, bootloader, crypto library, installer distribution or networking stack. Extend existing Foundation/SystemServices when a reusable capability actually belongs there. Keep lifecycle-specific policies with the distribution subsystem.
6. Native compiled code follows existing C++20 patterns, Foundation types, typed D-Bus, TilanuxUI and system-service conventions. Shell is appropriate for deterministic package construction and build/CI tasks, not a sprawling privileged runtime. Use argument vectors, not interpolated shell commands.
7. No fake stubs, permissive test bypasses in shipping builds, hardcoded success, unimplemented UI actions or simulated disk results in production.
8. Respect licensing; new work attributable to Asaad Khan, third-party authors and licenses retained. Do not mass-rewrite upstream notices, remove required source offers or represent reused code as self-authored.
9. Use GitHub Actions for build/test and artifact verification. Static source review locally is fine; do not depend on a developer's local VM, credentials, packages, test disks or machine state.
10. Maintain a migration/decision/evidence register outside production source as appropriate. Each requirement gets a disposition, file references, tests and results. Never mark unsupported behavior verified.
11. Do not alter unrelated desktop visuals or functionality, nor delete an application or device capability merely to make the new image smaller.
12. Do not publish public OS releases or automatically change installed users to the experimental update channel in this phase.

## 8. Candidate source organization

Use existing names and responsibilities first; settle exact paths after the inventory. This is a target mapping, not an instruction to churn every directory.

```text
Distribution/
  Boot/                  # Plymouth, systemd-boot integration, UKI construction
  Kernel/                # pinned sources, config fragments, patch series, build policy
  Deployment/            # authoritative deployment integration, transaction/boot state
  Installer/             # native recovery installer & installation policy
  Recovery/              # restricted runtime, recovery tools, image and payload policy
  Images/                # independent root composition, offline/network media assembly
  Releases/              # canonical release schema, publication and verification
  Debian/                # packages, component manifest, signed construction archive
System/
  Library/
    CoreServices/
      LoginWindow/
      SetupAssistant/    # normal first boot only
      UpdateAssistant/   # native system-update/restart UI, not root authority
      WindowServer/
      ...
    Services/
      ...                # system update daemon if this is the established service home
    Frameworks/          # shared typed clients, shared primitives only
  Applications/
    SystemSettings/
    DiskUtility/
    ...
Developer/Tools/         # SDK / isolated developer package installation
Documentation/           # architecture, supported install, recovery, update, deployment
Website/                 # accurate download/install paths and requirements
.github/workflows/       # existing package graph plus lifecycle workflow(s)
```

Keep existing Distribution/Boot/Plymouth. Keep the existing Distribution/Installer name; refactor within it. Retire Distribution/LiveImage once replacement media is verified and all consumers are removed. Do not create a second service for every update step or move SystemUIServer. The deployment engine is a library/integration boundary; root operations are mediated by the responsible daemon, not by a generic root command runner. Avoid ambiguous duplicate names such as a shell update controller and a separate update agent that both manage release state.

## 9. Open-source components: what to reuse, what to own

| Component | Use | Tilanux ownership |
|---|---|---|
| Linux, Debian kernel packaging | Upstream kernel and maintained stable/security patches, Debian packaging/toolchain | Source revisions, config/patch review, reproducible kernel packages, release gating and ABI policy |
| systemd-boot, systemd-stub, ukify, kernel-install as appropriate | UEFI boot selection, UKI format/build, boot counting | Signed artifact policy, brand splash, installation and boot entry lifecycle, fallback health gate |
| shim / firmware trust where supported | Compatible verified UEFI chain | Document real key enrollment, revocation and supported machines. Do not ship downstream private keys or assume Debian/Microsoft trust extends to Tilanux automatically. |
| OSTree (preferred) | Commit/object store, deployment/rollback, deltas and config merge | Release signing, validated boot binding, recovery/install and update policy, data migration, UI clients |
| composefs/fs-verity if available | Runtime verified read-only deployment tree | Required integrity design and actual supported configuration validation, fail-closed behavior |
| mmdebstrap, APT, dpkg | Construct pinned, independently composed roots and SDK environments | Package manifests and reproducibility, no managed-host APT updates |
| util-linux, libfdisk/sfdisk, udev, UDisks2 | Device identity, GPT/storage operations, filesystem discovery | One role-based plan, safety checks, confirmation and recovery/normal protection |
| cryptsetup, systemd-cryptsetup | Encryption primitives where offered | Key handling, install unlock, recovery and rollback integration |
| e2fsprogs / dosfstools; optionally Btrfs tools | Supported filesystem construction/repair | Select one validated main root filesystem, capacity policy |
| xorriso, mtools, compression tools | UEFI bootable USB/ISO assembly and compressed recovery payload packaging | Dual media composition and authenticated artifact manifest |
| NetworkManager, existing Tilanux network stack | Wired/wireless network setup; existing client interfaces | Minimal recovery network UI, retry/offline policy |
| Existing Foundation transport or well-maintained libcurl | HTTP/TLS and resumable transfer | Authenticated manifest, bounded downloads, redirects, policy and storage limits |
| systemd/logind/polkit/PAM | Supervision, sessions, power and authorization | Lifecycle-specific policy and callers, no live bypass |
| Plymouth | Early graphical splash | Preserve existing Tilanux art and handoff |
| Flatpak, portals, existing LaunchServices | Third-party application lifecycle | Native integration, persistent locations and security scope, independent update policy |

Do not adopt a complete generic distribution installer, a second desktop, or an entire external OS update product just to rename its UI. Do not copy Apple, Microsoft or Android proprietary source or assets. A native Tilanux product is defined by its ownership boundaries and lifecycle, not by rewriting proven low-level software.

# Part III — Binding architecture validation before production implementation

## 10. Mandatory prototype (architecture gate G0)

Perform a small end-to-end architecture spike using the actual Debian 13/trixie tool versions and selected kernel configuration. Use CI with throwaway virtual disks. No speculative production scaffolding around an unproven engine.

The spike must demonstrate all of these as a single system:

- Build and sign two distinct minimal commits A/B, each with a matching kernel/initramfs/modules and version marker; compose full offline closure and incremental transfer using upstream APIs/tools.
- Install A onto one GPT data pool with independent recovery role and ESP. Boot it through actual OVMF -> chosen boot manager -> selected UKI -> selected verified deployment.
- Stage B without modifying A or personal data. Prove boot selection matches B exactly (not simply kernel B on userland A). Reboot into B. Confirm A data and stable user identity preserved.
- Simulate early kernel/root failure and late userspace health failure; demonstrate retry limit and boot of actual A with corresponding modules, not an arbitrary old kernel.
- Prove trust chain under Secure Boot using a controlled test trust store: images, cmdline and authenticated deployment selection must agree; tampered release metadata/content, untrusted UKI, mismatched deployment, unauthorized root selection cannot silently boot as a trusted release.
- Demonstrate recovery boot independent of a broken or absent main system; import A offline with no network and reinstall safely.
- Demonstrate downloaded deltas refer to correct source/target commits, missing-object fallback and integrity, no unsafe activation of partial target.
- Demonstrate power interruption before/after deployment finalization and boot entry writes. Result must be prior valid version, complete new version, or explicit recovery; never an unusable menu with both versions lost.
- Demonstrate shared /var and deployment-specific /etc behavior, protected /usr, exact persistent application storage, presence of package metadata for the booted release, and rollback after compatible data change.
- Determine host packages and compile options actually needed (OSTree support for composefs/signatures, kernel fs-verity, ukify version, shim/systemd-boot behavior, required crypto algorithms, root discovery).
- Measure full/import/staged/rollback storage, boot file footprint, actual transfer size and restart time. Use measurements to set installer space rules and retention.

Artifacts: decision record, minimal build/test CI logs, manifest examples, actual boot IDs and deployment digests, exact dependency versions, every failed experiment and selected approach. G0 succeeds only if all binding architectural properties are met; it is not a pass because an unsigned guest booted once.

## 11. Resolve the UKI/deployment binding explicitly

A UKI can embed a signed kernel, initramfs, OS metadata, microcode, splash and command line. The signed release manifest must bind the UKI digest and release identifier to the exact deployment commit and module tree. Generic media must work on multiple machines without embedding a per-machine root UUID at build time. Conversely, allowing an arbitrary unsigned command line or blindly trusting a mutable ESP entry lets the boot path select the wrong deployment.

Investigate supported OSTree boot integration first. OSTree deployment instances and their root-selection arguments can vary by machine; UKI filenames alone do not authenticate selection. A viable architecture must define how an early verified boot program resolves the eligible local deployment for the authorized release, how ambiguity or missing roots fail, and how existing OSTree prepare-root verification is retained. Prefer upstream supported mechanisms. If a narrow Tilanux initramfs integration is necessary, it must be auditable, validate signed release/deployment identity before mounting it, reject arbitrary init/root/verification overrides under Secure Boot, and use the deployment engine rather than implement a second engine.

Do not generate per-machine vendor-signed binaries on the installed system (which would require exposing private signing keys). Do not assume machine-specific external boot arguments are honored when an embedded UKI command line is present. Do not use unauthenticated locator files as proof of release authenticity. A locator may help find the candidate pool, but the verified boot chain must validate the final candidate; handle duplicate cloned disks, encrypted pools and removable media deliberately. A Secure Boot chain that starts a signed kernel then trusts arbitrary root bytes is not sealed system authenticity.

Exact root discovery, signed manifest location, deployment identity, allowed arguments and rollback attempt state are G0 deliverables, including a threat model. If OSTree and UKIs cannot satisfy the requirements with a maintainable integration, test the alternative in Section 5. Do not silently downgrade the architecture; report the blocker before proceeding with a weaker model.

## 12. Trust model and platform limitations

Treat these mechanisms separately:

- Release authenticity: authenticated Tilanux metadata with pinned trusted key(s), correct release/channel/architecture identity, content hashes and anti-replay policy.
- Firmware authenticity: firmware verifies the boot manager/EFI executable using a recognized trust chain. Custom Tilanux binaries are not automatically trusted by PCs. Support real documented enrollment or a suitable signed shim-based chain; test availability and compatibility. Firmware vendor-controlled Secure Boot keys and db/dbx are not yours to replace.
- Booted deployment integrity: signed UKI authorizes matching release data; authenticated immutable tree verified during early boot/runtime by proven mechanisms (e.g. verified composefs/fs-verity when supported). A read-only filesystem mount is protection against accidental writes, not cryptographic authentication.
- Disk encryption: confidentiality and unlock authorization for persistent data. It does not replace authenticity or integrity. Do not expose secrets in recovery, logs or boot parameters.
- Data migration: authorization and consistency for local state. User configuration may be writable but must not be able to arbitrarily override required trust/boot policy.
- Physical control: commodity PCs may permit booting external media or physically changing disks. Secure Boot enrollment, firmware configuration and encryption change that threat model. Recovery is not a way to bypass encryption.

First test controlled Secure Boot. Document production trust/enrollment path and unsupported hardware distinctly; do not claim universally enabled Secure Boot or equivalence to Apple hardware roots of trust. Explicit non-Secure-Boot support may be offered with accurate state reporting, but must still verify release content and never pretend to provide hardware-anchored boot authenticity. Unsupported secure combinations fail clearly; never automatically disable Secure Boot.

The phase must solve verifiable deployed integrity for the claimed support profile. If a particular upstream capability is unavailable in Trixie, report the actual limitation and choose a maintained solution at G0; do not relabel read-only as sealed. Protect key rotation and revocation without making all existing recovery media silently trust a revoked signer. No private signing material in an ISO, initramfs, client, public repository or untrusted CI job.

# Part IV — Storage, state and deployment

## 13. Physical storage

| Role | Format / ownership | Contents |
|---|---|---|
| EFI System Partition | FAT32, standard GPT ESP, safely shared where appropriate | Tilanux EFI executable, signed current/previous/staged/recovery UKIs, boot metadata; no private keys. |
| Tilanux storage pool | G0-supported filesystem, optionally inside LUKS2 if supported | Object store, logical OS deployments, persistent data and app installations, state, staging. |
| Tilanux Recovery | Independent supported filesystem, normally ext4, distinct GPT identity | Authenticated recovery runtime and compressed complete offline OS payload, protected recovery metadata. |

No fixed A/B root partitions; no separate /home partition merely to imitate another OS. Shared capacity allows data and multiple OS versions to coexist. Recovery must survive main-pool corruption, but cannot survive physical disk failure. It is not a backup.

Reuse existing ESP only if valid and has capacity for simultaneous current, previous, staged and recovery UKIs and safe-write headroom. Never format a shared Windows ESP, delete unrelated EFI paths or replace unrelated fallback executable. An inadequate ESP may require supported additional boot storage (e.g. XBOOTLDR if validated) or clear refusal/documented remediation; no blind resize or destructive deletion. Three-role layout is the default for a fresh erased disk, not an instruction to repartition every existing disk.

AMD64 UEFI/GPT is the actual delivery target. Existing arm64 source conditions should remain architecture-correct; no claim of ARM64 support without artifacts and tests. IA32 firmware, BIOS/CSM and unsupported machines must be rejected clearly. Multiple disks and dual boot are ordinary cases.

## 14. Capacity and disk identity

Calculate minimum capacities using measured artifact closure, decompressed/import working set, simultaneous bootable deployments, update staging, recovery root and full compressed payload, safe recovery replacement headroom, filesystem overhead and working reserve. Recheck before destructive action and before activation. Deduplication, compression and sparse files are not guarantees. Reserve or bound downloads. Distinguish space exhaustion from corruption; never delete user files or foreign OS to make space. Prune only known unreachable deployment objects under retention policy.

Identify disks by stable udev topology, major/minor, disk/partition GUIDs, serial/WWN where available, geometry and current partition generation, not /dev/sdX or labels alone. Re-identify before every sensitive operation; detect replacement/hot-unplug, lock mutation, reject ambiguity including cloned UUIDs. Validate 512e/4Kn, alignment, bounds, integer overflow and disappearing devices. Work in private mount namespace with explicit ownership of each mount. Confirm actual planned affected disks and preserved partitions.

## 15. Logical system and data separation

Use engine-owned layout. In OSTree the object store, stateroot, versioned /usr and /etc and shared /var govern implementation. Preserve FHS compatibility; do not invent Apple directory aliases.

| State | Required authority |
|---|---|
| System executables, libraries, fonts, firmware, native system apps | Verified read-only deployment, no host runtime package install. |
| Kernel, modules, initramfs, boot policy | Release-bound boot artifact and matching verified deployment. |
| Distribution configuration defaults | Versioned defaults (e.g. /usr/etc), supported configuration merging. |
| /etc | Deployment-specific; preserve legitimate administrator changes, migrate security-critical policy and avoid stale credential/auth configurations across rollback. |
| Account/group identities, authentication | Stable UIDs/GIDs, protected consistent credentials across retained bootable deployments. |
| /home | Persistent, engine-supported mapping e.g. /var/home, normal home path. |
| /var/lib | Shared only after per-service classification, compatible state migration; new image does not overwrite local service data. |
| /var/log and diagnostics | Bounded persistent evidence with access controls. |
| /var/cache, update staging, temporary data | Explicit bounded/reclaimable space; /run volatile. |
| dpkg metadata and package manifests | Exact booted version; never share a writable dpkg database describing a different deployment. |
| /Applications, user bundles | Existing root-owned ACL-controlled shared directory/per-user roots persist; never privileged system library search path. |
| Flatpak and isolated environments | Persistent system/user app installations and app data, separate from OS. |
| /usr/local | Explicit local/developer role if supported, no privileged PATH/library hijack. |
| /Volumes and media | Runtime mounts, existing permissions; never copy mounted contents into deployment. |
| Machine-id, host keys, network credentials, local auth secrets | Unique protected persistent identity, not cloned from builder. |

Every package maintainer script, native component, upstream service and systemd unit needs state/write inventory: /etc, /var, /usr, /home, /Applications, /Volumes, /run, XDG paths, symlinks, tmpfiles/sysusers, StateDirectory, caches and triggers. Include AccountsService, polkit, NetworkManager, Bluetooth, hostname/timezone/locale, PAM, printer services if shipped, shader caches, MIME, icon, font, alternatives, ld cache, locale generation and Flatpak. Record owner, initialization, schema, lifetime, compatibility and cleanup. OSTree's shared /var does not reapply files on upgrade; use idempotent service initialization/migrations rather than target-side postinst. Versioned package metadata must report actual system version to diagnostics. No blanket copy or bind of old /etc or /var.

## 16. State migration and rollback

Define compatibility ranges and idempotent ordered state transitions for skipped releases. Use additive/backward-compatible schema migration where possible. Defer irreversible actions until health acceptance; service-specific transactional backup/restore only when needed. Never globally revert /var or /home; OS rollback must not revert user documents or passwords. If state cannot be safely rolled back, block candidate activation until the migration is designed correctly. Preserve UID/GID, credentials, local configuration, network, language, hostname, timezone, app settings and encryption across update/reinstall-preserving-data. On new install generate unique machine identity and keys; no template passwords/keys. Recovery accesses encrypted data only as required and explicitly authorized.

## 17. Shared deployment mechanism

One engine interface: verify release; acquire/import complete authenticated object closure or delta; check compatibility; create verified deployment; inspect current/previous/staged; prepare boot artifact; activate safely; assess health; roll back; prune unreachable versions; expose progress/errors. Install on empty pool, update existing pool and reinstall from recovery all execute this same contract. Offline bundle is transport for the same commit, not another root-copy format.

Storage initializer owns GPT/format/encryption on install; ordinary update never repartitions. Boot integration owns ESP/NVRAM entries; deployment identity determines exact eligible version. Persist durable transaction intent and reconcile actual state after interruption. Use engine atomic primitives; orchestrate across filesystems because FAT ESP, recovery and main pool are not one atomic transaction. UI state is never authoritative proof.

# Part V — Kernel and UEFI startup

## 18. Kernel ownership and security maintenance

Initially follow supported Debian trixie kernel source/package stream with Debian security maintenance. Pin source revision, signed source metadata and package provenance. Distribution/Kernel records configuration diff, minimal reviewed patch series, build policy and acquisition; not permanent full source fork. Prefer maintained Debian config/packaging. Audit required EFI stub, filesystems, integrity, crypto, DRM/KMS, DMA-BUF, GPU support, Intel/AMD/NVIDIA firmware, SOF audio, wireless/Bluetooth, USB, input, NVMe/storage, namespaces/AppArmor, zram, power and virtualization; do not strip support to reduce media size arbitrarily.

Each downstream patch has rationale, origin/upstream status, tests, removal criterion. On upstream releases assess changelog/CVEs, config and patch rebase, kernel ABI and driver compatibility, then build approved package in CI even if zero patches needed. Name/version expresses upstream plus downstream revision without accidentally pulling generic kernel via Debian metapackage. Expose truthful version in System Information. Kernel, modules, firmware, microcode, initramfs, headers and ABI-dependent packages bound to Tilanux release. No direct Debian/Linux client update or arbitrary DKMS mutation of verified base; out-of-tree modules only via supported signed reviewed per-release path or explicitly unsupported. No needlessly build all unmodified upstream packages; use pinned authenticated inputs.

Maintain upstream advisory monitoring and fast-tracked security release process, with necessary affected tests and full release trust. Maintain corresponding source, patches, configs and redistribution licensing. Owning the kernel release process creates ongoing security maintenance obligations.

## 19. UKI construction

Build in CI via pinned ukify and upstream tools: approved kernel, microcode, initramfs, embedded release metadata, validated boot policy and existing splash artwork where supported. Verify PE sections, signer/signature, hashes and architecture. Separate normal and recovery boot identities; offline/network media use recovery boot. Exact signed UKI corresponds to exact verified deployment and module tree. Build and sign after kernel/Plymouth/initramfs triggers; client does not regenerate unsigned UKI through postinst. Include early storage, USB, crypto, root discovery, filesystem and graphics drivers. Recovery kernel/modules independent of broken main OS.

## 20. Boot manager and crash safety

Use systemd-boot's supported BLS/UKI discovery, default, one-shot selection and boot counting; G0 determines exact precedence and path. Tilanux firmware entry instead of debian identifier where supported. Handle BootOrder ignored, missing/locked efivars and firmware quirks; removable boot fallback must work. Preserve foreign EFI files and entries; do not overwrite existing fallback path on shared ESP. Do not claim successful installation if firmware cannot reach target.

Keep UKI(s) for current, previous accepted, staged and recovery as required. Add new versioned files, verify final destination and sync according to actual FS semantics; publish entry/default last. FAT/NVRAM lack journaled cross-file transactions. Interrupt at every write boundary and verify at least prior valid boot or explicit recovery; never delete last good before replacement verified. Boot manager updates are authenticated upstream artifacts with tested compatibility and safe fallback; avoid revoking sole recovery chain. No firmware flashing.

## 21. Boot experience, choice and health

Firmware/vendor screen → systemd-boot default → branded UKI/Plymouth → verified root → LoginWindow or Setup Assistant. Preserve metallic logo, black background, bottom activity indicator and existing deactivate/retain-splash handoff. Show progress only from real work, otherwise honest activity animation. Firmware display and some mode changes outside OS control; never promise no black frame on all PCs. Encryption unlock/emergency prompts, logs and diagnostic boot accessible.

Use documented/tested systemd-boot menu for normal, previous and Recovery. Expose native Startup Disk in Settings/recovery for authorized default/one-shot selection. No custom pre-OS graphical bootloader to imitate Apple. Actual recovery GUI after kernel. Candidate finite boot attempts, early failures and late service health; use boot counting/blessing only after exact candidate identity, matching kernel/modules, verified mounts, required services, compatible migrations, login/setup graphical readiness or supported headless policy. Do not bless merely because multi-user.target starts. Watchdog/deadline/recovery for hung candidate; slow healthy machines must not falsely fail. On failure actually boot prior accepted version and retain reason/logs; do not retry same failure endlessly. User login not required for health acceptance.

## 22. Delete legacy and live paths

Inventory source, package graph, generated files, systemd/PAM, CI and docs. Remove GRUB binaries/packages/config/hooks, grub-pc, ISOLINUX/Syslinux, old os-prober integration, BIOS boot role, live-build/live-boot/live-config/live-tools, Try and live installer autostart, live copy/purge, live user passwordless PAM and power exceptions, /run/live/medium lock suppression, update-grub in Plymouth postinst/prerm and other scripts. Do not keep hidden executable legacy path. Preserve legitimate ordinary user autologin only if intentionally supported (never recovery/setup). Explicit historical and migration detection references allowed, but not shipped legacy support. Do not delete another OS's GRUB. Prove absence in actual media, image and dependency closure, not just grep UI.

# Part VI — Composition, signing and release delivery

## 23. Independently compose installed and recovery roots

Use mmdebstrap or equivalent maintained builder with exact signed Debian upstream snapshot/closure and Tilanux construction archive, explicit architecture/suite/components/recommends, verified trusted keys. Three compositions:

- Installed root: exact coordinated Tilanux native platform, all selected native apps, hardware, login/session, update daemon and client, first setup, normal system services. No installer, live user, live dependencies or host-mutating package service.
- Recovery root: independent kernel/initramfs and minimum working native graphical stack, selected deployment engine, installer/storage/network/diagnostic/encryption, fonts, localization, input/accessibility/power. No ordinary desktop, Dock/Launcher, personal login, default desktop user, app autostart or Try.
- Developer environment: existing SDK and package tooling isolated from managed base.

Current live list explicitly includes Firefox, ComputerUse, firmware, plugins, media, audio, networking, fonts etc because live-build omits recommends. Preserve relevant capabilities; decide Firefox and ComputerUse classification deliberately (release-owned or independently seeded/optional app) because currently removable recommendations, not silently lock down/remove them.

Run Debian scripts/triggers at build time in controlled roots, suppress unintended service start, normalize input timestamps/order/ownership where possible, preserve capabilities/xattrs, strip caches and build identity, validate symlinks and generated defaults, service users and unit enablement, PAM, font/MIME/locale data, AppArmor and udev. Remove unneeded target-side package hooks; prove root composition independently from actual booted root. Export exact installed/recovery package manifests including upstream packages, corresponding source, build provenance/licenses. Distinguish pinned/reproducible inputs from actual reproduced byte equality tested.

## 24. Canonical release identity

Versioned authenticated metadata binds release ID, channel/architecture, monotonic sequence/version, source revision, build provenance, upstream snapshot, package manifest digest, kernel source/config/patch and package revisions, OS commit hash, UKI hashes and signer, boot policy, minimum environment, supported transitions/state schema, recovery runtime/payload digest/compatibility, artifact hashes/sizes, delta source/target and release notes. Avoid circular bundle digest: separate signed external transport metadata from internal authenticated content with stable commit identity. Verify cross-reference consistency. Use maintained crypto and existing established metadata schemes, no homemade crypto. Test key vs production key separate; signing protected after verification gates; attestations and SHA256SUMS are not client signature enforcement.

Complete offline object closure and supported incremental objects/static deltas from eligible releases. Missing source delta -> missing objects/full authenticated fallback, not block security update because ideal delta absent. Same final verified commit. Use established compression and bounded decompression/extraction; reject traversal, unsafe symlinks/device nodes, overflows and oversized artifacts. No homemade binary delta format.

## 25. Publishing and trust

Upload immutable objects/artifacts first, verify actual public bytes and intended release identity, publish signed channel pointer last. Preserve earlier stale-publication rejection: valid old signature is insufficient. Maintain durable accepted channel sequence and explicit anti-replay/anti-downgrade; permitted local rollback to retained known-good is distinct from arbitrary network downgrade. Key roles, rotation, revocation, expiration and offline/incorrect clock policy documented. Consider established TUF metadata only if useful, not duplicative signatures without purpose. Protect CI keys, permission scopes and promotion environments from untrusted branches/PRs. Never deliver private keys. Verified TLS, safe redirects, content limits, resume and integrity; proxies/clock errors actionable. Offline bundle must authenticate without network; no trusted=yes just because file is local. No mandatory account/telemetry or unnecessary installation identifiers. Retention for supported upgrades and recovery; prune only unreferenced artifacts. Source licensing satisfied.

## 26. Artifacts and release boundary

- AMD64 UEFI offline recovery/install ISO or USB image with full compressed authenticated deployment closure; advertise UEFI optical/USB only where tested.
- Smaller UEFI network recovery image installing same authenticated release.
- Complete OS commit/object bundle, manifest, channel metadata and incremental transfer artifacts.
- Matching signed normal/recovery EFI files, independent recovery runtime, kernel package/headers/source/patches and provenance.
- Full compressed offline payload installed unchanged into recovery; authenticated refresh artifacts.
- Installed and recovery package manifests, source/build provenance, SHA256SUMS, verification reports.
- Existing construction archive/SDK packages, independent installed SDK verification.

No public OS release in this phase. Keep test signing/artifacts isolated and never migrate existing clients onto experimental channel automatically. Publish construction artifacts only per authorized existing workflow with clear distinction from OS update delivery.

# Part VII — Recovery as an independent system environment

## 27. Distinct recovery runtime

Recovery is a deliberately limited native service environment, not a hidden live desktop. Build independent signed recovery UKI, minimal root and dependency closure. Use WindowServer and TilanuxUI, minimal graphical session/recovery controller, existing input, graphics, font, accessibility and networking components. Add a first-class restricted startup mode to WindowServer/session only where necessary, preserving normal desktop path. Do not launch ordinary Dock, Launchpad, unrestricted application discovery, the normal desktop wallpaper/session services, user session autostart or login into a special passwordless desktop user. The dedicated recovery backdrop and restricted top menu specified below are part of the recovery environment itself, not a normal desktop shell. Run recovery GUI unprivileged under a dedicated service identity, root operations through narrowly authorized IPC. Do not provide a broad passwordless PAM or root shell to all clients.

Native recovery main window logically offers Install/Reinstall Tilanux, Disk Utility and Startup Disk, with recovery logs/diagnostics, network configuration, Terminal (with defined privilege boundary) and restart/shutdown available through the restricted top menu and appropriate direct actions. Use shared controls, keyboard navigation, accessibility, real translations, display scaling, mouse/touchpad, readable status and original Tilanux branding. No decorative clones of proprietary interfaces. Integrate existing native Disk Utility and Terminal where possible; neither can bypass disk protection policy accidentally. Diagnostic shell access explicitly authorized, not automatically decrypt data or unrestricted mutation UI. Document authority of physical recovery user and limitations of unencrypted disk. Installer/recovery runtime must work with software rendering where supported, multiple display configurations, no network and high DPI. Keep log export to explicitly selected removable storage with redaction; no automatic transmission.

### Recovery presentation and interaction contract

Use the existing Tilanux system theme throughout Recovery and every installer screen. Draw inspiration from the macOS recovery experience in its restrained, utility-focused organization, not by reproducing proprietary visual assets, layouts or branding. Keep this an intentional Tilanux interface, using the existing WindowServer, embedded SystemUIServer and TilanuxUI: shared typography, window treatments, title bars, controls, icons, light/dark appearance, menu behavior, native sheets/alerts, focus handling and spacing. Do not create an independent installer theme or a parallel toolkit.

- **Backdrop:** a full-display static Tilanux wallpaper taken from approved existing Tilanux resources, visibly blurred and appropriately tinted behind the recovery windows and menu surface. Package the necessary asset in the recovery root itself, not read from an installed user's home. Use the existing compositor blur where supported, or a pre-blurred derivative of the same approved asset where this avoids expensive repeated rendering or unsupported GPU effects. Maintain legibility with software rendering and low graphics capability. Do not start the full desktop wallpaper/motion decoder pipeline merely to provide the backdrop.
- **Recovery window:** a focused native window for the recovery home and installation choices, with the installer, Disk Utility, Startup Disk and Terminal opening as appropriate native windows or sheets. Keep the wallpaper visible where screen constraints permit. Layout must adapt to available display size, scale and localization; do not assume a fixed window always fits. No Dock, Launchpad, ordinary desktop icons, user folders, browsing session or Try option. Returning from a utility or canceling installation at a safe point returns to recovery, not to a desktop.
- **Persistent top menu bar:** reuse the existing Tilanux menu-bar/SystemUIServer rendering and interaction infrastructure with an explicit, restricted recovery command set. Keep the Tilanux system menu and current recovery-tool menus on the left, and essential status/control items on the right. The bar remains accessible on the recovery home, in every installer step and when using recovery utilities, except for justified secure/modal input or fullscreen constraints. It must never depend on starting the normal desktop session, or expose its unrelated application menus.
- **System menu:** Startup Disk, Restart and Shut Down (plus recovery information/help if actually useful). Restart and shutdown use the existing authorized power mechanisms with active installation/verification state awareness. A confirmation and safe cancellation/defer path are required during transactions; no direct hard power-off while destructive writes or deployment finalization are in progress. Close utilities cleanly, sync and unmount owned resources before reboot where applicable.
- **Utilities menu:** provide direct access to Terminal, Disk Utility and recovery diagnostics/logs; make the same capabilities available on the recovery home where appropriate. Reuse the actual tools and the single underlying permission/transaction authority; menu commands are not decorative or duplicate implementations. Terminal is a real, scoped recovery terminal under the explicit recovery privilege policy, with no silent data unlock or automatic unrestricted root shell. Conflicting storage operations remain unavailable while installation holds the target lock.
- **Wi-Fi menu:** a first-class, always reachable recovery status/control on the right of the bar, using the existing network-service client and native popover/prompt patterns. Show actual adapter availability and connection state, scan and list networks with signal/security information, connect/disconnect, prompt securely for credentials, support hidden networks where supported, and report real network/DHCP/internet errors and retry. Include Ethernet status where applicable, distinguish connected-to-network from online reachability, and provide a full network configuration action when required. No dependence on the normal user session, saved desktop credentials or the installed system. Wi-Fi must work before downloading the OS and remain accessible during a recoverable download failure. Offline installation must still work when Wi-Fi hardware or internet is unavailable.
- **Essential status only:** show keyboard/input layout selector, battery/power state on applicable hardware and a compact clock where useful. Reuse existing native components and real data; omit unrelated Control Center sections, desktop widgets and status items without a recovery function. Provide keyboard access, proper focus return, screen-reader labels, accessible menus and reliable pointer interaction.
- **Installer integration:** the installer uses exactly this recovery environment and shared theme, including the same backdrop, menu bar, network and power utilities. It must not spawn a separate live session or a second menu bar. User can access Wi-Fi and safe diagnostics without losing installation state, and return to the current step or reconnect to the authoritative job. Permissions and destructive-operation locks remain enforced regardless of which UI launched the action.

Use one shared restricted session configuration for external offline media, external network media and local installed recovery. Do not implement a second compositor/shell, duplicate the menu bar, wallpaper engine or network UI, or start the full desktop and hide irrelevant components afterward. Inspect the current SystemUIServer/menu-bar, network popover, power and wallpaper paths; extract or refactor a genuine common primitive only when the recovery environment needs it. Keep ordinary desktop behavior and theme unchanged. Verify screenshots and real interactive actions at installer start, network selection/password prompt, disk confirmation, download, progress, failure, utility open/return and recovery completion. Test both light and dark supported appearance, scaling, common low/high resolutions, keyboard navigation, software rendering, missing network/battery hardware, and restricted menu availability during active jobs.

Recovery startup must succeed when the installed desktop is broken, /home absent, user account invalid, main FS corrupt/unmountable or new candidate fails. Boot using recovery-specific kernel and verified recovery root; never resolve against broken normal system libraries. Network stack must work with Ethernet and supported Wi-Fi firmware, password entry, DHCP, DNS, proxy/captive portal failure signposting, offline retry. Check clock and TLS verification without silently bypassing certificates. No dependence on installed saved wireless credentials; explicit consent if accessing them under unlocked authorized state.

## 28. Three recovery entry paths, same core

1. **Offline external media**: independent UEFI boot manager/UKI and recovery runtime plus complete compressed release import bundle. Can install on blank disk or reinstall supported system with no network at any time. Default enters recovery/installer, not live session.
2. **Network external media**: independent boot/runtime/network tools and trusted metadata keys; obtains available compatible release via authenticated channel; same installer and engine and UI. Needs internet for payload acquisition. On transient failure retain verified content if safe and resume. No local complete payload unless downloaded.
3. **Local installed recovery**: UEFI boot entry and independent recovery filesystem with a complete compressed verified offline payload stored by default, usable when main OS fails. Optional online retrieval of current eligible release. Local recovery has actual release identity shown, not blindly current version; can select offline reinstall or network release if available.

General PC firmware does not furnish universal Apple-style internet recovery. A blank disk, damaged ESP or failed drive needs external boot media (or independently configured network/PXE support outside this phase). Do not advertise firmware-only download from a key chord on all hardware. Installed recovery does not require an active user desktop; preserve recovery boot entry during all OS updates.

## 29. Recovery payload lifecycle

Recovery filesystem contains only owned verified runtime/payload metadata and complete compressed authenticated release closure; do not store personal files or pack the user's live root. Initial installation copies verified artifacts from external offline media or network acquisition, checks final digest on target and installs matching recovery entry. Network install must also create a complete offline local recovery payload before declaring installation done; no promise that internet recovery equals local offline capability.

Retain previous usable recovery until new recovery runtime and offline payload are fully acquired, authenticated, validated against compatibility, persisted and bootable. Stage new versioned directories/files, flush safely, then change selection; never in-place overwrite the only recovery bundle. Plan capacity for both old and new payload/runtime and necessary staging, or report space constraint. Recovery refresh can reuse already acquired verified content/native objects where feasible, but resulting retained compressed artifact must be authenticated as a complete official release (do not recompress arbitrary local files and claim vendor signature). Measure whether signed full bundle download is needed after normal incremental update; choose policy to refresh automatically when adequate capacity/network, and honestly show offline recovery version/status. Required end state: local offline install of a validated supported release, not always necessarily latest candidate until safely refreshed. Mandatory security revocation/compatibility rules may require recovery refresh before accepting certain OS upgrades; never remove entire local recovery for lack of bandwidth.

Protect local recovery's own partition and physical source disk. If reinstalling main pool from local recovery, do not erase full disk containing active recovery; explicit separate operation from external media required for full erase/repartition. If loss of recovery detected, restore only with verified compatible artifacts and safe capacity, or prompt to make external media. No hidden assumption it is usable merely because a directory exists.

# Part VIII — Installer reconstruction

## 30. Replace flow, retain useful primitives

Current installer frontend pages and backend InstallJob are rooted in live filesystem copying. Remove Try/continue, live medium detection, user creation page, target chroot mutation/package install, GRUB orchestration, live package stripping, and old generic partition mount planner. Preserve applicable TilanuxUI controls/layout primitives, D-Bus patterns, validation of locale/timezone/name for Setup Assistant, translations, discovery/JSON parsing, tested geometry and device safety logic, progress presentation and diagnostic logging. Do not preserve old installation executor alongside new one.

Recovery home (blurred Tilanux wallpaper, restricted native menu bar and themed recovery window as specified in Section 27) → choose source/install/reinstall → language and keyboard for recovery (if needed) → check eligibility and authenticate release → choose disk/target scope → show concrete plan, data preservation/erase effects, capacity and encryption choices → explicit confirmation → privileged transaction → verify and restart into setup/normal boot. No personal account creation, “try”, or continue desktop. Reinstall may reuse language/keyboard settings in existing authorized data. Offline default never requires connectivity. New install does not need internet account. First boot owns personalization.

## 31. Supported operation modes

- New empty disk / explicit full disk erase: build GPT roles, format, optional supported encryption, initialize pool, import authenticated OS and recovery, boot, setup.
- Selected free/unallocated region or explicitly selected supported partitions on existing GPT: preserve unrelated partitions and foreign ESP/boot entries; verify sufficient capacity and stable layout. No implicit resize of another OS partition. If manual free space must first be created, explain and route to documented safe tools; do not implement unsafe auto-shrink.
- Reinstall preserving data on recognized compatible new-format Tilanux installation: identify/unlock pool, verify existing state schema, use shared engine to create/activate clean release of supported version, preserve user data and configuration according to explicit policy, preserve authentication/setup state. Do not format pool. Distinguish clean OS reinstall from resetting all settings; only reset specific settings with explicit consent and supported migration.
- Erase Tilanux only: explicit deletion of Tilanux-owned recognized roles when booted from independent external source or safe environment, preserve other OS/ESP files/partitions; never equate Tilanux-only erase with whole disk erase.
- Recover/rollback previous valid deployment without reinstall if possible.
- Migrate old writable installation only through documented proved procedure in Part XI; no assumption of seamless upgrade.

Advanced partition UI models Tilanux roles, preserved foreign space and actual planned destructive changes, not arbitrary mountpoints and filesystem choices that violate architecture. Existing /home partition on legacy installation is migration input, not blanket format target. Support typed plan preview, list exact model/serial or stable identifier, size, affected partitions, filesystem/encryption and preserved OS data. Show destructive warning truthful, no vague “install now” for erase. Unrecognized LVM/RAID/dynamic disk/storage controller/encrypted volumes unsupported unless tested; identify/block gracefully.

## 32. Authorization and mutation safety

Current installer service polls/validates options and calls polkit by system-bus-name; active-session permission was specific to prior live model. New installer service available only inside verified recovery target; restrict D-Bus name/policy and allowed caller identity/session, polkit or explicit recovery authorized local operation. Authenticate installed admin for data-preserving sensitive operations where applicable, unlock encrypted data via separate secure input. Full disk erase requires physical recovery interaction and explicit confirmation, never silently bypass cryptsetup. Do not expose secret inputs in command-line args, journal, UI history, progress or persistent plan. Audit recovery policy separately from normal app permissions.

Create immutable canonical plan bound to source release digest, disk identity, layout generation, affected partition GUIDs, operation, user-confirmed data loss/preservation and capacity. Authorize against same request, then re-read layout and revalidate before destructive action. If changed, invalidate and require new confirmation; device path replacement race not solved by one earlier check. Reject client-supplied arbitrary mountpoints, paths, command options, source URLs, root scripts and unsafe symlinks. Backend validates everything regardless of UI; sanitize error messages and bounded inputs. Serialize installer, update, recovery and Disk Utility operations on managed resources via system-owned locks; detect foreign consumers and mounts. No broad releaseDisk unmount of arbitrary devices or lazy unmount as proof of clean success. Refuse active source media and foreign mounted/in-use target; only release mounts/swaps that are explicitly owned/authorized. Validate source topology including USB install source on same disk, loop, device mapper and nested parents.

## 33. Installation state machine

Use one durable job ID and states, with measured progress over actual units (bytes acquired/verified/imported, enumerated phases for format and boot setup). UI client reconnects to service after restart; do not imply it can resume destructive partition operation without verification. Persist enough intent/identity/checkpoints to diagnose interruption; for a blank disk with failed format there is no previous OS to restore. Never falsely promise atomic disk partitioning. Recovery can revalidate and restart incomplete safe steps; destructive actions require new consent when plan differs.

| Stage | Required completion |
|---|---|
| Discover / preflight | Boot mode, hardware, devices, source trust, required space, existing disk usage, recovery payload compatibility. |
| Acquire & verify | Complete source metadata and required authenticated data available, verify before destruction. Network install stages verified full inputs with safe capacity or approved resumable strategy that does not destroy useful existing installation first. |
| Plan / authorize | Exact disk plan, protected source/foreign partitions, explicit scope/confirmation, no changes since validation. |
| Prepare storage | Create only approved GPT roles, filesystems/LUKS, identify by actual IDs, mount private namespace, check capacity. |
| Initialize/import | Create engine repository/stateroot, initialize persistent dirs, import verified release closure and stage deployment. |
| Recovery | Install complete compressed verified payload/runtime and validate matching stable recovery boot route. |
| Boot | Write signed UKI and entries durably; preserve foreign paths; commit normal default after source/deployment/recovery verified. |
| Final verify | Inspect actual mounted tree, manifest, root state/mount identity, partition role, boot/recovery files, unique IDs, no installer/live/GRUB, setup-needed status. |
| Complete | Sync/unmount cleanly, exit with durable result; request restart using logind; external media removal instruction. |

Cancel safely before destructive stage; during irreversible or critical writes explain cancellation unavailable/deferred to safe checkpoint. Power inhibitor during critical work; don't hold forever while idle. Failed jobs preserve clear diagnostics and allow explicit retry/recovery. Remove only temporary files/mounts created by job; do not hide I/O errors. On success, boot real installed disk; installation UI's Finished signal alone proves nothing.

## 34. Encryption and storage policy

Decide encryption feature based on actual existing supported operations and G0. If offered, use LUKS2 and cryptsetup upstream, per-machine key/passphrase created securely, never send secrets to network or log. UKI/recovery unlock supports keyboard layout, no-TPM passphrase and explicit authorized recovery key if implemented. Do not promise seamless TPM auto-unlock unless PCR policy, recovery key, update and rollback tested; avoid forcing TPM. Recovery root and boot metadata remain independent of encrypted main OS, but cannot access encrypted user state without authorization. No plaintext secrets, silent fallback to unencrypted, silent loss of keys or wiping encrypted volume upon failed unlock. Reinstall preserving-data preserves encryption and identity. If feature is deferred, explicitly show supported unencrypted install profile and block unsafe encrypted migration; no nonfunctional encryption option.

# Part IX — Native first boot Setup Assistant

## 35. Responsibility and lifecycle

A fresh deployment has no personal account. Setup Assistant is a first-class CoreService launched by LoginWindow/system first-boot policy, not by installer or desktop autostart. Use native TilanuxUI and shared controls. Run unprivileged graphical setup with tightly scoped system account/locale/timezone/network IPC. Establish genuine authenticated path into initial administrator account, not live account login. Detect setup state using durable installation identity and first-boot state under protected persistent system state; not a marker the ordinary user can edit to trigger creation of another admin.

Phase order: welcome/language/region → keyboard and accessibility → optional network → timezone/host local defaults → local primary account and password (account picture if retained) → summary/necessary explicit choices → idempotent configuration and account creation → normal login/desktop handoff. Offline allowed, no mandatory cloud account or arbitrary privacy/marketing screens. Reuse existing account validation/AccountsService integration and native Settings logic where appropriate. No clone of macOS Setup screens; coherent Tilanux interaction. Correct keyboard in password UI, accessible password visibility, validation and confirmation. Zero password or default account not allowed unless deliberate supported policy outside this phase. Do not invent additional onboarding feature set.

## 36. Privileged state and interruptions

Design first-boot state machine to resume after power loss, display crash or failed account creation; avoid half-created account, duplicate admin or wrong UID assignment. Use atomic durable checkpoint after validation and committed state change, service checks existing account owner/UID before continuing. No password persistence in plaintext; if interrupted before credential commit, ask again. Final marker only after required state and user creation verified, not before. Existing migrated/reinstalled users with completed setup never see it again unless exact authorized reset operation; no second account forced on update. If setup fails, normal boot remains in protected setup/recovery path, not unrestricted shell or desktop login bypass. Health blessing accepts correctly ready setup, not only successful personal login. Logout normal goes to LoginWindow, never Setup Assistant unless unconfigured system. Test restarts, offline inputs, locales, duplicate/invalid usernames, reserved accounts, encryption unlock, slow software render and multiple display modes.

# Part X — Native update system and separate third-party software

## 37. System-owned update service

One privileged durable system daemon supervised by systemd, with typed system bus contract, explicit polkit actions for changing channel, checking, downloading, staging, rebooting and rollback as appropriate. Public read-only status where safe; narrow write authority by authenticated callers; no direct root shell/D-Bus path accepting arbitrary URI, package or digest. Service owns release metadata cache, transaction state, cross-process concurrency, scheduling, cancellation and boot outcome, not a user's Settings object. Use system timers for background check policy (respect metered/offline/power and configured automatic settings); no dependence on a running desktop user. Root process fetch/parse boundary minimized, restrict filesystem/network and privileges by function, avoid running arbitrary downloaded code. Separate local trust store and persistent state protected from ordinary users.

Replace current Session SoftwareUpdate authority and PackageKit update implementation. Retain session notification/client integration and Settings page, migrate legitimate preferences without duplicating authority. Inventory every PackageKit API consumer (including package install helper) and remove host mutation; package lists/transaction statuses not presented as OS release update. Remove packagekit from system metapackage if no valid scoped consumer. Check apt daily/unattended-upgrades, timer services, sources, package installer desktop associations, terminal behavior, system package hooks. Disable/remove active managed host package upgrade mechanism by construction, not just alias apt to a script. Build/SDK archive and Debian isolated environments still use real APT. No apt UpdatePackages under named native daemon.

## 38. System update transaction

```text
Idle -> Checking -> Available -> Preflight -> Downloading
 -> Verifying -> Staging -> ReadyToRestart -> Restarting
 -> BootTrial -> HealthAssessment -> Accepted -> RetentionCleanup -> Idle
                         \-> FailedTrial -> Rollback -> Report -> Idle
```

Use explicit substates/errors and durable transaction IDs; represent current/candidate/previous/recovery compatible identities separately. Check available release/channel/architecture and signature, compare monotonic sequence, plan space/compatibility, download missing objects/delta or full fallback, verify exact target digest, stage candidate without changing active system, write boot artifacts and recovery requirements safely, report ready. Prefer install work in background; restart uses controlled boot selection and activation/boot health. Reboot-stage work minimal, not full package transaction or unbounded rebuilding while user waits. Avoid unnecessary offline reboots or temporary “installer OS” unless proven needed. Updates cumulative: jump directly to safe target release when migrations support it. Version UI shows actual OS, not number of Debian packages upgraded. Default user controls restart, schedule where reliable, save work with current session logout manager and logind. No surprise restart, data loss or automatic forced reboot in this phase.

Stage may be canceled before commit boundary; cancellation during critical operation deferred until safe and truthful. UI close, logout, service crash, network loss, suspend, battery/power disconnection and reboot are expected. Persist verified acquisition checkpoints; reconcile after restart from actual object store and boot state, not assume previous command success. Resume safely if metadata still valid, otherwise discard only candidate artifacts; active OS remains unchanged. Repeat Check is idempotent, concurrent clients observe same job; do not stage multiple competing updates, disk install or erase while transaction active. Space failure reclaims only approved inactive objects/cache; no user deletion. Distinguish offline, available, downloading, staged, reboot required, live current, previous, failed, rolled back, incompatible, no update and recovery status. Do not claim installed before reboot/health gate.

## 39. Update Assistant UI

Keep Software Update in existing System Settings. Native Update Assistant is a CoreService/UI surface for progress, authorization, restart coordination and post-boot result; no separate privileged authority. System Settings checks/reports current and available OS release, release notes, real download estimate or known size, more details, actionable failure/retry, automatic check/download policy, staged restart option. Integration notifications from session service target same authoritative system daemon and don't duplicate jobs. One UI project/flow if shared surfaces adequate rather than arbitrary assistant process for every phase; native app remains coherent with TilanuxUI, not a replica of copyrighted interface. Use clear text, accessible keyboard/screen readers, localization, consistent progress and real errors.

Pre-restart asks user to save/close apps, existing graceful session quit; cancel if application blocks shutdown. Distinguish normal reboot from installation and rollback. During boot show existing branded activity and honest progress where safely available. After boot indicate successful release only upon acceptance, or explicit fallback reason and diagnostics/evidence, retry or recovery options. On update service unavailable, show state, don't spin forever. Multiple users: status shared, authorized admin controls install policy, not per-user background transaction. Respect battery, metered networks, download limits and optional scheduling without mandatory telemetry. Verify notifications, restart prompt and state survive UI restart.

## 40. Rollback, update retention and recovery interaction

Maintain current and at least one known-good previous deployment if available, staged candidate and required boot files; pin engine references until success and cleanup eligible. Initial install has no previous, recovery is fallback. On candidate failure auto-fallback within finite attempts, write durable failure reason where possible; previous data schema compatible, actual kernel/userland match. Previous release not auto-promoted as new network downgrade. Allow authorized explicit rollback through native Startup Disk/Update Assistant/recovery with security warning for outdated release if relevant. Do not rollback documents/config changes inadvertently; preserve shared state semantics. If no valid previous deployment, recovery boot entry available; user can reinstall supported signed payload.

On accepted releases, prune only unreachable/inactive objects/artifacts after health/compatibility and read current references, not current/previous/recovery. Keep one prior known-good as minimum; configurable extra retention only if real need. Cleanup failures never change accepted release identity. Recovery refresh follows independent safe replacement; require compatible offline payload before declaring overall lifecycle ready. Test previous boot after newer boot manager and recovery refresh. If recovery stale but still supported, visibly record its offline release and offer refresh; security policy may block incompatible updates until recovery ready. Keep exact rollback result in System Information and logs.

## 41. Third-party application ownership

Ordinary APT installation into /usr is incompatible with verified release composition. Be explicit: this changes what Debian users can do; do not promise all unmodified .deb installers work natively on host.

| Class | Installation/update authority |
|---|---|
| Tilanux native system apps and base deps | Atomic Tilanux release; cannot be overwritten/uninstalled individually through app package manager. |
| Third-party Flatpak | Existing Flatpak system/user installations, portal integration, trust/remotes and update UI/commands independent from OS. Preserve app data and launchers across releases. |
| Native SDK applications / bundles | Existing shared /Applications and per-user app paths, supported SDK/ABI and LaunchServices registry, explicit permission-controlled acquisition; update independently outside /usr. |
| Debian third-party packages and development tools | Isolated environments with their own apt/dpkg database and filesystem, optional integration via explicit exported launchers/files; no root bind to host system tree. Choose maintained environment tool only as needed, not build another container platform. |
| Portable software | User-authorized execution from user-writable location; no arbitrary privilege/escalation or overwriting OS libs. |
| Trusted drivers/system extensions | Integrate only through controlled release and ABI/trust policy; no arbitrary host install. |

Inventory existing application installation helpers, app associations, /Applications folder service, Flatpak export paths, AppLauncher and ApplicationRegistry discovery, desktop entries and permissions. Preserve XDG/Flatpak native integration and existing ACL semantics after mapping into persistent storage. Apps may depend on a stable SDK contract; check version/ABI, avoid globally injecting third-party LD_LIBRARY_PATH or privileged plugin lookup. System daemon paths must not resolve executable from /Applications, /usr/local or user root. Define support for third-party background services and privileged extensions explicitly; unsupported system-level .deb drivers tools need reviewed Tilanux packages or isolated environment restrictions. No new store or alternative app registry in this phase. If current Firefox/browser preseeded as independently removable, choose appropriate independent distribution and preserve working Firefox menu/portal integration; test actual behavior. Third-party updater failure must not change OS transaction or key trust. No dependency between Flatpak update and reboot health unless essential and explicitly tested.

# Part XI — Migration from the existing working Tilanux

## 42. Migration is a product boundary, not a package transition

The current baseline is an installed writable Debian root produced by the live installer, with GRUB and active APT sources. It may use MBR/UEFI, an existing shared ESP, manual ext4/Btrfs/XFS layout or separate /home. The new product expects verified versioned deployments and separate recovery. There is no safe assumption that an APT upgrade, replacing GRUB, moving /usr and copying /var can convert all such systems in place.

Establish supported source release(s) by actual install and apt availability; create inventory from exact baseline ISO and prior installed upgrade state. Maintain old OS usable until user explicitly selects migration. Public package/channel updates must not automatically remove old GRUB or replace active root. Avoid a transitional metapackage that unexpectedly changes old installations into an unbootable immutable product. Preserve ability to boot the old installation and use previous artifacts during this phase.

## 43. Migration decision tree

- Legacy BIOS/CSM or non-supported firmware: no upgrade to new boot architecture. Explain UEFI/GPT requirement and backup/reinstall path on compatible hardware. No automatic MBR conversion or changing firmware settings. If platform can boot UEFI, user must intentionally select it and follow supported migration.
- Already UEFI, a new target disk or suitable free space: verified external recovery media, create new-format installation in selected target; preserve old partitions/EFI when possible. Explicit import/migrate user data/state using supported rules, boot new system, verify, then user may remove old Tilanux separately. Do not delete old before success.
- Already UEFI/GPT existing same disk: in-place migration is allowed only if actual design proves space, supported filesystems/partitions, backup, safe allocation of recovery and main pool, exact old state migration, and recovery from interruption at all stages. No generic automatic resize or destructive conversion. If requirements not met, compatible fresh install with tested backup/restore is the supported path.
- New-format reinstall: use native preserving-data workflow rather than legacy migration.

Never pretend a filesystem rename is a backup. Recommend/require verified external backup for destructive migration and document scope. Support manual copy/import documented format if no safe automated migration can be proved. Preserve correct owner UID/GID, modes, ACLs, xattrs, symlinks, user settings/application data where compatible, native bundle contents, exported third-party app lists, and explicit secret/credential handling. Do not blindly import old /etc, system binaries, dpkg database, live authentication bypass, old apt repositories or malicious/unapproved system services. Report state restored, incompatible items and manual follow-up; no silent omissions. Handling old home/data requires real preservation/verification before erasing old root.

## 44. Migration closure and compatibility tests

Construct an existing OS in CI using prior exact artifacts (or verified baseline package source independently) and fixture personal files, owner IDs, normal and admin users, account password changes, settings, networks, application data and /Applications permissions, Flatpak data, alternative EFI entry. Verify documented migration/reinstall preserves expected data, foreign files and boot. Test insufficient free space, unsupported disk format, no recovery partition space, shared small ESP, old BIOS boot, mismatched release, encryption unavailable and failed/incomplete backup. If migration is explicitly unsupported, exercise safe refusal and clean install/restore workflow; record reason, don't mark seamless migration complete.

Remove legacy runtime code only from new product delivery; historical installer artifacts remain usable for recovery of legacy users per policy. Keep upgrade documentation accurately separating legacy and new formats. Do not claim managed users can continue direct APT upgrades after migration.

# Part XII — Integration impact inventory

## 45. Component-by-component disposition

The existing manifest lists 31 component source projects, and prior delivery reported all 29 intended runtime packages (counts reflect different roles, not one package per source). The following is the implementation review register; reconcile each actual package/binary and consumer against fresh tree.

| Component/group | Expected action and regression obligation |
|---|---|
| tilanux-protocols | Retain; no incompatible Wayland protocol changes for recovery unless required and versioned. |
| tilanux-foundation | Retain base utilities, IPC, LaunchServices; extend only required shared release/process/path capabilities. Verify independent SDK. |
| tilanux-toolkit / TilanuxUI | Reuse recovery, setup, update UI controls; preserve rendering ABI/behavior, scale, keyboard, accessibility. |
| tilanux-framework / SystemServices | Replace host PackageKit update and installation consumers; typed release service client, shared storage/network/auth where warranted. Preserve existing APIs or explicitly version migration. |
| qt-plugins | Preserve third-party Qt compatibility; test real Qt/GTK apps in managed deployment/Flatpak where appropriate. |
| icons, wallpapers | Keep existing assets; recover only necessary subset; do not redesign desktop. |
| plymouth-theme | Preserve artwork/animation; remove legacy hooks; signed UKI build integration and handoff tests. |
| tilanux-core / Session | Remove live assumptions and session update authority, retain notifications, graceful logout/restart, system services/discovery, /Applications and /Volumes state initialization. |
| tilanux-dm / LoginWindow | Preserve PAM/logind and splash handoff; normal vs setup vs recovery paths with correct authorization and no live bypass. |
| file-services | Preserve document/file APIs, volume integration, service permissions under new mounts. |
| filemanager | Preserve browsing/actions/path semantics, show writable data and protected OS appropriately. |
| tilanux-ghostty-vt, terminal | Preserve normal Terminal and independent SDK/runtime linkage; scoped recovery terminal; isolated developer tools. |
| xdg-desktop-portal-tilanux | Preserve portal files/settings/open-uri/screenshot/etc and Flatpak behavior. |
| settings | Replace Software Update UI/backend, integrate Startup Disk and relevant storage/system status, preserve every other page including users, network, display, audio, privacy/timezone. |
| system-information | Report actual booted release, kernel, architecture, secure/trust mode and deployment/update status honestly; avoid metadata from staged release. |
| system-monitor | Truthful resources on new mount/deployment model; real process/memory/GPU readings. |
| disk-utility | Retain UDisks2 model/ops; protect active/system/recovery/ESP/source roles in normal mode; explicit authorized recovery erase/repair. No formatting managed partitions by normal inadvertent action. |
| clock, calendar, calculator | Preserve data/preferences/shortcuts; no lifecycle rewrite. |
| text-editor, preview, video-player | Preserve documents, codecs/GPU, associations and settings persistence; no lifecycle rewrite. |
| tilanux-compositor / WindowServer | Add justified restricted recovery launch mode and existing embedded SystemUIServer menu-bar reuse, blurred static Tilanux backdrop and essential real status controls; remove live lock bypass; preserve normal session, menu, Dock and rendering without a parallel shell. |
| tilanux-computer-use | Preserve intended optional behavior and security; not run in recovery or pre-account setup, no untrusted control of installer/update authorization. |
| tilanux-installer | Rewrite installation executor and lifecycle; recovery-only package, native UI and safe shared primitives. |
| tilanux-desktop / tilanux-system | Reconcile transitional package compatibility, managed installed composition, no installer/live/host PackageKit; separate recovery closure. |
| tilanux-release | Define authoritative release identity; distinguish package version from product release sequence and booted release. |
| tilanux-archive-keyring | Preserve construction archive trust, separate OS release/boot trust and rotation; don't conflate keys. |
| new kernel / deployment / recovery / setup / update components | Integrate in actual manifest and dependency graph; package boundaries only when dependency/lifecycle separation matters. |

This includes all named source projects; further transitive dependency and package trigger review required. Do not preserve dead code solely to keep old package count. Do not use package count as proof of behavior. Native desktop applications are part of the release; all continue working when normal system is read-only.

## 46. System integration acceptance

- File paths, MIME associations, default apps, app launching, permissions, removable mounts, Flatpak portals, native bundle install and exports work with persistent data and deployment changes.
- Login, lock/unlock, sudo/polkit prompts, accounts, multiple users, language & input, time, network, device/display/audio and session power continue functioning without live-specific bypasses.
- Application preferences/documents and common UI interactions across new install/update/rollback/reinstall match baseline functionality. Real external native SDK binary compiles/renders, independent CoreGraphics contract maintained.
- Startup Disk and Disk Utility show correct current/deployment/recovery roles; no confusing duplicate “volumes” or unsafe unmounts. Partition protection based on topology/actual ownership, not labels alone.
- Verify app/system services no attempts to mutate managed read-only system paths, no repeated journal failures or automatic package installation. Audit unit startup ordering and root vs user session authorization.
- Existing GPU, AV1 motion wallpaper, renderer, theme and resource behavior are regression targets. Do not accept “booted to desktop” as proof every hardware integration works.

# Part XIII — CI, delivery and verification

## 47. Preserve build strengths, replace lifecycle assumptions

Current build.yml already has plan, cache/fingerprint reuse, build, signed archive, clean install/reinstate, independent SDK, publication snapshot/attestation, public verification and upgrade. Preserve dependency graph, exact artifact validation, cache keys and stale release check; add kernel/build and lifecycle manifests/dependencies to graph, invalidate only affected nodes. Do not recompute Skia/PDFium or rebuild all 31 components for a kernel-only change without dependency reason. Component CI remains focused on changed components and required transitive tests. Keep clean package construction/SDK integration in appropriate build root, not host update acceptance.

Replace live-iso workflow with candidate build/verification for boot/runtime/OS/recovery artifacts. Keep source revision and approved package snapshot equality, signed dependency archive, manifests/checksums/provenance and upload artifacts. Exact commit and kernel/config/patch revisions in provenance. Remove GRUB/live extraction logic from release.yml and smoke-test.yml; split or consolidate jobs based on genuine responsibilities, not many redundant workflows. Test candidate release using artifacts from exact successful run; no mutable latest archive race. Update path filters/trigger graph for new paths and architecture dependencies. Sign in protected environment after required tests; PRs use test keys and least privilege. Release promotion manual, production publishing separately authorized. Website deployment remains independent and correct; no link to nonexistent public release.

Set explicit artifact retention, size/disk budget, compression and transfer policy; measure actual Actions runner capacity for full root, kernel build, recovery full payload, deltas and QEMU images. Avoid silently truncating artifacts or retry loops without diagnosis. CI must preserve failures/logs on cancellation and test disk evidence when safe. Minimize repeated lengthy jobs by running unit/contract and static validation first, then necessary cross-layer integration, then final candidate end-to-end one time per relevant source/artifact revision; rerun only affected gates after corrections.

## 48. Test environment and real boot

All OS package/build/image/VM tests through GitHub Actions under controlled Debian 13 environment. Use QEMU with actual OVMF UEFI firmware and isolated per-test writable variable store, test disk images and media attached as real boot devices. No direct kernel boot bypass to claim firmware success. Separate test trust DB or selected shim trust chain for Secure Boot; ordinary UEFI and Secure Boot distinct tests. Run optical/USB-equivalent boot as advertised, real installed disk boot without media, recovery boot entry, previous known-good fallback. Use serial journald/capture and framebuffer screenshots for GUI readiness, input automation for genuine confirmation/workflows where possible. Do not introduce test-only boot auth bypass in product; test keys and fixture disks may be provided safely outside shipping images. Compare actual guest release/commit/kernel/module identity, not screenshot alone. Capture exact artifact digest, CI run link, test scenario, output and evidence.

Use storage snapshots only for test fixture reproducibility; runtime does not rely on QEMU snapshots or test markers. For interruption tests simulate abrupt power loss at deterministic boundaries of transactions, restart with same disk/ESP/NVRAM. Include real file modification/corruption, malformed input and space exhaustion in throwaway disks. Tests must assert both desired success and absence of unapproved writes/erases. Test timeouts bounded and meaningful; no blessing on timer-only readiness.

## 49. Verification matrix (binding acceptance)

| ID | Scenario | Required evidence |
|---|---|---|
| G0-1 | Actual selected engine boot with secure test trust | Two distinct signed deployments, real UEFI, candidate and booted identity, correct module revision. |
| G0-2 | Offline import and incremental update | Same commit via full/delta, transfer bytes and final verified object closure. |
| G0-3 | Trial failure and power loss at boot commit | Prior accepted boot or recovery, no mixed version; durable failure reason. |
| B-1 | UEFI offline media | Boots through firmware; branded splash, recovery UI, no live desktop or Try. |
| B-2 | Network medium | Boots same restricted environment, verifies metadata and capable network install. |
| B-3 | Legacy firmware / unsupported arch | Does not provide legacy boot path; clear supported hardware documentation and media negative tests. |
| B-4 | Secure Boot | Signed trusted chain succeeds, untrusted/tampered UKI and unauthorized deployment fail; real enrollment limitations recorded. |
| B-5 | Boot entry/ESP | Shared existing ESP, foreign EFI files untouched, small/full ESP refusal, blocked NVRAM/fallback handling, persisted safe entries with matching digests. |
| B-6 | Startup / selection | Default normal, manual previous/recovery, authorized one-shot; actual hardware/firmware limits stated. |
| B-7 | No legacy package/code | Installed/media dependency, filesystem and EFI inspection; no GRUB/ISOLINUX/Syslinux, live-root/PAM/lock bypass, installer autostart. |
| K-1 | Kernel package | Verified upstream source/config/patch provenance, packages/headers/modules exact, correct version, no upstream generic kernel taking over. |
| K-2 | Driver and early boot | Required storage/crypto/graphics/firmware support, KMS/Plymouth; no accidental driver loss. |
| I-1 | Clean offline install no network | Complete OS and compressed local recovery, no personal account until setup, boot disk without USB. |
| I-2 | Clean network install | Authenticated acquisition, complete offline local recovery retained, same release artifact identity. |
| I-3 | Dueling disks/dual boot | Other partitions/ESP files unchanged by checksum/layout; selected target only. |
| I-4 | Invalid/malicious plan and authorization | Deny untrusted IPC, path injection, device replacement, stale plan and source erase; protected state unchanged. |
| I-5 | Failure/space/power/cancel | Before confirmation zero writes, stage-based safe refusal/retry, no falsely successful job, clear logs; disk may require reinstall after irreversible erase. |
| I-6 | Sector geometry/removable | Supported NVMe/SATA/USB and 512e/4Kn fixtures, duplicate ID, device hot removal, mount/swap/device mapper detection. |
| I-7 | Encryption where supported | Correct and wrong unlock, no secrets leaked, offline recovery and rollback, preserve data; unsupported profile rejected, not silently unencrypted. |
| R-1 | Local recovery with broken main | Graphical recovery from independent root, no disk user login, offline install valid payload. |
| R-2 | Local data-preserving reinstall | Data, owners, permissions, app state, existing accounts/setup state preserved; no format. |
| R-3 | Recovery refresh interruption | Old remains valid until complete new verified; corrupt/missing/stale payload correctly detected, local recovery version accurate. |
| R-4 | Source/media protection | Local recovery forbids erase of active source, external allows explicit full erase, no foreign changes. |
| R-5 | Recovery usability and presentation | Existing Tilanux theme, blurred approved wallpaper, persistent restricted top bar in recovery and installer; functional Wi-Fi/connection/password/retry, Terminal, Disk Utility, logs, Startup Disk and safe restart/shutdown; screenshots and actual actions across workflow, light/dark, scaling, keyboard and software render; no ordinary desktop. |
| S-1 | First setup | Fresh local account created only in setup, language/keyboard/timezone/hostname correct; boots offline, then ordinary authenticated desktop. |
| S-2 | Setup crash/resume | Every relevant boundary, no duplicate user/default secret/login bypass; existing reinstall/update never reruns setup. |
| U-1 | Check/download background | System daemon works without desktop, authenticated monotonic metadata, network interrupted/resumed, metered/power policy, cancel/retry. |
| U-2 | Cumulative update | A -> C skips B when supported; correct target, changed kernel/app/driver deps; no host dpkg/Apt transactions. |
| U-3 | Incremental vs fallback | Measure transfer from matching deployment, missing delta fallback, identical authenticated target. |
| U-4 | Staged restart | Current unchanged before reboot, user controls restart, candidate selected, success only after health. |
| U-5 | Early and late candidate failures | Finite boot count, automatic previous exact boot, failure report; recovery fallback when no previous. |
| U-6 | Power loss matrix | During download, import, object write, candidate setup, ESP copy/default write, state migration, bless and cleanup; invariant verified after firmware reboot. |
| U-7 | Corruption/auth/replay | Bad signature/hash, tampered boot/commit, replay/downgrade, wrong arch/channel, expired key policy, malformed metadata/size/path; no active mutation. |
| U-8 | Disk pressure/concurrent clients | Adequate reserved headroom, bounded cleanup, no user deletion, single job authority, correct reconnection after service/UI crash. |
| U-9 | Data preservation | Documents and checksums, UIDs/GIDs/ACLs/xattrs, passwords (including change), host identity, network, /etc merge, service schemas across update and rollback. |
| U-10 | State reporting | Actual current/staged/previous/recovery IDs and UI state, accepted/fallback notification and logs, no fake progress. |
| A-1 | Third-party separation | Flatpak and native bundle install/update/discovery persist; isolated Debian package install cannot alter managed base; privileged search path safe. |
| A-2 | Desktop/SDK integration | All native apps usable, Settings, portal, LoginWindow, Lock, Dock, WindowServer, independent SDK/CoreGraphics; no regression in tested workflows. |
| M-1 | Existing legacy UEFI migration | Only supported proven procedure; verified backup/restore or safe refusal; foreign OS/data untouched. |
| M-2 | Unsupported migration | Legacy BIOS, inadequate ESP/space, unsupported FS/encryption; no automatic destructive conversion or client channel switch. |
| P-1 | Package graph | Exact coordinated source/package manifests and clean composition, cache fingerprints correct, no unintended package removal. |
| P-2 | Release provenance | All artifact signatures/digests match intended source/commit/kernel; stale published metadata rejected; test vs production isolation. |
| P-3 | Shutdown/restart | Clean unmount and guest halt, no old live-medium mount/loop teardown warning; expected recovery mounts cleaned correctly. |
| H-1 | Physical hardware | Owner verifies on supported UEFI hardware: real USB boot, install/reinstall/boot selection, native desktop, recovery, update/rollback; record firmware and observed limits. |
| H-2 | Hardware regression | GPU DMA-BUF/AV1, hotplug, wireless/audio/storage, suspend/resume, display/scale and interactive apps; documented actual pass/fail, not inferred from QEMU. |

Not every case requires a separate full VM image: share independent fixtures and parameterize tests without hiding state. Unit level tests for metadata schema/canonicalization, state transition restrictions, device geometry, partition plans, mount topology, authorization, compatibility, config/state migration, capacity arithmetic, transfer retry/delta, boot entry parsing, release selection and reference retention. Integration tests exercise actual filesystem and upstream engine, daemon and typed IPC; UI tests prove controls and accessible action paths. Security negative tests and end-to-end real firmware are mandatory; not unnecessary smoke tests. Test skips permitted only with specific reason/environment, documented risk and outstanding gate.

## 50. Test invariants and failure evidence

Every test records source/manifest identity and asserts invariants: active OS bytes unchanged until accepted activation; current signed boot artifact maps to exact eligible release; at least one valid boot or explicit recovery after interrupted update; preserved data/state consistent; unrelated partitions untouched; no plaintext credentials; actual event/job state truthfully reported. Verify absence of legacy packages and all dangerous host mutators in managed product. Existing user data checks use hashes, permissions/ownership and application-level readback, not merely directory exists. Collect serial logs, relevant journal, screenshot, engine output, partition/ESP manifest, release metadata/boot state and exit code. Store no secrets or real user data in test artifacts.

If hardware not accessible in CI, distinguish passed QEMU, static review and unverified physical. The user's earlier physical test is valuable baseline but not evidence for this redesigned lifecycle. A failing critical test blocks integration/publication; no removing tests or rewriting expected results solely to make green. Slow CI/environment issues must be diagnosed with actual evidence, not used to pass a skipped essential test.

# Part XIV — Execution order and acceptance gates

## 51. Milestone sequence

| Gate | Work | Exit condition |
|---|---|---|
| G-baseline | Freeze revision, audit trees, all current package/source versions, consumers, state paths, trust assumptions and existing installed artifact. Obtain baseline CI evidence. | Migration register each protected component and legacy consumer; exact source scope and reproducible old install fixture. |
| G0 Architecture | End-to-end spike per Sections 10–12; select engine, filesystem and secure boot/root binding, storage requirements. | Proof of real firmware, secure integrity, offline/delta, shared state and failed update fallback. No production work predicated on unresolved choice. |
| G1 Kernel/build | Pin upstream dependency/kernel stream, patches/config, signed construction archive and separate root composition, manifest/provenance schema, image verification. | Exact approved kernel/deps, reproducible inputs, two roots actually distinct; package and SDK existing gates pass. |
| G2 Deployment/boot | Implement shared engine integration, release verification, state classification, UKI construction, ESP/boot health and rollback. | Two versioned complete installed system releases boot via firmware through validated trust, correct state and fallback; no old boot dependency in new root. |
| G3 Recovery/installer | Minimal recovery mode, offline/network media, actual disk plans/authorization, full local payload and safe reinstall operations. | Real blank-disk install with no network, online same engine, independent local recovery, protected dual boot/source, interruption tests. |
| G4 Setup/normal runtime | First boot native setup, permissions, normal login/session, state initialization and component integration. | Durable setup and real desktop, all intended apps retained, no live exceptions, supported third-party discovery. |
| G5 Update | System daemon, native Settings/Update Assistant, release transport and transaction lifecycle, recovery refresh, state migrations. | Real cumulative OS update, incremental & full fallback, restart acceptance, failure rollback, third-party data preservation. |
| G6 Migration/security | Legacy migration/refusal, old APT client isolation, encryption support profile, trust rotation/negative, full failure matrices. | Explicit safe path for baseline, unsupported operations blocked, source/foreign data unchanged, no security downgrades. |
| G7 Cleanup and delivery | Remove superseded code/package/workflow/docs, architecture and supported recovery/update instructions, final exact AMD64 artifact and independent verification. | CI component/package/lifecycle and native SDK gates pass; owner test artifacts, evidence, limitations, clean working tree and review; no public release. |

These are dependencies, not artificial serial limitations: build and native UI work may move forward when contracts proven, but cannot claim completion before prerequisite gates. No broad speculative reorganization while G0 uncertain. Do not pause after a plan or prototype unless genuine blocker requires owner decision; implementation phase, when explicitly assigned, continues through every gate rather than replacing hard tasks with “future work.”

## 52. Commit/continuity strategy

Use dedicated branch for this phase; preserve baseline main until review/verification of complete integrated candidate. Coherent commits per working milestone, test evidence attached and meaningful author/subject. No unrelated refactors/mass renames, force pushes or public OS release. Keep original reconstruction mandate untouched and this specification outside product repository unless separately requested. Maintain progress/decision/remaining-requirement register outside production tree; checkpoint at completed stages, not substitute a short summary for authoritative requirements. On interrupted agent/session, reread both mandates, actual commit/worktree and evidence, resume unfinished task rather than restart or simplify. Actual Git state, not previous summary, determines work complete.

Final integration to main only with authorized merge and appropriate gates; if owner authorizes integration before physical testing, label physical verification outstanding and keep public release disabled. Report commits and synchronized branches truthfully. Do not assert clean tree, test counts or branch sync without checking. No new public OS release without explicit authorization, including automatic promotion of experimental kernel/update channels.

## 53. Documentation closure

Update README, Documentation/building.md, architecture.md, engineering.md, SDK.md and actual installer/build/recovery/update docs, Website/download and install pages and any old links/scripts. Explain UEFI/GPT amd64 profile, no legacy and no Try, offline/network media, supported source/target storage and encrypted profiles, shared data, update/restart/rollback, local recovery's retained full payload, how to select Recovery/Startup Disk, use the recovery menu bar (Wi-Fi, Terminal, diagnostics and safe restart/shutdown), external media needed for failed disk, old installation migration/backup, supported third-party install and isolated package environments, developer SDK workflow, working kernel source policy, trust enrollment and limitations. No marketing claims of Apple-level security, universal firmware Internet Recovery, all hardware support or seamless migration that tests do not demonstrate. Docs concise professional English, existing identity and attribution.

Provide recovery troubleshooting: cannot boot new entry, firmware/secure boot compatibility, missing recovery or failed payload, insufficient space, network/TLS and wrong clock, failed candidate/rollback, encrypted unlock, unbootable disk, preserving diagnostics. Do not teach unsafe blanket EFI deletion or disable Secure Boot as default fix. Provide exact artifact verification method and signatures/checksums; do not offer nonexistent public download. Include support status for ARM64 and unverified devices separately.

## 54. Final required delivery report

- Pinned baseline and final commit, branch/working tree status; actual changes mapped to original and new requirements.
- Selected G0 architecture and rejected alternatives with concrete test evidence; verified supported boot/trust/encryption profiles and limitations.
- Native desktop preserved, lifecycle implementation inventory and removed code/packages/workflows; no duplicate update or install engine.
- Links to build/component/kernel/package/image/verification runs and exact artifact downloads: offline and network media, hashes, manifests, provenance, update artifacts and recovery identity.
- Actual package and kernel versions, system and recovery artifact sizes, measured disk capacity needs, delta/full update bytes, boot/health/rollback verification.
- Tests pass/fail/skip counts and evidence; separate negative tests, QEMU actual UEFI and physical user verification. Real remaining limitations, known risks, migration eligibility and documented workaround if safe.
- Public release state and any public construction archive changes. No unrequested publication.
- All open critical defects explicitly blocking completion, rather than hidden under “complete” or a roadmap.

## 55. Explicit prohibited shortcuts and scope boundaries

No GRUB hidden behind Plymouth, no Syslinux legacy path, no full live desktop with installer auto-open, no copy-live-and-purge, no passwordless live user reused as Recovery, no host APT/PackageKit update behind native UI, no fixed OS A/B partitions, no handwritten deployment/delta/crypto engine, no unchecked arbitrary mount plans, no static signed “latest” success without identity match, no private keys on client, no unsigned per-machine UKI falsely labeled Secure Boot, no blanket /var rollback, no deleting foreign EFI or user apps for space, no fake progress or completion, no local-only build/test requirement.

Do not add a new app store, proprietary bootloader, general container platform, cloud account, telemetry, custom firmware, full-disk backup product, universal firmware Internet Recovery, unrelated compositor/UI redesign or broad upstream Linux fork. Do not copy proprietary interfaces/assets. Provide actual native lifecycle functions and clear bounds. Do not add capability solely because another operating system has it. Security, partition and compatibility work required by this phase is not optional scope creep.

A completed phase means all binding behaviors actually integrated and tested. A signature without authenticated root selection, offline recovery with only a pointer to network payload, update daemon that calls apt, fallback that boots mismatched kernel/userland, loss of passwords/settings after rollback or a new empty UI are architectural failures, not acceptable partial completion.

# Part XV — Technical references and unresolved validation

## 56. Upstream and source references

Repository evidence is pinned in Section 3 and this full specification. Important primary references for validating implementation against actual Debian 13 packages:

- [OSTree deployment model](https://ostreedev.github.io/ostree/deployment/) and [shared /var](https://ostreedev.github.io/ostree/var/) — deployment-specific roots/boot artifacts, shared mutable state and initial /var behavior.
- [OSTree composefs support](https://ostreedev.github.io/ostree/composefs/) — conditional support and verified root configuration; must verify shipped build options/kernel.
- [OSTree Debian trixie package](https://packages.debian.org/trixie/ostree) — package version/availability, not proof of enabled compile features.
- [systemd 257 systemd-boot](https://www.freedesktop.org/software/systemd/man/257/sd-boot.html) — UEFI only, ESP/XBOOTLDR, BLS, UKI and boot counting.
- [systemd 257 systemd-stub](https://www.freedesktop.org/software/systemd/man/257/sd-stub.html) — embedded command line and Secure Boot external override behavior, measured sections.
- [systemd 257 ukify](https://www.freedesktop.org/software/systemd/man/257/ukify.html) — UKI construction and signing.
- [systemd 257 systemd-sysupdate](https://www.freedesktop.org/software/systemd/man/257/systemd-sysupdate.html) — alternative versioned resources; validate against same gates.
- [Debian Secure Boot](https://wiki.debian.org/SecureBoot) — Debian signature trust and enrollment context; downstream trust not automatic.
- [mmdebstrap in trixie](https://manpages.debian.org/trixie/mmdebstrap/mmdebstrap.1.en.html) — independent root construction.
- [Current live-build configuration in trixie](https://manpages.debian.org/trixie/live-build/lb_config.1.en.html) — existing image model being retired.

## 57. Decisions that require real engineering proof

The preferred engine, ext4 default, exact signed root-selection mechanism, actual OSTree compile features/runtime integrity mode, production Secure Boot trust availability, existing ESP capacity, reboot timing/watchdog, supported optional encryption, Firefox/ComputerUse classification, and safe existing-install migration eligibility are not proven by a source audit. The specification deliberately makes them measurable gate outputs, instead of pretending they are already implemented. Recovery capacity and update delta sizes are likewise derived from candidate artifacts, not invented.

The two fundamental tradeoffs are unavoidable:

1. Strong release ownership means ordinary Debian host package installation is no longer a supported path to system mutation. Third-party isolation is required, not cosmetic.
2. Non-destructive transactional updates require retaining a previous bootable deployment, boot files and data compatibility; separate permanent A/B partitions are unnecessary, but retaining some additional bytes is essential. Independent full local recovery adds storage and refresh cost.

The architectural result should be a Tilanux-defined operating system lifecycle built on Linux/Debian, not a separate kernel fork or patched live distribution. The priority is correctness of the boot, trust, state, update and recovery boundaries before appearance.

