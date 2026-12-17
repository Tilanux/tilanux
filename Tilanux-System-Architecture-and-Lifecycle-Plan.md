# Tilanux — System Architecture and Lifecycle Engineering Plan

| Field | Value |
| --- | --- |
| Document classification | Normative architecture, engineering requirements and acceptance contract |
| Revision | 17 December 2026 |
| Maintainer | Asaad Khan |
| Product | Tilanux, Debian 13 Trixie, amd64, 64-bit UEFI |
| Repository | https://github.com/Tilanux/tilanux |
| Known-good native desktop baseline | https://github.com/Tilanux/tilanux/commit/e8e86a5709300282815a9ba53d6a1563fb55a9a3 |
| Lifecycle reconstruction baseline | https://github.com/Tilanux/tilanux/commit/ea11d3e3e20649fc78827d554c3696488ed01d7b |

## 1. Architectural authority and product definition

### 1.1 Purpose

Tilanux is an independently designed native operating-system experience on the standard Debian/Linux platform. This specification defines the intended final architecture of the installed operating system and its complete installation, setup, boot, recovery, maintenance and distribution lifecycle. It is a source of engineering truth, not a conversation transcript, implementation prompt, task checklist, progress tracker, or collection of competing design proposals.

The reconstruction preserves the already functioning native desktop and framework architecture while changing the parts that were coupled to a live desktop, experimental immutable deployments, or custom lifecycle management. The objective is a cohesive system whose native components are intentionally designed for Tilanux, without reimplementing correct Linux platform facilities or hiding architectural defects behind compatibility switches. Product behavior should be straightforward: boot from removable Recovery media, install the system, complete first-time setup, use the installed desktop, update through ordinary Debian package management, and enter an independent Recovery environment when needed.

The lifecycle separation takes inspiration from Windows installation and first-time setup and from the distinction between system and user data and deliberate graphical recovery workflows seen in other operating systems. The implementation, visual composition, branding, assets, source names and interaction details are Tilanux's own. This specification does not authorize copying proprietary software code, artwork, distinctive proprietary UI, Apple or Microsoft branding, or making Tilanux visually indistinguishable from another product.

The latest fixed architectural decisions supersede earlier plans, obsolete prompt files, previous task registers and experimental implementations. The prior successful desktop reconstruction remains a preservation baseline, not a requirement to retain obsolete lifecycle code. Within the approved design, source investigation determines the exact existing implementation to reuse and the most appropriate private API and target names; it does not reopen product choices.

### 1.2 Binding architecture

| Concern | Required final design |
| --- | --- |
| Platform | Debian 13 Trixie, official Debian userspace and binary kernel packages, AMD64 |
| Kernel | Unmodified Debian-provided normal kernel and separately installed Debian-provided Recovery kernel; no downstream Linux kernel build or freeze of Debian kernel updates |
| Installed system | Conventional mutable ext4 root, normal filesystem hierarchy, dpkg/APT package ownership and service lifecycle |
| Persistent user data | Independent ext4 Data partition mounted at /home; scoped, verifiable personal-data preservation |
| Source and runtime boundaries | Branch-by-branch ownership: shared functionality has one source owner, independently built and packaged for distinct runtime consumers |
| Boot | GPT, x86-64 UEFI, dedicated Tilanux FAT32 EFI System Partition (ESP), systemd-boot |
| Boot artifacts | Boot Loader Specification Type 1 entries, separate stock kernel and initramfs; no Unified Kernel Image, GRUB, ISOLINUX, legacy BIOS path or custom graphical bootloader |
| Dual boot | Existing Windows/foreign OS ESP and firmware boot entry left independent; narrow downstream systemd-boot EFI-only cross-ESP discovery and firmware-mediated selection |
| Branding | Existing Tilanux logo, Plymouth theme and coordinated framebuffer-to-graphical handoff; no kernel patch for branding |
| External media | One standalone Tilanux Recovery ISO, containing authenticated compressed installable system and full offline dependency closure; no live/try desktop or online/offline ISO variants |
| Internal Recovery | Independently bootable dedicated Recovery partition, own kernel/initramfs, compressed read-only SquashFS runtime, native utilities and Wi-Fi/Ethernet; obtain the system online when needed |
| Reinstall | One Reinstall Tilanux operation with a checked-by-default Preserve user data checkbox; unchecked selects clean reinstall requiring separate explicit destructive authorization |
| Fresh installation | Recovery installs system from external offline or authenticated online source; no temporary account or desktop session; normal setup belongs to installed system |
| First startup | Installed SetupAssistant performs first-start configuration and real account creation; normal PAM/LoginWindow entry follows |
| Desktop | Existing WindowServer graphics engine and native TilanuxUI stack retained; DesktopShell is the separate source owner of ordinary desktop composition (renamed from SystemUIServer) |
| Maintenance | Ordinary APT/dpkg, upstream Debian kernels/drivers and native Tilanux packages; independent Recovery image updates distributed through APT |
| Removed features | Custom system Update Assistant, immutable OS image/slot/generation deployment, system rollback, startup repair, legacy live system, try mode, obsolete installer/PAM/session accommodations |
| Delivery | On-demand GitHub Actions construction/verification during implementation; automated native package/upstream patch/repository/recovery-image publishing pipeline is the last integration stage |

### 1.3 Scope and supported guarantees

The initial reconstructed product supports AMD64 computers with 64-bit UEFI and GPT, stock Debian-compatible storage, graphics, networking and input hardware. New installations use the explicit four-role layout in Section 5 on one selected drive. Supported targets are positively identified blank media or a contiguous unallocated GPT extent, and supported reinstallation of an existing associated Tilanux layout. Multiple drives may be present and independently discovered. Existing foreign operating systems may coexist without modifications to their partitions or EFI boot files. No implicit resize, shrink, conversion, replacement of a foreign OS, storage-pooling implementation, custom boot environment, 32-bit EFI, legacy MBR boot, ARM architecture, hardware-specific kernel fork or new encryption system belongs to this reconstruction.

Existing standard encryption must be recognized and respected; unsupported encrypted layouts must be rejected safely. No ability to bypass or reconstruct secrets is implied. This release does not establish new encrypted-root installation or TPM-sealed unlocking. Ordinary Recovery access is not an account login; an unencrypted disk is physically accessible irrespective of a graphical password screen. Product documentation must distinguish preservation of data, legitimate account access, artifact authenticity and verified boot; these are different guarantees.

Actual hardware compatibility, boot latency, image sizes, kernel and firmware coverage, and UEFI Secure Boot trust-chain behavior are evidence-dependent. A fixed architecture does not imply every PC works. The selected implementation must be tested with actual versions and supported hardware, and verified limitations reported. Hardware failure is not permission to silently switch to an alternate product. A material conflict that cannot be resolved within this specification requires explicit maintainership decision before changing the product contract.

### 1.4 Engineering boundaries and authority

Requirements using must, shall, required, prohibited or equivalent mandatory wording are binding. The descriptions of private source interfaces prescribe responsibilities, invariants and data semantics; they do not dictate artificial abstractions or unnecessary exact private symbol spelling. Requirements are closed at the product/architecture level; the remaining choices are normal implementation details (existing library integration, actual version resolution, meaningful naming, measured capacity, error transport and proven upstream compatibility).

The governing document in the implementation repository must be this specification. Applicable agent instructions and any earlier prompt/specification must be reconciled with it; obsolete competing plans must not continue to control execution. Phase order in Section 17 defines integration dependencies and entry/exit conditions, not a list of work items. Execution records and task tracking belong separately to the implementation process, not to this specification. Existing work and Git history must be preserved. A dirty working copy, actual branch difference, older implementation or changed upstream interface must be inspected rather than guessed. New work is integrated incrementally onto the agreed working branch. Completion requires evidence; incomplete work is resumed in place after interruption.

## 2. System decomposition and source ownership

### 2.1 Core architectural model

Shared logic is owned by the closest coherent common dependency, not duplicated in its consumers and not imported from one environment into another. A capability used by SetupAssistant, System Settings and Recovery belongs to a shared framework/service domain below those consumers. A visual control shared by all native applications belongs to the UI framework; a window-manager-specific rendering primitive belongs to WindowServer or its rendering framework. An operation specific to installation belongs to the Recovery installation domain; an operation common between installing and updating Recovery belongs to an independent deployment component consumed by both. No dependency on another application's private directory, main executable, user profile, or runtime session may be justified merely by saving source changes.

Source sharing does not imply filesystem or process sharing between environments. A Recovery build may use the same libraries, C++ targets and upstream dependencies as the normal OS, but the resulting runtime contains its own required copies and services. The normal OS must boot and operate with the Recovery partition absent/unmounted. Recovery must boot and operate with the installed System entirely absent, corrupt, encrypted, inaccessible or unmounted. Explicit mounting of an installation target for authorized inspection or installation is not a dependency on it.

```mermaid
flowchart TB
    SS["System Settings"]
    SA["Installed SetupAssistant"]
    REC["Recovery application"]
    DS["DesktopShell"]
    RS["RecoveryShell"]
    LW["LoginWindow"]
    SVC["Shared capability clients and system operations"]
    WS["Shared WindowServer engine"]
    UI["TilanuxUI · CoreGraphics · Foundation"]
    LNX["Linux / Debian platform APIs"]
    SS --> SVC
    SA --> SVC
    REC --> SVC
    SS --> UI
    SA --> UI
    REC --> UI
    DS --> WS
    RS --> WS
    LW --> WS
    DS --> SVC
    RS --> SVC
    WS --> UI
    SVC --> LNX
    UI --> LNX
```

This graph is about source ownership, not a new process topology. A common library has no need to become a daemon merely because several components use it. A daemon is justified only by independent lifecycle, privilege or genuine cross-process coordination. Preserve the tested embedded SystemUIServer process integration while relocating its source and responsibility to DesktopShell if remaining within WindowServer is correct. Avoid extra C++ wrappers around native facilities solely to satisfy directory aesthetics. Private build targets, linked libraries, runtime units and IPC constitute real dependency boundaries; folder moves alone do not achieve architecture.

### 2.2 Repository ownership tree

The intended cohesive source organization is:

```text
System/
  Applications/                  # Installed native application entrypoints and presentations
    SystemSettings/
    DiskUtility/
    Terminal/
    ...                         # Retain other working apps and backends
  Library/
    Frameworks/
      Foundation/
      CoreGraphics/
      TilanuxUI/
      SystemServices/
        SystemConfiguration/
        Network/
        Accounts/
        Storage/
        Display/                # Only real shared capability boundaries
    CoreServices/
      WindowServer/             # Graphics, compositor, input, seat-neutral engine
      DesktopShell/             # Normal desktop composition
      LoginWindow/              # Normal authentication, greeter, session lifecycle
      SetupAssistant/           # Installed system initial setup and identity reconciliation
    Services/                   # Actual common and installed-specific service processes
Recovery/
  RecoveryShell/                # Recovery-only graphical composition
  Recovery/                     # Native Recovery application and workflow
  Installation/                 # Shared install/reinstall engine and typed orchestration
  Services/                     # Recovery-only service entrypoints and policies
  Resources/                    # Recovery-specific original assets, localizations, menus
Distribution/
  Boot/
    Plymouth/                   # Existing branding
    UEFI/                       # Boot integration, downstream systemd-boot patch
  Images/                       # Canonical system and Recovery construction and ISO assembly
  RecoveryDeployment/           # One package/image/boot deployment implementation
  Releases/                     # Signed manifest/acquisition and distribution contracts
  Debian/                       # Existing source/binary packaging and archive construction
Developer/                      # Actual build/developer tooling (retain real SDK)
Documentation/                  # Product documentation, not duplicate competing plans
.github/workflows/              # On-demand verification, then final automated delivery
```

The top-level Recovery domain is a product environment, not a second distribution or repository. Common modules may already be housed within System/Library/Frameworks/SystemServices; retain functional organization and relocate genuinely independent components into cohesive sibling owners. The names Network, Accounts, Storage and Display describe ownership boundaries, not a demand to create empty directories, duplicate SystemConfiguration, or break existing public API identities. The same rule applies to Distribution: existing correct facilities may move to the indicated domain instead of being rewritten. Use actual existing CMake and packaging conventions. No new universal service locator, plugin framework, generic message bus, overarching orchestrator daemon, standalone shared-service binary or additional source tree if existing native facilities serve the actual requirement.

### 2.3 Dependency invariants

- Native app presentations never supply reusable core operations to other applications by linking private application source. Promote correct reused code to its shared owner and have both callers use it.
- Common capabilities expose typed data and errors, not arbitrary shell commands, externally supplied privileged filenames or opaque dynamic dispatch. UI is unprivileged except where strictly unavoidable; privilege-separation and service/process policy live with their real operational owners.
- WindowServer owns rendering, compositor, input handling, surface management, GPU/resource lifetime, shared seat abstraction and protocol behavior. Composition owner supplies environment-specific policy and graphical contents. Neither engine nor ordinary DesktopShell contains a recovery/installer/live-session mode switch.
- RecoveryShell owns the Recovery backdrop, menus, utility presentation, operation navigation and restrained status surfaces; DesktopShell owns the Dock, launcher, desktop/workspaces, normal notification/Control Center, appearance, desktop wallpaper/motion wallpaper and session overlays.
- Shared visual primitives and effects, input/focus, accessibility, keyboard, localization, display scale, rendering and native theme resources are canonical. No separate Recovery theme engine or cloned widget implementation.
- SetupAssistant is an installed application integrated with first-start control, not a Recovery utility, not a temporary desktop app, not a hidden mode of System Settings or separate ISO.
- Normal LoginWindow and its actual PAM/session path remain the authority for normal account authentication. Recovery has no dependency on a preexisting installed account or success response fabricated by the DM.
- A capability common to initial deployment and Recovery maintenance has one implementation for image/boot version validation, staging, activation, removal and ownership reconciliation. Debian maintainer scripts invoke this implementation; they do not contain competing storage/activation algorithms.
- Build and package dependencies encode intended ownership. Recovery's runtime must not pull the full desktop because a common framework accidentally links to a shell target. A main-system package must not acquire a runtime dependency on Recovery solely because a control requests a one-shot reboot. Source-level separation is supported by actual target, symbol, package and service dependency evidence.

### 2.4 Existing implementation disposition and source evidence

The tested native integration baseline is commit e8e86a5709300282815a9ba53d6a1563fb55a9a3; the lifecycle branch ref lifecycle/reconstruction was resolved at ea11d3e3e20649fc78827d554c3696488ed01d7b when drafting this plan. The inspected earlier desktop source snapshot and preceding lifecycle audit establish the likely migration areas below. Detailed implementing source inventory must be reconciled against the actual checked-out commit and build graph. A path below from the prior baseline may already have been moved or replaced in the newer branch; do not resurrect a removed file to match this table. Preserve working behavior and actual public compatibility, not obsolete names for their own sake.

| Existing area / responsibility | Required disposition |
| --- | --- |
| System/Library/Frameworks/Foundation, LaunchServices, CoreGraphics, TilanuxUI | Preserve established interfaces, working Skia private link unit, independent rendering and native controls. Correct only actual lifecycle dependency or shared-ownership violations. |
| System/Library/CoreServices/WindowServer/src | Reuse compositor/rendering/input/backend engine. Separate composition configuration from engine; avoid rewriting working GPU, DMA-BUF, protocol or rendering internals. |
| WindowServer embedded SystemUIServer shell (including Shell, MenuBar, ControlCenter and secret-prompt components) | Move meaningful normal desktop composition to sibling DesktopShell; extract real shared rendering/presentation and operations separately. Existing desktop functionality remains. |
| System/Library/CoreServices/LoginWindow/{daemon,helper,data} | Preserve real PAM, normal users, seat/VT and session management; remove live/Recovery-specific authentication exception, installer autostart and fake session assistance. Share display bootstrap where appropriate without linking Recovery to normal DM policy. |
| Native Applications/SystemSettings and SystemServices/SystemConfiguration | Reuse network, display, locale, configuration, accounts and package-management clients. Extract shared backend from page-specific code. No dedicated custom Update Assistant. Keep genuine ordinary settings functionality. |
| Applications/DiskUtility/src/udisks and existing storage APIs | Reuse reliable storage inventory and ordinary supported disk/file-system operations. Move reusable logic to common storage owner so Recovery can compose a native utility independently. Privileged destructive target planning remains distinct from a generic disk list. |
| Native Terminal | Reuse terminal widget, PTY and native renderer and interaction patterns; Recovery supplies independent shell/process identity and restricted policy. |
| Existing installer UI, common/Partitioning.*, daemon/{Disks,Plan,Layout,InstallJob,InstallerService} at earlier baseline | Reuse valid disk probing, device/mount checks, typed plan/job/progress, native controls and tested error/cancellation mechanisms. Replace architectural assumptions and obsolete standalone Installer identity; do not retain a second installation engine. |
| Lifecycle Distribution/Recovery and Distribution/Images/Releases, existing acquisition/provenance code | Reuse correct signed-manifest verification, download, image build, artifact hashing, safe cleanup and core reusable operations. Replace immutable-generation/OSTree, UKI, permanent system payload and installed-authentication assumptions. |
| Distribution/Boot/Plymouth/tilanux-logo and installed Plymouth package | Retain existing brand, correct scale/handoff and standard initramfs integration. Do not create a new splash renderer. |
| Distribution/LiveImage including 0086/0087 session/DM scripts, GRUB hooks, legacy live package lists | Remove active product implementation, temporary users, live/autostart, password exception, shutdown workaround specific to live-medium, Try options, GRUB and ISOLINUX dependencies. Retain solely reusable build or package inputs in appropriate owners. |
| Distribution/Debian/debian including build/publish/fingerprint/preflight/version handling | Preserve proven package archive/signing/checksum/ownership mechanisms, change package graph and transitions deliberately. Last-phase automation builds on verified manual construction. |
| Session software-update services and System Settings software-update UI | Keep ordinary PackageKit/APT-facing functionality insofar as it remains standard; remove custom generation/update-authority paths and duplicate updater. No feature-complete Update Assistant implemented here. |
| Existing website and workflow documentation | Reflect single Recovery ISO and real APT archive; remove obsolete live/try/UKI claims and false security promises when architecture is integrated. No unrelated redesign. |

Already functioning native applications (Files, System Settings, System Information, Activity Monitor, Disk Utility, Terminal, Text Editor, Preview, Video Player, Calculator, Calendar, Clock), shared file and launch services, rendering and design-system behaviors are not rewritten for stylistic reasons. Resource/lifetime correctness, keyboard, accessibility and normal existing UI must not regress. Existing ABI/API changes must be justified and reconciled in clients, packages, SDK and tests, not hidden by permanent aliases except actual supported upgrade compatibility.

## 3. Stock Debian foundation and platform facilities

### 3.1 Kernel, modules and firmware

Use Debian-supplied linux-image-amd64 metapackage and its actual versioned binary dependencies, stock initramfs-tools, modules, relevant Debian headers, microcode, firmware and userspace drivers. Do not build a custom kernel, carry an ongoing downstream Linux patch set, copy kernel source into Tilanux, maintain a device-specific kernel fork, or freeze the normal kernel to the Recovery ABI. Remove prior custom kernel package/patch recipe and kernel pinning used solely for the discarded architecture. The only intended downstream OS-platform source patch in this scope is to the systemd-boot EFI executable (Section 11). Kernel configuration and initramfs inclusion must rely on supported Debian mechanisms and actual stock feature availability; if an existing Tilanux component requires a special kernel change, establish the real requirement and resolve it through upstream-supported interfaces before claiming this design works. No silently reinstated kernel fork.

The standard kernel integrates drivers through built-in support and loadable modules, and driver selection through normal device matching, udev/modalias, module dependencies and firmware loading. User-installed compatible GPU, storage, networking and other driver packages follow Debian's normal APT/dpkg installation, DKMS where applicable, modules.dep/depmod, initramfs hooks and reboot/reconfiguration requirements. No custom driver-install channel or dynamic module loader. Do not require all drivers to be compiled into the kernel. Preserve the tested graphics stack and support normal iGPU/dGPU discovery and appropriate rendering selection using existing driver/seat/graphics mechanisms. Do not promise every GPU combination, proprietary driver, power mode or application works on arbitrary hardware.

Recovery uses its own stock Debian kernel version, matching modules and initramfs. Include broad essential redistributable common storage and I/O, graphics, input, Ethernet and Wi-Fi drivers and firmware. The same stock binary may be used at release construction, but the installed system and Recovery are independent deployments and may later use different kernel versions. Never borrow modules from main root. An installed user driver update does not automatically become a Recovery driver; it remains an ordinary system package. Recovery receives driver/firmware/kernel changes only through release construction and its independent APT image update.

Include only legally redistributable firmware and proprietary components whose exact redistribution terms permit the distribution. Retain corresponding notices and source/source-offer obligations. APT's non-free-firmware availability is not itself a redistribution license for every binary. Retain user installation of authorized missing proprietary drivers via standard package mechanisms, document actual unsupported hardware. Do not redistribute unreviewed driver bundles or automatically fetch unsigned third-party kernel code.

### 3.2 Conventional root and standard system services

System is a conventional Debian root with /usr, /etc, /var, /boot, standard systemd targets, actual dpkg database, standard mount semantics, upstream PAM, logind, udev, D-Bus, polkit, NetworkManager and ordinary Linux system tooling. No immutable OS root, read-only system deployment, union package overlay, duplicated package databases, system/data merge layer, ostree-managed root, custom system-update authority or shadow copy of /usr. Users may install, update and remove permitted packages in the normal way.

Tilanux native packages own Tilanux-built system files and service configuration. Standard Debian packages remain the authority for Debian components. Use exact package dependencies, scoped repository configuration, valid signed trust and package file ownership; avoid custom restrictive runtime checks that prevent ordinary package management. Administrative users can intentionally change system packages and repositories; do not falsely claim a mutable Debian root is impervious to administrator changes. The project protects the default supported configuration against accidental conflict and unauthorized repository substitution through normal trust/packaging; it does not implement an anti-root security model.

## 4. Product lifecycle and environment contracts

### 4.1 High-level lifecycle

```mermaid
flowchart TD
    ISO["Single Recovery ISO"] --> R["Independent Recovery"]
    BOOT["Firmware → Tilanux systemd-boot"] --> SYSTEM["Installed Tilanux"]
    BOOT --> LOCAL["Internal Recovery"]
    LOCAL --> R
    R --> TARGET["Inspect and validate selected target"]
    TARGET --> FRESH["Install Tilanux: empty target"]
    TARGET --> RE["Reinstall Tilanux: verified installation"]
    RE --> KEEP["Preserve user data checked"]
    RE --> CLEAN["Preserve unchecked + destructive confirmation"]
    FRESH --> ENGINE["One verified installation transaction"]
    KEEP --> ENGINE
    CLEAN --> ENGINE
    ENGINE --> SETUP["Fresh SetupAssistant or authorized identity reconciliation"]
    ENGINE --> LOGIN["Valid preserved setup → LoginWindow"]
    SETUP --> LOGIN
    SYSTEM --> START["Validate installed first-start state"]
    START --> SETUP
    START --> LOGIN
    LOGIN --> DESK["Normal desktop and applications"]
    DESK --> APT["Standard APT/dpkg updates"]
    APT --> RECUP["Independent Recovery package deployment"]
    DESK --> LOCAL
```

The diagram's APT path is not a distinct update system. The internal Recovery arrow from desktop represents a one-shot restart request, not execution of Recovery inside the installed session. Boot into ordinary desktop and Recovery is mutually exclusive for one computer.

### 4.2 Runtime closure

| Area | Installed system | Recovery |
| --- | --- | --- |
| Kernel | Normal Debian kernel package lifecycle | Owned versioned stock Debian kernel/initramfs, matching modules |
| Root | Mutable installed ext4 | Compressed independently bootable read-only runtime |
| Graphics | WindowServer + DesktopShell, native frameworks | WindowServer + RecoveryShell, native frameworks compiled/packaged into Recovery |
| System services | Complete normal service set | Only essential dedicated service units and dependencies |
| Login / setup | LoginWindow, actual PAM and integrated SetupAssistant | No desktop login, no temporary user session |
| Network | Normal saved NetworkManager profiles and user authorization | Independent runtime NetworkManager/D-Bus, ephemeral credentials |
| Programs | Normal native apps, user applications, standard package management | Recovery workflow, disk utilities, restricted terminal, diagnostics, network and power controls |
| Data | Standard /home mount | Only explicitly authorized target mounts needed for selected operation |
| Updates | APT resolves normal Debian/Tilanux packages | Image replacement from installed system APT; known independently provisioned release version |
| Failure independence | Operates without mounted Recovery | Operates without any file or service from System |

The single Recovery runtime is used from external media and internal Recovery. Source media and valid target detection affect available acquisition paths, not feature-specific duplicate executable, product variant or source ownership.

## 5. Storage architecture and preservation

### 5.1 Required GPT layout

The four roles reside together on one selected disk. Allocation on an empty disk creates a GPT only after positively confirming that the disk is empty or an explicitly prepared eligible target. On an existing GPT disk only the selected contiguous unallocated extent is eligible for new roles. Existing supported reinstall reuses validated existing extents. Never assume device enumeration order, labels, partition numbers or first ESP. Use PARTUUID/filesystem UUID and actual device identity and topology.

| Partition | Filesystem and role | Contents / standard mount | Minimum sizing rule |
| --- | --- | --- | --- |
| Tilanux EFI System Partition | GPT ESP type, FAT32, dedicated to Tilanux | UEFI binaries, signed shim/trust artifacts as needed, Type 1 loader entries, normal and Recovery separate boot artifacts; normally mounted at /boot/efi | 1 GiB floor plus measured requirement |
| System | Standard Linux filesystem type, ext4 | Conventional mutable /, dpkg, system files/configuration and system-wide applications | 32 GiB floor plus measured expanded root/working space |
| Data | Standard Linux filesystem type, ext4 | /home, all actual user home directories and root-owned bounded maintenance directory | At least 8 GiB and adequate acquisition staging capacity |
| Recovery | Standard Linux filesystem type, ext4, dedicated | Versioned Recovery runtime image, matching metadata and transaction records; mounted only as needed in normal OS | 4 GiB floor plus measured two-image/staging capacity |

Use stable declared identity, not a filesystem label as authentication. Partition types and labels remain standard. No XBOOTLDR, system A/B deployment partitions, hidden duplicate root, separate OS-update volume, permanent compressed full-system image on internal Recovery or nonstandard path overlay. Existing foreign ESPs and partitions remain entirely independent.

### 5.2 Capacity and alignment

Allocate ESP, System, Data, Recovery in this order, on a new eligible region. Accounting uses checked integer byte arithmetic, actual logical and physical sector geometry, alignment at 1 MiB (respecting stricter actual geometry) and GPT metadata reservation. Reserve the Recovery extent at the end and allocate Data the remaining aligned region. If every measured minimum cannot fit, reject the target before writing GPT or formatting. Do not auto-resize unrelated filesystems or partitions. A measurement-based size specification prevents guessed image sizes from becoming product guarantees.

- ESP capacity is the larger of 1 GiB and required current plus previous usable normal kernel/initramfs, active plus staged Recovery kernel/initramfs, trust/loader/metadata files, staged replacement and at least 256 MiB free reserve, rounded upward to a 256 MiB boundary. Size the FAT32 implementation and actual overhead appropriately; verify usable bytes before install and every update.
- System minimum is the larger of 32 GiB and the verified expanded installed-root footprint plus working capacity equal to the larger of that footprint or 8 GiB, plus 2 GiB reserve, rounded upward to 1 GiB. Normal preferred size is 64 GiB or the larger minimum where the remaining roles fit. Smaller supported disks may use the measured minimum. The working-space check includes package configuration and the clean-reinstall transfer of still-needed authenticated artifacts; the real required capacity takes precedence over the floor.
- Data minimum is the larger of 8 GiB and complete measured online payload/package staging requirement plus 2 GiB free margin, rounded upward to 1 GiB. Existing personal files may consume that free space; preflight each reinstall from actual filesystem allocation. Refuse online reinstall when required safe staging capacity is unavailable; the external offline media path can supply artifacts without consuming that staging allocation. Do not delete user files to make room.
- Recovery capacity is the larger of 4 GiB and two measured compressed runtime versions plus required package/deployment and metadata/staging capacity and at least 1 GiB reserve, rounded upward to 1 GiB. Two bounded Recovery versions enable safe image replacement only, not system A/B rollback. Kernel/initramfs artifacts have separately accounted ESP capacity. Never estimate headroom using uncompressed directory sizes alone.

The layout plan must display actual sizes, selected drive/model and identifiers, allocated extents, role reuse or formatting, free capacity and scope of writes in native UI. For reinstall, calculate capacity on the existing layout, including actual Data usage, old/current Recovery size and available ESP space. Inadequate supported extents are not permission to resize a foreign partition. If the running Recovery/source drive is the selected target, existing partition roles and source pinning must prove safety; otherwise deny the operation.

### 5.3 Dedicated EFI and foreign OS noninterference

Tilanux must not use, modify, format, resize, update or copy files into the existing Windows/foreign ESP. Do not touch Microsoft Boot Manager, BCD, Windows Recovery, reserved partitions or foreign filesystems; do not remove unrelated NVRAM entries. Read-only discovery is allowed when needed for identification. All boot-related normal kernel, loader, theme and Recovery maintenance operations must first validate the exact associated Tilanux ESP mount and device. Missing mount is a hard failure, never permission to install to the underlying directory. Reinstall reuses the expected dedicated ESP. Creation is for fresh installation only. Do not silently select another ESP based on size, label or order.

A disk may have multiple ESPs; firmware handling varies. Verify the intended independent boot paths on suitable hardware. If firmware cannot support this layout, report that compatibility blocker instead of mutating Windows' ESP or quietly adopting a shared partition. Firmware must remain an independent route to Windows even when Tilanux loader/kernel/Recovery fails. This applies equally to clean reinstall.

### 5.4 User data and system software boundary

Preserving Data is not identical to preserving every system application or every byte of the previous root. Conventional APT and system-wide Flatpak files live in their normal system paths, not an invented Data-package overlay. User-local software/data in /home remains on Data and may need compatible runtime. The supported preservation semantics are:

| Item | Data-preserving reinstall |
| --- | --- |
| Files in actual user homes, hidden user application/config directories | Retain content, paths, permissions, owner IDs, extended attributes and ownership; never format Data or recursively re-own all files |
| User-local applications, user-level Flatpak and their data in home | Retain files; only report and reconcile real runtime compatibility |
| Supported account identities | Restore validated local human account mappings, permitted administrative membership and legitimate authentication state if recoverable; do not recreate missing secrets |
| Selected machine preferences | Preserve validated hostname, locale, keyboard, timezone and authorized setup association only; user-scoped preferences remain in home |
| System-wide APT apps and extra drivers | Inventory readable original package state for transparent report; reinstall compatible explicitly requested packages from authorized repositories when available; otherwise report what must be reinstalled |
| System-wide application data, /var, /etc, system Flatpak, local programs outside home | Not generally preserved; no wholesale restoration of these paths or stale package databases |
| Network passwords, SSH host keys, service private credentials, machine ID | No blind copy or cross-machine identity reuse; fresh legitimate machine-specific state unless an explicitly safe required compatibility mechanism exists |
| Foreign drives/partitions | No modification by installation transaction |

Only the Data role's protected maintenance directory may be temporarily written by the preservation engine outside explicit account/setup work; no personal file is used for staging, deleted, overwritten, silently moved, or arbitrarily reassigned. A complete system-wide data-preservation guarantee would require a different product contract. The UI must state actual limits before operation, not promise that all apps and settings will reappear.

### 5.5 Installation association and source-safe metadata

Maintain a minimal versioned installation association record shared by installed behavior and independent Recovery on the associated Recovery filesystem and protected Data maintenance directory /home/.tilanux (root owner, mode 0700, no symlinks or writable ancestor that permits substitution). Include installation UUID, architecture, layout schema, associated System/Data/Recovery/ESP partition IDs, corresponding filesystem IDs as appropriate, and minimal durable setup association. Store no user passwords, secrets, arbitrary paths or duplicated package/account database in this record.

The record identifies expected relationships; neither filename, label nor self-asserted metadata proves ownership. Validate real partition type, disk topology, role geometry, UUIDs, mount identities, root contents where readable, records agreement and source protection. Clones, duplicate UUIDs, conflicting records, missing/replaced disks and ambiguous foreign layouts must produce explicit errors prior to writes. The ordinary installed root's protected setup state is authoritative for normal startup. Association metadata supports reinstallation after root failure, but cannot by itself authorize bypassing setup, accounts or authentication.

Store transient acquisition/installation artifacts in a protected transaction subdirectory, not in per-user homes or the read-only Recovery root. Bind the staging mount to the validated Data volume, ensure no symlinks or hard-link substitution, atomic metadata publication and durable directory/file operations. Use measured free capacity and clean bounded temporary state on completion/cancellation. Do not leave a complete multi-GiB installable system indefinitely on Data or Recovery. Preserve independent recovery from root loss with the operation journal on the verified Recovery filesystem.

### 5.6 Account preservation and failed-root identity reconciliation

If the old root is readable, retain only essential validated local interactive account identity and permitted authorization data: actual username, UID/GID, home mapping, eligible supplementary groups, appropriate valid normal authentication records and bounded allowlisted machine settings. Account metadata must be captured through standard Linux semantics and deliberately reconcile against new system-reserved users/groups and security policy. No wholesale copying /etc/passwd, /etc/shadow, /etc/group, /etc/sudoers or any arbitrary system service credentials. Never convert an account to an administrator merely by its name, accept external role hints as authority, or create duplicate UID/GID conflicts.

Handle sensitive data in memory or protected staging with no weaker protection than its original storage; never log password hashes, store plaintext passwords, write authentication data into the installation association or maintain a second long-lived credential database. Respect encryption and legitimate unlocking. Temporary sensitive information is cleaned after verified restoration; file-system deletion is not a forensic sanitization guarantee. If protected staging cannot be provided, decline unsafe credential transfer rather than create a weaker secret store.

If the original account/authentication records are lost or invalid, a supported degraded data-preserving reinstall may preserve actual homes, content and numeric ownership without promising authentication restoration. Installed SetupAssistant explicitly presents an identity-reconciliation state, permits a legitimate new permanent account with a nonconflicting UID and supported administrative policy, and explains that old data remains unchanged pending authorized reconciliation. Do not infer former ownership from directory names, recursively chown all homes, create an account that silently inherits someone else's existing numeric identity, reset passwords automatically, or grant access to data just because a new username matches an old directory. Reassociation must require verifiable identity relation or explicit legitimate authorized ownership action; unsupported or ambiguous mappings remain unchanged and are reported for manual recovery. If the Data volume cannot be validated, legitimately unlocked, mounted safely or protected, refuse the preserving operation instead of claiming success.

### 5.7 Two reinstall policies and destruction boundary

Reinstall Tilanux is one operation with two mandatory, mutually exclusive policies. The native checkbox Preserve user data is checked by default; deliberately unchecking it selects Clean Installation. No implicit default destructive policy, separate clean installer, separate ISO, automatic fallback or duplicated workflow.

| Role / state | Preserve user data (default) | Clean reinstall (explicit opt-in) |
| --- | --- | --- |
| System | Replace authorized System with verified conventional root | Replace authorized System with the same verified root |
| Data | Reuse existing filesystem; retain user files and supported identities | Reformat identified Tilanux Data filesystem; remove previous homes, personal files, user-local apps and settings |
| Existing system-wide software | New canonical root plus supported compatible reconciliation | New canonical root only, no old software/driver inventory replay |
| Tilanux ESP | Reuse; reconcile Tilanux boot files and entries | Same; remove obsolete Tilanux system artifacts, not another OS's files |
| Recovery | Preserve last usable independent environment and update/reconcile only as required | Same; never erase the running Recovery image or its backing source |
| Association and setup | Maintain installation association to preserved Data; validated completed setup may go to LoginWindow, else identity reconciliation | New installation UUID, new formatted System/Data filesystem UUIDs, new setup-required state, no restored old identities |
| Other operating systems, unrelated volumes | Untouched | Untouched |

Clean reinstall means an intentionally fresh Tilanux installation on the already verified Tilanux System and Data roles. It is not a whole-disk erasure, foreign partition conversion, factory rollback, universal secure-wipe utility, or forensic deletion promise. Both policies reuse the same required GPT extents. Unknown or unsafe target identity blocks both. No irreversible Data operation is permitted unless the explicit clean plan is independently confirmed by the user and revalidated at the destructive boundary. Missing, malformed or stale policy is rejected by the privileged backend. Changing policy/target/artifact or relevant topology invalidates prior confirmation and affected stages. Never infer change in consent from a failed preservation operation.

### 5.8 Storage planner, authorization and concurrency

Read-only inventory identifies drives by stable identifiers and actual current kernel topology, capacity, partitions, roles, mounted filesystems, filesystem type, encryption and source dependence. Use proven libblockdev/UDisks/libparted or the existing standard native backend where appropriate; avoid a new partitioner or parsing human-oriented command output where structured APIs exist. Privileged operations use typed plan with validated extents, action scope, intended target identity and exact policy, not arbitrary shell input. Each operation obtains exclusive control of its target; hotplug, mount-state change, device substitution, invalidated identity, source dependence, partition overlap, geometry mismatch or concurrent modification invalidates the plan.

Explicitly confirm actual writes and the complete data impact. Separate confirmation is required for deleting Data under the clean policy. Use pinned device/mount handles where appropriate, checked paths and no-follow semantics; prevent symlink/path traversal or device replacement. Revalidate immediately before formatting, writing boot artifacts, changing mounts, publishing metadata and activating deployment. Unmount only mounts owned by the transaction or explicitly validated necessary targets. Do not use force-unmount of unrelated devices as error recovery. Apply power inhibition during destructive stages. If a storage operation fails, report the specific unmet condition and safe remaining choices without automatic destructive retry.

## 6. Native graphical environment and composition

### 6.1 Shared engine, separate composition

WindowServer remains the authority for display management, rendering, graphics synchronization, surface lifecycle, input dispatch, GPU resource lifetime, native compositor protocols and common scene effects. Preserve existing tested device/render paths (including Skia integration, GPU-resource corrections and DMA-BUF support) and existing public graphics APIs. Expose the appropriate composition entrypoints and reusable primitives without adding a global installer/session flag that changes desktop behavior. Source separation and link boundaries must be demonstrated; a name change alone is insufficient.

DesktopShell replaces the embedded SystemUIServer name and owns the ordinary desktop composition. Its source becomes a meaningful independent sibling of WindowServer; retaining it as an embedded linked composition in WindowServer is preferred if that matches the present efficient process boundary. Do not split processes just to match source names. Migrate includes, target names, resource bundles, internal namespaces, build dependencies and tests. Preserve established public interfaces and ABI/IPC identities where the private move does not require otherwise. Existing menu bar, Dock, workspace management, Launcher, Control Center, notifications, appearance propagation, app activation, motion wallpaper, lock interface and normal system overlays must continue working.

RecoveryShell is the independent native composition for Recovery. It may use the same compositor implementation, shared UI toolkit and reusable menu/backdrop/input/status primitives; it has an independent target and resource closure and no link dependency on DesktopShell. Its entrypoint starts precisely the required Recovery composition. No reuse by launching DesktopShell and disabling Dock, lock, login, application menu or settings features. No Recovery source imports normal desktop private menus, session state or account profile. No special restricted desktop mode.

SetupAssistant and LoginWindow may share a cohesive display/seat bootstrap facility that owns the startup and handoff of graphical context; do not create a duplicate compositor or DM engine. Their normal installed security lifecycle must not be altered to satisfy Recovery. The shared graphics engine can run in a dedicated Recovery environment without an installed interactive session by using the actual supported seat/VT system described below.

### 6.2 Shared operation semantics

The canonical networking client performs device discovery, scans, available network state, secrets and connection lifecycle against the appropriate environment's NetworkManager instance. Common presentation uses TilanuxUI controls and relevant original iconography. The same logic is reused in System Settings, SetupAssistant and RecoveryShell; their policy on persistent profiles differs as required.

The canonical account client performs authorized account management using standard Linux account operations, AccountsService where actually appropriate, normal privilege boundaries and standard PAM for normal authentication. SetupAssistant owns the pre-login workflow and initial-account policy, but it must not have a parallel general account implementation. Recovery does not need installed account login and must not import normal account authentication into boot. Preservation-specific capture/reconciliation is owned by the installation domain, using appropriate shared account operations rather than unrelated Recovery copies of normal LoginWindow.

The canonical system configuration capabilities handle locale, keyboard/input, timezone, time synchronization, hostname and display/appearance operations. Recovery applies only settings needed for that environment; SetupAssistant configures the installed machine and user appropriately, and System Settings continues ordinary configuration. Runtime configuration is not copied blindly across environments; common source behavior differs only through real backend/context ownership. Storage inventory and actual filesystem operations, display information and hardware diagnostics have the same common source principle. No duplicate generic Disk Utility backend or parallel terminal renderer specific to Recovery.

## 7. First startup, SetupAssistant and normal authentication

### 7.1 First-start control

SetupAssistant is part of the installed system package closure; it is not distributed as an interactive standalone external setup utility in Recovery. The installer lays down a valid root, Data mount, legitimate host identity and explicitly initialized setup state; on the next normal boot, installed startup control starts SetupAssistant before any normal account session when setup is required. For validated preserved completed setup, normal LoginWindow runs instead. A degraded preserving reinstall runs identity-reconciliation setup and must not imply old credentials have been restored.

Use root-owned protected durable atomic setup state stored in the normal installed root (for example /var/lib/tilanux/setup/state.json, with an appropriate versioned schema). Only the first-start controller and narrowly authorized setup backend may write it. State is required, in-progress, completed, or identity-reconciliation-required; retain only necessary phase identifiers and non-secret progress information, with actual durable system/account validation. Do not infer setup from machine-id, arbitrary file existence, /home emptiness, user count or systemd ConditionFirstBoot alone. There must be no reusable password in state or fabricated completed marker. Initial state is set explicitly by the verified installation transaction. Clean reinstall always starts from required. A normal package update must never reset completed state. Legacy already configured conventional Tilanux installations without this role require explicit safe package migration based on real installed identity/session evidence, not automatic destructive setup or repartitioning.

There is one installed graphical lifecycle owner: when setup is required, normal DM session/greeter creation waits for completion. SetupAssistant has a dedicated appropriate restricted noninteractive graphical identity and its authorized privileged backend. Reuse shared display startup/seat primitives, not a temporary normal user, automatic login, fake XDG desktop session, PAM bypass, disabled lock screen or auto-created throwaway profile. Validate actual device access, shutdown and handoff. Upon validated completion, release the setup display/seat, start ordinary LoginWindow and allow normal real authentication. Do not retain the setup password to auto-login. If graphics or backend fails, maintain incomplete state and an actionable retry path; do not open normal desktop with fabricated privileges.

### 7.2 First-start experience

Use native Tilanux theme, existing shared widgets and coherent original first-start layout. Required flow:

- Welcome, language and region with actual supported locale and translations; keyboard/input selection and test.
- Network selection, connection, password input and optional skip. Setup is fully usable offline for an installed system already containing its required closure; no invented mandatory Internet login or remote account.
- Date/time and timezone, correct synchronization behavior where network is available.
- Computer name/hostname with actual valid Linux name, and scoped machine identity.
- Create permanent local user identity and password; confirm password and validate availability, normal account rules, home mapping and administrative privilege policy.
- Apply appropriate appearance preference and essential user defaults through shared native facilities, not a separate settings database.
- Complete with truthfully validated durable configuration, permanent account and legitimate normal graphical login.

Keep the flow concise; reuse existing controls and service clients. Real loading/progress and errors, keyboard navigation, scaling, accessibility/focus, localized text and native modal/panel behavior must work. Do not duplicate System Settings pages or import their private implementation. Do not force a full tutorial, marketing wizard, mandatory telemetry, account cloud service, browser or third-party UI shell.

### 7.3 Account creation and interruption

First account on a fresh install or clean reinstall is a normal local non-root user with intended administration through Debian standard sudo group and normal PAM/polkit permissions. Root is locked by default; no separate root password, passwordless sudo, hardcoded credentials, autologin, temporary generic user or custom credential database. Generate correct unused UID/GID according to normal policy; validate no collision with system users, stale preserved home ownership or existing accounts. Create home on the verified mounted Data role. Use standard account/password-setting APIs with transient secrets, no shell interpolation, no credential logging or state persistence.

Before advancing past account creation, validate actual account identity, group membership, home owner, path and mount, and legitimate authentication/authorization policy. Track durable completion boundaries atomically. A reboot after partial creation must safely recognize and resume the actual intended user instead of creating duplicate users, overwriting homes or elevating an unrelated user. Invalid username, password, duplicate account, write failure, missing Data mount, inability to persist state or interrupted preference application must surface a real error and safe retry.

Preserving reinstall restores supported valid existing identities according to Section 5 and must not rerun fresh account creation unnecessarily. If original identity is missing, show the explicit degraded reconciliation state; do not suggest a fresh user grants automatic access to preserved homes. Clean reinstall must import no prior root/Data account records, and always requires fresh setup. Normal first-start preferences must actually take effect, and a real newly created or preserved account must pass normal PAM/LoginWindow authentication before the user reaches ordinary desktop. Existing LoginWindow behavior, session lifetime, normal lock/security, greeter and power state must not regress.

## 8. Independent Recovery runtime

### 8.1 Runtime composition and compressed root

Recovery contains its own official stock Debian kernel/initramfs, matching module tree and firmware, read-only Zstandard-compressed SquashFS root, essential systemd services, network/storage, certificates and keys, native WindowServer/RecoveryShell, TilanuxUI/CoreGraphics/Foundation and curated independent dependency closure. Use one image construction path. Do not construct it by booting the full desktop and applying restrictions. No user-facing live environment, Try Tilanux, normal DM/login, temporary user profile, desktop session, full applications suite, Dock, workspace/launcher, remote browser, installed service dependence or general system updater inside Recovery.

Select SquashFS with Zstandard for its compressed read-only runtime. Start with mksquashfs Zstandard level 15 and normal measured block-size behavior; tune only within the selected format based on boot/read latency, memory, compressed size and build-time evidence. Verify actual kernel SquashFS/Zstandard support, corresponding initramfs tools and standard loop/filesystem support. Do not retain EROFS, OSTree or alternate production root image formats. Keep the Recovery image as small as the actual functional dependency closure permits without stripping essential hardware support. Do not set an unverified marketing image size or remove needed firmware merely to hit one.

Runtime state uses bounded tmpfs for /run, /tmp and precisely required service writable paths. Keep the root image read-only; no full desktop writable live overlay, persistence file or general installed-root fallback. Runtime logs, D-Bus, NetworkManager profiles and secrets are ephemeral and private. Assembly excludes unnecessary documentation, development tooling, video/audio/desktop-only packages and cache/state, while retaining required licenses and appropriate legal notices. Package/link dependency inspection and actual boot/utility tests establish what may be excluded. Do not delete arbitrary shared libraries based solely on filename. Retain static fonts, icons and existing Tilanux appearance assets independent of the installed root.

### 8.2 Driver and firmware closure

Include the official versioned Recovery module tree and appropriate up-to-date redistributable firmware needed for broad storage/network/input/graphics coverage: NVMe, AHCI/SATA, USB—including storage and input—common eligible controller drivers, Ethernet/Wi-Fi, supported Intel/AMD/NVIDIA display and respective Mesa/kernel paths, ext4, FAT, SquashFS and standard partition/filesystem utilities. Include essential early-storage and display modules/firmware in initramfs before mounting runtime. Ensure exact module/kernel ABI and depmod data; verify real dependency/alias matching, actual device enumeration and fallback rendering. The intended runtime offers broadly useful universal drivers supported by Linux; it does not implement or claim support for every device or bundle every GPU vendor package.

Include standard networking userspace and firmware for actually supported wireless devices. Use only unmodified upstream driver packages and firmware for which redistribution is permitted, preserving applicable obligations. Do not copy user-installed drivers from Sysroot, need an installed DKMS package or borrow GPU driver libraries. Hardware not covered by the Recovery closure must fail clearly; normal installed Debian users may install authorized drivers through APT after setup. Recovery image updates can expand/refresh required hardware coverage independently.

### 8.3 Boot and independent service lifecycle

The Recovery boot entry loads its own stock kernel and initramfs via standard UEFI Type 1. Its initramfs receives the intended source kind and version/role identity, validates source media or local Recovery filesystem, mounts that containing filesystem read-only, pins the selected image, loop-attaches the compressed SquashFS read-only and hands off to systemd. Use standard initramfs-tools, kernel filesystem/loop facilities and only necessary source-discovery logic. Do not import previous immutable system root discovery/handoff or choose arbitrary first matching label. Boot must not read installed root/config/account/theme files; source unavailable, ambiguous, mismatched image/kernel or failed mount produces a bounded recoverable diagnostic exit. No fallback normal login/desktop.

The underlying local Recovery filesystem may be opened/remounted temporarily writable for explicitly authorized deployment, association/transaction metadata and readiness records once independently validated. The running mounted SquashFS and its backing file remain immutable and pinned; never overwrite, rename-away in a way that breaks boot resolution, detach or delete the active source. External media remains read-only throughout use; no installer writes to it. Restore appropriate access/mount policy when operation ends. This narrowly scoped runtime management write does not make Recovery root mutable.

Systemd Recovery graphical target starts ordinary required udev, D-Bus, storage/network and dedicated display services in the correct order. Use existing libseat/graphics abstraction and the seatd backend for the restricted noninteractive Recovery display-service identity; constrain socket/device access to appropriate real service identities. Verify actual seat/VT acquisition and backend support in stock Debian rather than pretending a noninteractive service is a logind user class. No fake PAM session, autologin, root desktop shell, fabricated authentication success or installed-account mounts. If the real platform cannot support the prescribed seat path, investigate actual compatible upstream integration; a material alternative architecture requires explicit resolution. Keep normal installed system logind/seat/PAM behavior unchanged.

Recovery graphical composition and application run with the least privilege needed, communicating through the existing refactored typed IPC/service mechanism with a constrained privileged installation/storage service. Systemd unit isolation must be compatible with required devices and selected mounts; no unnecessarily global privileges. Only applicable service UID/socket policy, local IPC peer identity and operation validation grant authority; physical access upon Recovery boot is not a bypass of encryption, signature checks, target validation or explicit destructive confirmation. No auth requirement using existing installed accounts for entering Recovery, and no copying installed passwd/shadow into an ordinary Recovery PAM environment.

### 8.4 Recovery graphical design

The RecoveryShell provides an original, consistent Tilanux visual experience that is recognizably part of the OS while distinct from its normal desktop. Use the existing Tilanux branding, system wallpaper asset, palette, typography, native theme/materials, standard controls, system icons, menu behavior and dialog primitives. The intended aesthetic is restrained, deliberately composed, inspired by the utility-oriented simplicity of macOS Recovery, with Tilanux's own visual design and layout. No Apple assets, Apple logo, copied proprietary artwork or exact clone of the macOS interface. No screenshot imitation, webview UI or new standalone toolkit.

At startup render the existing static wallpaper full-screen on every enabled output. Use proper cover/aspect-preserving scale and crop, logical display scaling, coordinated multi-output presentation and actual compositor/native graphics blur combined with controlled dimming for contrast. No stretched wallpaper or simulated blur image that behaves incorrectly under scale/resolution changes. Reuse shared effect and theme implementation; use contrast-safe native software rendering/fallback when GPU acceleration/blur cannot work. No motion wallpaper, AV1 runtime, workstation desktop icons or ordinary Dock.

Use a restrained centered utility window in the available working area, sized by content and shared Tilanux metrics, adaptable to common smaller screens with actual scrolling and focus. Its hierarchy is intentional: primary Install Tilanux or Reinstall Tilanux action, essential Disk Utility and Terminal, diagnostics/system information when applicable. These are real native operations, no inert tiles or placeholder status. The main window remains stable as asynchronous disk/network results arrive; no unnecessary layout shifts or simulated progress. No Try, Startup Repair, OS rollback, normal Control Center, launcher, lock, browser, generic desktop app or unnecessary user-session UI.

A full-width native top bar has a Recovery-specific menu model and shared rendering/interaction primitives:
- Recovery/application menu: appropriate about/help and real restart/shutdown actions, no ordinary account/application switching.
- Utilities: launches actual Disk Utility, restricted Terminal and essential diagnostics without desktop private dependencies.
- Contextual Help as useful; no links requiring a full installed browser.
- Wi-Fi/network status and controls: adapter state, available networks, connection and password interaction, actual progress/errors; wired status.
- Keyboard/input selection and necessary accessibility/basic status controls; power state only where actually available.
- Restart and shutdown with active-operation-aware behavior, explicit cancellation/critical-stage warnings and real standard power calls.

The top bar remains usable while an operation progresses except commands that would violate transaction safety. Menu navigation, keyboard/focus, Escape dismissal, pointer, accessible names/states, localization, DPI/scale, contrast, screen-reader-facing semantics and modal interactions use the shared framework. Test actual framebuffer output and small-screen interactions, not disconnected mockups. No visually decorative numbering, meaningless text, excessive explanation, fake badges or redundant controls. Progress UI shows actual stage, known bytes/percentage where measurable, indeterminate state where not, current error context and allowed actions. UI thread is not blocked for partition probes, signature verification, decompression or network transfer.

### 8.5 Context-dependent home and installation option

The primary action is derived from the actual recognized storage/boot context. External media normally provides Install Tilanux when no verified installed target exists; internal Recovery with validated associated installation presents Reinstall Tilanux; external media may also detect a valid existing installation and offer Reinstall Tilanux. The same application may allow explicit selection among supported targets/operations. Ambiguous, corrupt or encrypted metadata does not imply an empty drive. A damaged root with valid independent association may be a reinstall target; if the association cannot be safely resolved, show diagnosis and no destructive default. Do not derive erase authority from booting external media or from labels.

For Reinstall Tilanux the option screen contains **Preserve user data**, checked by default whenever a target is newly selected. Checked copy explains that personal files and supported accounts/preferences remain and that system software is replaced, with some system-wide packages/drivers needing reinstallation. Unchecking the option deliberately selects the clean policy; update consequence text immediately to convey that all existing user accounts, personal files, applications and settings on that Tilanux installation will be removed. The final action becomes **Erase and Install** instead of **Reinstall**. A second native destructive confirmation identifies the actual selected installation, System and Data roles and drive, states that their existing contents will not be retained, advises backup of important files, and offers Cancel as the safe default. Unchecking alone performs no write and does not constitute authority. Fresh installation onto eligible free/blank space has no preservation checkbox. No separate Clean Installer in the home panel and no second implementation.

The backend, not UI state, is the authority for policy and consent. Changing target, policy, artifact or relevant topology discards the previous plan and confirmation; reopening an incomplete transaction displays its previously confirmed durable policy. An explicit new plan and renewed authorization are needed to change it, and no path may promise preservation after the old Data filesystem was already formatted. A failed preserve precondition blocks that mode; never auto-uncheck the option or continue with erasure. Missing/malformed preservation policy is a backend error. All destructive confirmation and progress states are keyboard-accessible and localized, with real current data rather than hardcoded drive examples.

### 8.6 Networking and utilities

Recovery operates offline from the included external payload and supports online acquisition when booted internally. Its real NetworkManager/D-Bus services, client and Wi-Fi/ethernet controls do not depend on installed network profiles, passwords, certificates or Settings. Implement discovery, scan, selection, supported open/security types, password requests, wired connection, connection loss/reconnect, cancellation, explicit authentication error, status and relevant route/DNS/download availability. Distinguish association with an access point from validated Internet/acquisition availability. Use actual adapter/device results, never simulated Wi-Fi or a network state used to fake acquisition. Test an independent real/virtual access point when evaluating network installation. Legitimate network credentials are transient; do not leak into logs, images, release artifacts or installed machine unless an explicitly supported secure transfer is part of another authorized operation. Time/clock and TLS errors must be actionable; never disable endpoint certificate validation. Enterprise Wi-Fi, captive portals/proxies and unsupported adapters must report actual support limits rather than fabricate connections. External offline installation must be fully usable with no network adapter or account.

Disk Utility uses the shared storage inventory/operations and native presentation primitives. It provides actual disk/partition identification, capacity, supported read-only inspection and common legitimate operations within the role/authorization constraints. Destructive operations show actual scope and separate confirmation; do not expose unsupported foreign OS modifications as installer functionality or use Disk Utility to bypass source/encryption protections. No duplicate implementation of disk probing, mount policy or partition planning. Recovery Terminal uses the existing terminal widget/engine as appropriate, launches a restricted local shell under the intended noninteractive service identity and does not offer root/sudo-by-default. Do not expose arbitrary privileged shell execution via IPC or grant access to encrypted/other users' data simply because Recovery is open. Important privileged disk/install operations use the typed constrained service.

Show meaningful diagnostics (drive/volume health/availability where supported, system/runtime/release information, non-secret operation errors, connectivity). Do not implement Startup Repair, automatic OS repair, new rollback, unrelated export/diagnostics framework or every normal desktop utility. A genuine error detail/log surface can report actual context without secrets. Normal restart/shutdown use standard OS mechanisms with active job checks; never silently kill an irreversible transaction. On success, restart into intended installed system, not back into a permanent Recovery default or temporary session.

## 9. Canonical installation artifacts and release trust

### 9.1 Artifact roles and construction

One canonical installation transport is system.tar.zst: an authenticated archive of a conventional Debian root built from official Debian packages and intended signed Tilanux packages. The root is mutable after extraction. It is not a disk clone, OSTree commit/static delta, immutable deployment revision, UKI, raw partition image, encrypted root blob or backup of a working account. The independent compressed runtime recovery.squashfs is a different artifact. Do not conflate these roles or introduce another canonical installation transport.

Construct the root from reproducible actual package inputs using existing standard bootstrap/image tools (Debian debootstrap/mmdebstrap or verified existing equivalent appropriate to the repository). Record exact signed archive inputs and installed package versions/architectures, actual dpkg state, source attestations/provenance and the intended source commit. Include complete required installed-system native closure, keyring/repository configuration, standard kernel, required firmware, package dependencies, SetupAssistant, LoginWindow, deployment helper and ordinary system facilities. No normal user account, cloned machine-id, SSH host private keys, development token, host password, local network secret, cloned device identity, test account, build logs/cache, build-machine /home or runtime mounts. Exclude mounted /proc, /sys, /dev, /run and separate target roles from archive. All target-specific machine identity, mounts, boot/Recovery associations and first-time state are initialized by the installer from actual selected target.

Archive is POSIX-compatible tar with GNU tar metadata capability and Zstandard compression; choose a documented deterministic construction setting (initial system archive Zstandard level 15), tune with measured transfer/installation latency and size rather than another format. Preserve numeric owner/group, modes, symbolic/hard links, sparse content, extended attributes, POSIX ACLs and capabilities. Validate representation and extraction fixtures for these metadata types and path safety (absolute/traversal paths, symlink/hardlink escapes, device substitution, unexpected archive entries, file-to-directory changes). Use standard tools securely with a verified root directory, confined extraction and safe target handling rather than a custom archive parser. Extract only into System; Data, ESP and Recovery must not be mounted at paths through which the archive could overwrite them while extracting. Protect package database consistency; never copy an old dpkg status file over a new tree to simulate retained apps.

The external ISO contains: a trusted UEFI boot path, Recovery runtime plus matching kernel/initramfs, complete verified system.tar.zst and every required install/deploy .deb or other authenticated canonical package input that cannot already be in root, signed release manifest and artifact integrity/provenance evidence. The offline path must complete without any network fetch, including installation of Recovery image packages, required boot/trust artifacts and first-boot setup. Internal Recovery includes only its independent runtime; it acquires the same canonical signed installation artifact and necessary package/deployment closure online. No permanent system.tar.zst on internal Recovery. Duplication on external media of a bootable compressed runtime and the corresponding .deb transport is permissible only where required by normal offline package ownership; do not retain permanent duplicates on installed root.

### 9.2 Release and identity verification

Retain and adapt existing correct signed-release, package archive and public checksum/provenance verification. Use standard HTTPS, pinned trusted distribution endpoints/keyrings, authenticated signed release metadata and real digest checking; TLS transport is not sufficient proof of artifact authenticity. Avoid custom cryptography, new remote unauthenticated manifest protocols or arbitrary URLs from user/data. Current actual repository identity and keys are determined from verified existing distribution configuration, not invented. Installation release signing, APT archive trust and EFI binary signing are separate responsibilities; private signing keys are never included in an ISO, client/runtime directory, log or package payload.

One strict versioned manifest is signed with the existing Tilanux artifact signing trust infrastructure using a detached signature and standard GPG verification through trusted scoped keyrings. Verify original signed bytes before using embedded references. Define bounded size/parse/depth, strict required fields, valid lengths/types/identities, duplicate and malformed field rejection, supported schema and architecture/base, safe relative artifact identifiers, approved origin and checked arithmetic. Never trust an untrusted manifest to supply its own trusted key. Preserve approved key rotation using authenticated updates. The precise existing equivalent field names may be retained where their meaning matches this contract.

| Required manifest data | Contract |
| --- | --- |
| schema_version | Known supported manifest format |
| release_id, architecture, debian_base | Intended unique artifact release, amd64, Debian Trixie compatibility |
| System artifact | Relative canonical system.tar.zst identifier, compressed bytes, expanded/working capacity data and SHA-256 |
| Installed package inventory/provenance | Exact package name/version/architecture list, source commit and authenticated referenced provenance with digest/bytes |
| Recovery closure | Compatible independently versioned Recovery package identity, runtime and boot artifact hashes/bytes, matching kernel release, relevant offline package closure and verified identity |
| Compatibility | Supported layout/runtime/manifest compatibility and actual matching package ABI requirements; no root generation or non-required equality of main/Recovery kernels |

Artifact names may include version/architecture, but there remains one canonical system format and one Recovery format. Verify signed release identity first, then every required file size/hash/identity, including package archive trust and the intended release. Reject stale or unintended signed publication substitution, malformed metadata, wrong architecture, wrong release/base/schema, missing file, incomplete download, signature/digest mismatch and noncanonical references. Do not claim that a valid signature on a prior artifact proves requested new publication. External offline media uses its exact included signed release. Online Recovery resolves the actual current compatible published release through the approved authenticated channel, not a random changing repository closure while destroying the old root. Preserve explicit errors for stale endpoint/cache and unsupported version; no silent downgrade or insecure fallback.

Installation payload is completely acquired/validated before modifying existing System or Data (only positively verified empty target preparation as in Section 10.2 is exempt). Protect already verified artifacts against concurrent modification by pinned fd/namespace/mount and revalidate at point of use. Downloads are bounded by signed expected sizes and validated storage capacity: no unbounded multi-GiB /run/tmpfs download. Resume/retry only with coherent identity and complete final re-verification. Network absence, disk full, interrupted transfer, TLS/time error, invalid signature or digest fail the operation safely before destructive boundary. Release verification is distinct from full early-boot verified runtime; the boot trust boundaries are detailed in Section 11.

## 10. One installation and reinstallation transaction

### 10.1 Authoritative orchestration and state

The Recovery installation engine is the sole owner of planning and transaction progression. Reuse proven code for typed disk inspection, plan validation, job/progress/cancel, filesystem/mount lifetime, signed artifact acquisition and failure handling from the prior implementation. Remove old immutable deployment state and standalone Installer identity rather than a second backend. The client API uses typed inspect/plan/acquire/commit/cancel/status operations and scoped disk operations through the appropriately named existing/refactored D-Bus service; exact existing private method names may be retained when they have the required semantics. For a plan, the backend creates a unique operation identity and a snapshot of expected source, target drive/roles, UUIDs/extents/mount state, selected operation, explicit reinstall policy, release/artifact identity, required source/staging and affected writes. Confirmation binds to this exact backend plan and actual peer/operation state, not a generic public shell or boolean that can authorize arbitrary later device paths.

For supported reinstallation the policy is a required enum equivalent to PreserveUserData or CleanInstallation, not inferred from a missing optional boolean. Fresh install has its own typed operation, no implicit existing Data wipe. Backend independently checks requested allowed operation and real storage/source state, holds relevant exclusive job/target lease and rejects concurrent modifications. Stale device topology, unexpected mount, source replacement, changed policy or planned artifact, incompatible metadata or privileges invalidate the plan and require safe read-only planning again. No arbitrary external paths or command text through privileged service. Use shared validated inventory and process execution interfaces with separated arguments, never unsafe shell construction.

The transaction states and write authority are:

| State | Required invariants and transition |
| --- | --- |
| Inspect / plan | Read-only inventory, target association and supported operation; no formatting or GPT changes |
| Artifact selection and staging authorization | Present source and capacity, use only authorized protected maintenance staging or protected source media; no System/Data destruction |
| Acquire / verify | Complete authenticated payload/dependencies; check capacity, account/data prerequisites, digest and architecture; safe cancel/retry |
| Await final confirmation | Show precise role changes and preservation limitations; require independent destructive confirmation for CleanInstallation; revalidate actual plan, source and readiness |
| Prepare storage | Final confirmation, pinned target/source and complete verified artifacts; durable transaction marker before first irreversible existing-install modification; fresh blank-target preparation follows Section 10.2 and creates Recovery journal as soon as possible |
| Deploy System | Format permitted System, validate target, extract verified canonical root and actual package ownership; never extract through mounted Data/ESP |
| Clean Data only when authorized | Preserve mode has no format state; clean mode reaches Data erase only after consumption/transfer of every still-required artifact and unmount/revalidation |
| Configure | Correct standard mount identities, machine/account/setup state, dpkg configuration, native services and boot artifacts |
| Deploy/reconcile Recovery and EFI | Verified expected Recovery package closure, active source protected, dedicated ESP; coherent boot artifacts/entries and validated identities |
| Verify / complete | Actual required system/role/identity/package/Recovery/boot configuration validated; complete only after durability; remove owned staging, release lease and allow restart |

A small journal on the validated independent Recovery filesystem records transaction identity, committed policy, affected roles, expected pre/post-format identity, artifact and verified stage results. For fresh install journal creation follows explicitly authorized creation of Recovery role; external source media remains untouched. Use atomic file writes, fsync of relevant files/directories and stage-specific validation. Do not add deployment generations, rollback state, system-transaction daemon or second persistent package DB. Data association changes from clean/format operations must be represented as expected new identities, not treated as evidence to skip user consent. If a power interruption occurs between modifying a filesystem and finalizing its identity, recover by validated journal, actual device/old-or-expected-new state and explicit safe retry; no destructive action if ambiguity remains.

Log actual progress, stage, bytes/counts where measurable, elapsed state and real error code. No fabricated success or progress. Use cancellable nonblocking operations for long I/O. Before first irreversible modification, cancel without any personal/system-data loss; only bounded protected staging may be removed. During critical writes, cancellation obeys safe stage boundaries; clearly report incomplete or irreversible state if terminated. Prevent restart/shutdown that would silently kill a critical job; not a promise that OS can prevent sudden power loss. Failure cannot be masked by arbitrary retries, reformat or restoring unrelated partitions. A broken System after destructive replacement may be unusable; independent Recovery remains available. Explicitly distinguish an interrupted install from a verified complete install.

### 10.2 Fresh installation

When a user explicitly selects supported blank/unallocated storage:
1. Recovery starts independently from a supported source; inventory and positively establish target eligibility.
2. Resolve and authenticate the intended canonical release, exact root and Recovery deployment closure. Verify active external source independence. For an online install to positively confirmed empty storage only, explicit authorized partition preparation/staging may be needed before full acquisition because no existing target data is at risk; never perform it on an unknown/nonempty target. No unnecessary online download if the intended full verified offline payload is available.
3. Compute four-role aligned GPT extents, sizes and mount/identity plan including dedicated Tilanux ESP. Show intended changes, preserve all foreign entries and source; confirm actual plan then revalidate before creation. Create GPT if necessary only for positively verified blank disk. Format actual required roles and verify filesystem identities.
4. Extract canonical root using verified source and metadata-preserving safe extraction into System alone. Configure fstab for exact System/Data/ESP roles; Recovery is mounted only according to its controlled management policy. Establish actual dpkg state, native system services and trusted repositories, unique machine identity and intended setup-required state. Do not create temporary live account or pre-create ordinary user in Recovery.
5. Provision independent Recovery using the same package/deployment helper as ordinary APT maintenance. Create/update coherent required normal and Recovery boot artifacts and Type 1 entries solely on Tilanux ESP; establish intended Tilanux firmware boot entry without modifying unrelated boot entries. Verify genuine trusted path and expected mount/volume association.
6. Persist versioned association and complete state only after validating root/package/config/mounts, setup, intended normal kernel/module/initramfs, independent Recovery and boot files. Remove only owned staging, unmount owned resources and restart normally.
7. Installed SetupAssistant performs actual first-start setup and handoff to normal LoginWindow. The installation engine does not count setup as an already created account.

### 10.3 Data-preserving reinstallation

Default checked mode:
1. Positively resolve supported existing Tilanux association and System/Data/Recovery/dedicated ESP roles without requiring the old System to boot. Check Data identity/filesystem, ownership/access and safe mount; validate encrypted support/unlock legitimately if applicable. Inspect readable old root only for explicitly allowed account/settings/software inventory; absence of original root does not invalidate otherwise safely identified Data.
2. Acquire complete intended compatible authenticated system archive and Recovery/package closure. For local online acquisition use protected bounded staging on Data according to Section 5; keep that source throughout System replacement. Verify capacity and complete signed artifact identity before destructive work. Capture validated permitted identity/auth records only with safe protection; display actual preservation and software limitations.
3. Display exact plan and explicit confirmation. No Data format, personal-file rewrite, foreign partition or arbitrary recursive ownership operation. Revalidate target/source/staging, consent, free space and data/account state immediately before changes.
4. Replace only System with canonical authenticated root, preserving the independent Data filesystem and verified source. Reassociate Data and actual /home mount, restore supported authorized local account identity and selected settings without wholesale old /etc, /var or dpkg state. If original identity unavailable, retain data/numeric ownership and mark explicit installed setup identity-reconciliation state; no unauthorized guesses/access.
5. Reconcile only compatible explicitly requested additional system-wide software/driver packages via genuine APT from authorized repos where available. Report missing/incompatible/offline unavailable packages truthfully. No forced old kernel, replay of arbitrary unknown repository/secrets or false dpkg entries. User-local content remains preserved. New machine state must not duplicate an unrelated device.
6. Preserve validated setup-completed association only if actual supported identity is established; otherwise legitimate reconciliation. Provision/reconcile matching Recovery package and required dedicated ESP boot artifacts using common helper; protect active image/source and foreign partitions. Validate actual preserved files/owners, root/package state, association, normal credentials where applicable, required setup state, independent Recovery and boot configuration; cleanup owned staging/sensitive records and restart.
7. Failure before destructive boundary cannot delete System or Data; failure after System modification still never formats Data or destroys personal files under preserving policy. Safe retry retains explicit policy, verifies actual roles/artifacts and reports incomplete status. No automatic clean fallback.

### 10.4 Clean reinstall (Preserve user data unchecked)

The clean path is a policy of the same transaction, not a different engine/ISO. The selected operation must explicitly identify the same supported Tilanux System and Data, Recovery and dedicated ESP association. A clean plan is allowed even when root identity records are unreadable if the actual roles are independently and safely identified; absence of proof of ownership or unsupported encryption/layout blocks it. No arbitrary erase of a guessed partition.

1. Prepare complete verified system payload and necessary Recovery/package inputs before the first irreversible System/Data action. Use protected external read-only source for offline or safe protected bounded online staging. Present the separate Erase and Install confirmation of the exact System and Data effect, foreign partition noninterference and the fresh SetupAssistant result. Validate target/source/consent/capacity again.
2. Keep active Recovery runtime/backing image and dedicated ESP protected. External artifacts remain on the verified external source. For online clean reinstall, when staging on the existing Data maintenance directory, plan the dependency ordering explicitly. Replace System first and extract/validate new root while old Data and its staging remain intact. Transfer all still-required authenticated artifacts into the protected temporary staging directory of the newly installed System filesystem; verify complete bytes/digests/identity, correct mount, capacity and fsync before releasing original source. Do not stage anything in the future Data erase scope once it is the sole required source. Preflight measured extraction plus transfer capacity; if insufficient or unsafe, refuse before either role is erased and advise booting external Recovery ISO. If a new failure appears after System replacement, report incomplete state and do not proceed to Data format.
3. Unmount the exact affected Data filesystem safely, confirm pinned identity, recorded authorized clean policy, staging/source independence and actual readiness before formatting. Reformat only the identified System and Data filesystems, reuse validated GPT partitions and Tilanux ESP/Recovery. Do not reformat ESP or Recovery merely because preservation is unchecked. Retain current usable image and source; do not touch any foreign volume or NVRAM entry.
4. New System includes only canonical package state; do not capture or replay old accounts, credentials, user-local applications, preferences, software or driver inventory, system configuration or old first-boot markers. Generate a new installation UUID, normal unique host state and distinct formatted filesystem UUIDs, configure fstab and mount new empty Data, recreate protected maintenance directory, publish coherent new association. Root remains locked and setup-required until actual new account is created.
5. Install/reconcile the compatible Recovery package and normal/Recovery Type 1 boot artifacts using the common helper; verify actual root/dpkg, new Data filesystem and absence of old visible user/account/software state, correct association and setup-required state, foreign partition integrity and independent Recovery. Cleanup temporary files; durable success only after validation. Restart into installed SetupAssistant for fresh configuration and normal login.
6. Journal persists independent of replaced roles. Interrupted operations show exact actual boundary, retain independent Recovery and require appropriate explicit validated retry; never switch silently between clean and preserving policy or claim data can be recovered after formatting. Standard formatting deletes prior visible filesystem state but is not a certified secure-sanitization process.

### 10.5 Failure handling requirements

| Condition | Required result |
| --- | --- |
| Unknown disk, duplicate IDs, unsupported layout, topology/hotplug change, foreign ESP | Refuse before writes; no guessing; request explicit supported target |
| Data cannot be validated/preserved or legitimately unlocked | Preserve mode blocked; do not uncheck checkbox or silently select clean |
| Insufficient storage/staging/ESP capacity | Report measured required additional space or external offline path; no personal-file deletion or foreign resize |
| Download incomplete, bad TLS/time/signature/hash, stale artifact | No destructive commit; actionable retry/cancel, keep previous root/Data |
| Cancellation before destructive commit | No System/Data erasure; clean only owned staging |
| Fault after System replacement, before clean Data format | Report incomplete; keep Data unformatted until safe verified transfer/source and revalidated intent |
| Fault after clean Data format | Truthfully report irreversible Data change; independent Recovery retry, no rollback/false preservation |
| Corrupt/missing root with valid Data association | Independent Recovery can safely preserve/reinstall; account identity limitations explicit |
| Missing dedicated ESP/mount or wrong selected Recovery | No write to underlying System path or foreign mount; report explicit failure |
| Concurrent jobs, invalid caller, malformed plan/policy | Reject without privileged side effects |
| Shutdown during critical operation | Inhibit/request actual allowed safe stop; retain durable incomplete detection for sudden power loss |

Do not hide false success behind visual progress, suppress operational diagnostics, add generic Startup Repair or restore a previous immutable OS generation. Idempotent retries are scoped to verified incomplete installation/deployment stages, not a general repair system.

## 11. UEFI boot, independent EFI, dual boot and branding

### 11.1 Boot architecture and artifact ownership

Tilanux supports 64-bit UEFI and GPT only. The dedicated Tilanux FAT32 ESP is the sole installed normal boot-artifact storage. Use systemd-boot with Boot Loader Specification Type 1 entries and separate signed stock Debian kernel and corresponding initramfs artifacts. Do not use GRUB, BIOS/ISOLINUX, a legacy boot compatibility shim in the product sense, UKI/ukify, cloned immutable root, dynamic generation selection or alternate installed production loaders. EFI shim for Secure Boot trust is different from a legacy boot shim and is permitted as specified here. Retain normal Linux kernel/initramfs installation, generation/update and standard systemd boot integration.

```text
Tilanux EFI System Partition (FAT32)
  EFI/
    <Tilanux-owned loader/trust directory>/
      <standard selected shim and signed patched loader>
    BOOT/
      <Tilanux fallback only when legitimately owned and required>
  loader/
    loader.conf
    entries/
      tilanux-<installed kernel version>.conf
      tilanux-recovery.conf
      <bounded preliminary/prior Recovery entry when needed for safe update>
  <normal boot artifact directories>/
    <kernel + matching initramfs pairs>
  <Recovery boot artifact directories>/
    <Recovery kernel + initramfs pairs, identified by image version>
```

The approved standard paths and actual Debian integration determine exact private artifact path names. The main kernel and Recovery kernel may be different versions, with matching respective modules and stable role identifiers. Recovery Boot Loader Specification entry references its independent root-selection initramfs and expected runtime identity, never normal root's /etc or boot configuration. Standard normal entry references normal System identity and normal initramfs. Use actual validated root/partition identities, quiet normal boot and supported diagnostic visibility; no ostree command line, UKI-provided embedded splash, generation counters or hidden old deployment selector.

Standard upstream bootctl/kernel-install and normal Debian initramfs hook mechanics are used where compatible. Explicitly configure actual ESP mount/entry token/layout, never rely on an automatically selected first ESP. The one downstream loader deployment owner and normal kernel/initramfs hooks coordinate standard file ownership. The normal installed closure uses the Debian boot tooling (systemd-boot-tools and other actual required platform dependencies) without allowing the stock autoconfiguration package, stock update service or automatic stock-EFI-binary selection to own the Tilanux loader path. The signed patched binary is installed by its own native package at a distinct package-owned source path; its narrowly scoped deployment hook installs only the verified selected file on the associated Tilanux ESP, along with approved trust-chain files. Standard kernel-install/bootctl entry and artifact management remains authoritative for kernel entries; only loader-binary deployment is owned by the Tilanux boot package. Do not call an unqualified bootctl install/update routine that would substitute the stock binary. Resolve Debian's exact package dependencies, maintainer scripts, automatic update unit and ESP selection behavior against the actual versions, enforce appropriate narrow package transition/conflict rules only where needed, and prove a normal systemd/boot-tools upgrade cannot overwrite the patched loader or write to a foreign ESP. No lock on the whole systemd suite. Required normal kernel package installs, updates and removals publish coherent matching files and entries, retain one previously usable compatible kernel when normal package policy allows, and never remove the current or needed independent Recovery kernel. Publish entries only once referenced files exist, sync staged changes and report failure if ESP unavailable/full/wrong. FAT lacks ext4 journaling; use careful write/sync/rename/ordering and test actual abrupt interruption. Do not claim directory rename provides cross-filesystem atomicity.

Preserve the Tilanux firmware boot entry with actual device path to its own ESP and intended loader/trust path. Initial installation registers the required Tilanux Boot#### and supported fallback entry only on its own ESP. Other firmware entries and foreign fallback paths are not overwritten. Boot priority changes must be intentional and communicated in the install plan, not arbitrary overwrites. Firmware's independent boot chooser can always be used for recognized independently registered boot options subject to actual hardware behavior. If EFI NVRAM is read-only/full or firmware registration fails, report the blocker and actual supported fallback without falsely asserting independent Windows/Tilanux boot.

### 11.2 Boot menu and Recovery entry

Normal boot defaults to the current intended installed Tilanux entry and hidden menu (standard systemd-boot behavior/configuration, no arbitrary fixed delays). Holding Space during the actual supported startup window reveals the menu. Menu identifies Tilanux, Recovery, bounded retained usable normal kernel(s) when needed and valid independently registered other OS options, plus standard firmware setup where supported. No new graphical chooser, copied OpenCore theme, proprietary startup UI or unnecessary menu shown on every boot. Keyboard and timeout behavior should be verified with actual version/firmware; a normal failure can retain diagnostic access rather than hiding errors.

Ordinary System Settings provides a real Restart into Recovery action using standard bootctl set-oneshot or exact supported Boot Loader Interface behavior. Verify actual local Recovery entry/role/media before setting one-shot; report genuine errors. Coordinate ordinary authorized restart and unsaved work according to existing system behavior. One-shot boot must not change the normal persistent default, and after leaving Recovery the computer normally returns to intended normal OS. If installed system cannot boot, holding Space in Tilanux's loader or using firmware/removable independent Recovery remains the path. If Tilanux ESP or local Recovery is damaged, the single external Recovery ISO remains independent; do not implement Startup Repair or automatic OS rollback.

### 11.3 Independent dual boot and downstream scope

The Tilanux loader is narrowly downstreamed to provide controlled cross-ESP/firmware discovery convenience, analogous in function to other boot managers' ability to offer installed OS choices but not their proprietary or independent implementations. Obtain exact Debian-compatible upstream systemd sources and licensed existing facility/patch if suitable. Keep a small, reviewable source patch to the EFI systemd-boot executable only, with actual API/source compatibility and tests. Debian's systemd manager, libraries, services, logind, tools and other unaffected packages remain upstream. Do not fork or maintain the entire systemd suite, install a competing custom bootloader, add unrelated features or force an arbitrary 100–200 line cap. That earlier estimate is not a reviewed implementation size. Seek upstreamable improvement and remove redundant downstream changes if supported upstream.

Repository ownership: Distribution/Boot/UEFI/systemd-boot/ contains upstream source provenance, version/patch integration, patch files, relevant build/package metadata, licensing and tests rather than a vendored complete systemd tree. Source release and applied-patch provenance must be exact and reviewable. Keep the binary distinct from untouched Debian-signed binary; a modified executable cannot reuse Debian's signature.

Required discovery and selection behavior:
- Native Tilanux entries remain local, authoritative and bootable even if discovery of another OS fails, stalls or finds unsupported metadata. Do not alter the normal timeout/default simply because several ESPs exist.
- Enumerate current firmware Boot####/BootOrder options through the existing standard EFI interfaces. Validate device paths, status, target architecture/type and recognizable boot option as appropriate. Broad read-only ESP/device discovery may identify known independent Microsoft Boot Manager or other supported registered OS entries; no arbitrary executable scanning, modification, recursive chainload or trusting an unknown label. Existing valid registered firmware entry is required for the offered firmware-mediated launch.
- Match independently discovered recognized boot options to actual registered firmware device/partition path. Deduplicate same loader/device option, reject malformed/missing/stale paths and self-recursive Tilanux entries, tolerate unreadable/removable devices and preserve ordinary loader behavior. Do not treat merely finding a Microsoft EFI filename as proof Windows will boot. For an unregistered or unverified ESP, report recognition accurately and direct users to firmware selection; no automatic foreign NVRAM entry creation or copy of its executable.
- Selecting a supported foreign registered entry uses standard firmware BootNext for that verified entry and resets/reboots into firmware to honor independent startup, not copying Windows boot files or in-process direct cross-ESP executable loading. Preserve default BootOrder and normal Tilanux selection; only the intended one-shot foreign selection is written. If BootNext cannot be set reliably, show error and allow ordinary firmware selector. No silent change of unrelated Boot#### or permanent redirect.
- Windows may always be selected from the PC's own firmware boot manager independently of Tilanux; deletion or failure of Tilanux ESP must not make Windows require it. Respect TPM/BitLocker and Secure Boot behavior; do not modify Windows security policy, suspend BitLocker or claim firmware-measurement transparency without actual verification.

The patch owns only required EFI discovery/selection behavior. Existing upstream support for EFI filesystem access, variable parsing, device paths, menu entries and reboot should be reused; bound every parsing and allocation, handle errors and free resources with upstream conventions. No side effects when discovery fails, no arbitrary disk or file write. Test single and multi-disk/multi-ESP UEFI, Windows fixture and actual Windows/firmware where available, duplicate/unreadable/stale/malformed entries, reset/BootNext behavior, missing devices, Secure Boot both intended configurations and clean reinstall/updates. A synthetic Microsoft path fixture proves isolation and discovery logic, not Windows boot.

### 11.4 Secure Boot trust contract and evidence boundary

The external ISO uses the official Debian-signed AMD64 UEFI bootstrap (standard Debian signed shim and stock signed systemd-boot as applicable to the actual verified package chain) and official signed Debian kernel. This preserves a single external media product and does not need custom downstream discovery to install/recover. Installed boot uses Debian's supported shim/MOK mechanism and a Tilanux-signed patched systemd-boot EFI executable, with the stock signed Debian kernel and separate initramfs. Verify exact Debian package pathways: Debian provides a signed systemd-boot EFI binary package, but existence of that package is not proof our media and patched enrollment path work. Preserve legitimate Debian certificate trust for kernel and relevant module linking; EFI Tilanux signing certificate is distinct from the APT archive/keyring and artifact signing keys. Private signing keys belong only in protected signing infrastructure with constrained access, never client/media.

When Secure Boot is enabled, required Tilanux certificate enrollment uses standard legitimate MOK enrollment with actual user physical confirmation via verified shim/MokManager path. Present the requirement before destructive install. If reboot necessary to enroll, maintain only minimal non-secret pending context, boot trusted external Recovery again, validate actual enrolled certificate/trust and current source/target/artifacts/plan before fresh confirmation. Enrollment is not unattended impersonation, silent key trust, automatic firmware security disablement or fabricated success. Do not overwrite firmware platform keys or foreign OS boot trust configuration. Secure Boot-disabled boot follows standard Type 1 path without unrelated enrollment; the OS must not programmatically change user firmware Secure Boot. Test accepted and rejected keys/binaries, firmware path, signed bootstrap, enrolled patched binary, signed stock kernel, applicable module signing/DKMS, ordinary kernel/bootloader and Recovery updates.

If Debian shim/MOK with this patched loader, stock kernel, actual firmware and Type 1 artifact layout cannot establish required trust, treat it as an engineering/verification blocker. Do not bypass validation, install unsigned bootloader as hidden fallback, misrepresent Debian signature, reintroduce UKI automatically, or use Windows ESP. The external stock bootstrap is intentional and not a second installed loader variant. A change to architecture/trust requires explicit maintainer resolution. No strong claim about comprehensive verified boot or disk confidentiality solely because bootloader and kernel are signed. Separate unbundled Type 1 initramfs/config and runtime root are not intrinsically covered by a single UKI signature. Authenticated acquisition, image hash verification at deploy, package signatures, firmware binary trust and full system measured/verified boot are distinct guarantees. TPM-sealed storage and signed unified kernel/root hardening are out of current scope.

### 11.5 Existing Tilanux boot identity

Retain the existing Tilanux Plymouth branding and logo. Remove redundant old embedded UKI splash/BMP and prior GRUB/legacy splash stages. The reported baseline symptom is oversized early logo followed by a black VT/underscore then a second branded splash. Diagnose actual firmware framebuffer, EFI display mode, EFI stub, kernel early KMS/framebuffer transition, VT cursor/quiet conditions, initramfs/Plymouth and graphical startup. Fix actual ownership and handoff; do not add an arbitrary sleep/delay, black-cover process, duplicate splash renderer or fake progress indicator. The intended visible normal flow is consistent original Tilanux branding, stable properly sized centered mark, appropriate native progress if meaningful, then orderly transition to SetupAssistant/LoginWindow or Recovery. Keep genuine failure diagnostics available.

Use standard Plymouth/theme package, supported quiet kernel/VT configuration, early graphics modules/firmware and normal initramfs-tools hooks. Preserve framebuffer where supported, avoid unnecessary mode switches and coordinate Plymouth quit/handoff with real graphical readiness. Normal kernel package update must regenerate correct initramfs and preserve current Tilanux theme; no custom kernel rebuild. Theme-only update must not replace Recovery runtime implicitly—its own image/kernel/initramfs includes appropriate branding release. Boot screens on actual firmware/GPU may contain firmware vendor logo or unavoidable blanking; report physical limitations rather than promise pixel-identical uninterrupted boot on all PCs. Verify both normal/Recovery boot with actual frames and logs before claiming visual result.

## 12. Standard APT, package architecture and independent Recovery maintenance

### 12.1 One package management authority

The installed system uses normal apt/dpkg and Debian-provided driver/kernel/base packages. Tilanux distributes its native components, theme, integration/deployment helpers, patched systemd-boot EFI binary and Recovery update packages through the authenticated Tilanux APT archive. Debian archive/security/updates and approved firmware sources remain available under standard Debian policy. Tilanux maintains packages it owns; no requirement to rebuild or manually pin each upstream Debian kernel, Mesa, firmware or base package. Upstream ABI/API changes affecting native packages are covered by compatibility builds, not a universal downstream fork.

Retain actual existing archive keys and signed-by-scoped deb822 source configuration; constrain keyring trust to intended archives. Maintain package names/ownership and dependencies, compatible versions, proper transitions with Depends, Breaks, Replaces, Conflicts/Provides only when justified by real file/ABI changes. Use normal source/artifact authentication, no trusted=yes, disabled validity checks, global third-party trust key, fabricated versioning or hard pin of all Debian. Native package protection is ordinary repository origin policy, unique package identity, trusted signing, deliberate package graph and tested upgrades. Do not impose custom global APT hook that prevents users from installing compatible software, drivers, security updates or administrator-intended repo changes; arbitrary privileged modification is outside a mutable system's integrity guarantee. Scope any necessary preferences to specific owned package collision concerns and actual verified APT selection, not blanket freezes.

Third-party system-wide applications and driver packages remain ordinary installed packages; user-local packages remain in their normal per-user locations. Flatpak remains standard where present, not part of a new custom package manager. Package files are not copied to arbitrary Data paths or moved outside normal dpkg ownership. Native optional System Settings package/update view uses the already correct package-management client/PackageKit if present and needed, but no new custom Update Assistant, custom update authority, generation rollback, system-image updater or redesign of existing application store. Ordinary APT CLI updates must work independently. Ensure real package locks, apt transaction error/reporting and standard kernel DKMS handling; do not launch concurrent dpkg from a graphical root process or use insecure manual package replacement.

### 12.2 Native package and build closure

Preserve the tested native package organization and actual public SDK/library boundaries where valid. Make package dependency separation explicit so Recovery uses only needed shared engine/framework/library and service/capability closures, not the full normal desktop metapackage. Normal installed system metapackage stays coherent with native components and standard platform packages. Meaningful package boundaries may include:

| Package responsibility | Expected ownership |
| --- | --- |
| tilanux-system / existing integration metapackage | Normal installed product closure, no old live/immutable/update backend; depends on appropriate native platform and normal packages |
| Existing framework/core packages | Authoritative shared Foundation/CoreGraphics/TilanuxUI, SystemServices and WindowServer engine as applicable; actual ABI and headers remain correctly scoped |
| Normal DesktopShell and LoginWindow packages | Normal native desktop composition and real session/PAM startup |
| Installed SetupAssistant | Installed first-start UI/service/actual integration, not Recovery runtime dependency |
| Recovery-specific executable/service/runtime packages | RecoveryShell/application/operation service and precisely required dependencies inside image; no standalone ordinary desktop Installer |
| tilanux-bootloader (or intentional existing equivalent) | Owns exact signed patched EFI binary release, explicit standard deployment configuration, upstream source/patch provenance |
| Existing Plymouth theme package | Logo/theme resources and normal initramfs hooks; no obsolete GRUB/UKI branding |
| tilanux-recovery-deploy | Shared validated Recovery image/boot-artifact deployment helper and role/identity contracts |
| tilanux-recovery | Small coordinator/metapackage selecting compatible versioned image; ordinary APT maintenance lifecycle |
| tilanux-recovery-image-<release-token> | Co-installable, immutable versioned packaged Recovery runtime and metadata for that release, with matching boot inputs; no root A/B |

These are intended responsibilities; existing appropriate packages can retain their names to preserve compatibility. Do not introduce needless individual packages for trivial source directories. Normal installed Tilanux may have no dedicated Recovery partition if upgraded from prior conventional desktop; ordinary tilanux-system update must not force a multi-GiB image unpack into root, repartition, overwrite EFI or fail because new layout roles are absent. New-install closure deliberately installs coordinator and versioned image when roles already validated; a previous supported installation may use external Recovery to adopt the new layout through explicit authorized installation. Do not pretend automatic migration exists for incompatible prior immutable or live experimental layouts. Test real supported released package transitions, same-version reinstall, policy and file ownership. Experimental unshipped alternatives need no permanent backward-compatibility scaffolding.

### 12.3 Versioned Recovery package format, ownership and mounted layout

Internal Recovery is updated independently by ordinary APT using a versioned image package and a small coordinator. Reuse platform package mechanisms rather than publish a separate system update service. Design for normal dpkg transaction semantics, including unpack, configuration, failed maintainer script, upgrade, remove, autoremove, interrupted dpkg and reinstallation. Do not teach dpkg that a blob is installed when it was only manually copied, or transplant another root's dpkg DB.

The installed system defines a dedicated management mount point (canonical /var/lib/tilanux-recovery with managed unit or equivalent standard explicit mount) for the verified ext4 Recovery volume. Only when mounted for deliberately authorized maintenance does the versioned image package unpack its owned immutable runtime, matching boot inputs and verified metadata into that volume under packages/<release-token>/; it never unpacks to underlying unmounted root directory. The common deployment helper creates a separate boot-resolved immutable path under images/<release-token>/ using a validated same-filesystem hard link to the verified package-owned SquashFS inode. Distinct package and runtime names protect the actual boot-resolved image from dpkg's ordinary package-file replacement/cleanup without storing a second full runtime. Verify inode identity, hashes, link creation semantics, owner/mode and durability; existing runtime paths must not be opened writable. Runtime directory contains deployment-managed validated metadata; package file list is real and distinct. If a repeat unpack replaces the package-owned inode, keep the active runtime inode/path pinned and unchanged, validate the new payload and reconcile only when safe. Never rewrite an active image or point the current entry at unverified content. Temporary package unpack/storage and any required previous inode must be included in measured capacity. If a compatible implementation cannot guarantee inode and path stability through dpkg semantics, stop and resolve that blocker rather than duplicate unbounded images or fake package ownership. Temporary apt cache is standard bounded package-manager state, not a second permanent Recovery runtime. Package file layout, maintainer scripts, mount timing/identity guards, dpkg file lists and derived ownership records must make these invariants true for install, reinstall, upgrade, error/cleanup and removal.

```text
Dedicated Recovery volume (ext4)
  packages/
    <release>/                         # exact files owned by versioned .deb
      recovery.squashfs
      manifest + matching boot inputs
  images/
    <active-release>/
      recovery.squashfs                 # same ext4 inode, deployment-owned link
      image-manifest.json
    <staged-or-previous-release>/      # bounded second version, not unlimited history
      ...
  metadata/
    installation-association.json
    active-readiness-and-transaction-state
Dedicated Tilanux ESP
  <versioned Recovery kernel/initramfs files + coherent Type 1 entries>
```

Runtime package owns exact named files under packages/<release-token>. The deployment helper owns only the verified runtime links and small metadata under images/<release-token>, matching generated boot copies on ESP and selected loader entries, with explicit association and generated-file ownership/integrity record. No permanent duplicate full-size image content for the same release; ordinary same-version dpkg unpack may temporarily allocate a replacement inode, so check actual free capacity and retire stale package inode only when safe. Runtime image, kernel ABI and initramfs identity must agree; do not reuse ordinary installed-system kernel artifact names or use /boot from the old target. The manager metadata is small and bounded. No permanent full-system payload or independent package database on Recovery. The installed root remains the genuine dpkg authority; Recovery's own boot does not read that database.

Co-installable versioned image package names allow prior usable Recovery retention during staged upgrade (not OS rollback). Coordinator version depends on a selected compatible image and the deployment helper. Distinct prior/active/staged image state is a bounded transactional representation, not permanent duplicate runtime releases. Plan and enforce package retention so ordinary APT autoremove/explicit removal cannot discard the active or last independently known usable Recovery while it is required. Guard before destructive dpkg removal/unpack, not just post-removal. Use standard Debian package mechanisms: keep active/needed predecessor explicitly managed and guard version removal through validated pre-removal checks; maintain exact package selection state rather than an opaque independent manager. Refuse unsafe direct removal with actionable message; once a replacement is verified bootable and no longer depends on predecessor, coordinate deliberate normal apt/dpkg retirement outside maintainer-script recursive dpkg invocation. No dpkg lock recursion. Co-install multiple releases only within measured two-image bound; a pending unverified replacement blocks further replacement that would require third image, rather than evict known-good or grow history. Initial installation via Recovery follows the same package/deployment ownership with validated target mount namespace and offline/online exact package closure.

Missing, wrong, unmounted, encrypted unsupported, readonly or insufficient-space Recovery/ESP target must fail before unpack or writes to underlying root; revalidate preinst and deploy, use controlled mount lifetime and same-target checks through unpack/configuration. Maintain real Debian script idempotency, noninteractive behavior and actual exit status. Path checks at one instant alone are not enough; mount and transaction lifecycle must prevent unmount/replacement during dpkg operation. Operations must recover safely from interruption or repeated invocation. If no supported dedicated layout exists, normal unrelated system package upgrade does not select image package or repartition; explicit image installation reports unsupported configuration.

### 12.4 Common deployment protocol and safe activation

One deploy implementation is invoked by initial installation, reinstallation and package lifecycle. It operates on explicit validated role association, image package/runtime/boot metadata and actual mounts. The common responsibility includes staging, integrity/capacity verification, boot artifact preparation, entry publication, activation state, readiness, bounded retention and removal. Use ordinary archive trust in APT, independently validate versioned image artifact integrity and ABI when deploying, and never trust package filename alone. No second implementation in Recovery or shell maintainer scripts.

Normal update sequence:
1. APT resolves authenticated intended coordinator/image version with genuine dependencies. Before unpack/configure verify the expected Recovery volume, associated dedicated ESP, active/known-good runtime and package state, capacity for exact new plus retained artifacts, no concurrent deploy, and valid mount ownership. Never create another partition or write under an absent mount. Preserve prior bootability.
2. Unpack the co-installable new package into its separate package-owned version directory under validated Recovery mount. Verify real image digest, manifest/schema, matching stock kernel and initramfs, exact release identity and required payload package ownership. Establish the immutable boot-resolved hard link and deployment record without modifying the active image. Record prepared state only after actual durability. Reject partial/corrupt or incompatible artifacts.
3. Stage exact matching boot artifacts under distinct versioned Tilanux ESP-owned paths, verify bytes and reference identities. Publish a dedicated candidate Type 1 entry only after complete valid writes. Sync actual files/directories and record a durable stage. Never overwrite current usable image or its entry's referenced files before replacement readiness; preserve independently usable prior Recovery path and external fallback.
4. Activate the new Recovery as intended next/default Recovery version only after artifact checks and coherent entry publication, while retaining a boot-selectable prior verified Recovery. Normal installed default remains unchanged. Label candidate/previous state accurately and keep ordinary menu concise. The first actual Recovery boot records readiness only after required runtime/identity, services, graphical/utility initialization and successful matching version checks; boot-ready evidence is not fabricated by package unpacking. Do not automatically reboot or force users to test Recovery at every ordinary APT upgrade.
5. On next legitimate installed maintenance, validate the actual readiness record, matching source/runtime identity and active entry before making replacement the sole retained Recovery. Retire previous version through normal package removal/file/entry cleanup only once it is no longer mounted/running/referenced and replacement readiness is established. If readiness fails or no boot occurs yet, preserve prior usable entry; fail/diagnose subsequent conflicting maintenance rather than remove the last usable Recovery. This is bounded Recovery image replacement safety, not a user-facing system rollback feature.
6. Any interruption, missing file, invalid package, failed ESP write, failed runtime boot or removal attempt leaves truthful incomplete/failed state and previously usable Recovery where feasible. Idempotent replay validates actual package/mount/entry state, finishes only safe missing stage or reports blocker. Do not mark configured success when deployment failed; dpkg retry must operate on actual state. Remove only proven owned obsolete artifacts, never normal kernels, unrelated ESP files or active image backing file.

Internal Recovery image version independence means a normal Debian kernel/driver update does not replace it automatically. The package pipeline builds newly compatible image releases from exact authorized stock kernel/drivers/frameworks and publishes through APT; users install them in the ordinary package lifecycle. No mandatory reboot into Recovery to update normal kernel, no per-PC custom kernel build, and no standalone update agent. Reinstall while retaining/replacing Recovery must reconcile actual versioned package ownership even after replacing old dpkg root, using the verified closure and common helper. If the new root no longer records the old package, the old independently verified boot-resolved runtime link and matching boot artifacts remain a protected, explicitly recorded prior-runtime retention exception until the candidate actual boot-readiness gate. This is ownership by the deploy helper, not a claim of old dpkg installation. The new target package closure installs the intended version using its actual package-owned paths; same-version reinstatement cannot mutate the active runtime inode or break its boot path. If necessary, verify existing exact bytes and leave the current runtime link while the new genuine package is unpacked to its own path; reconcile link identity safely after leaving Recovery. Keep a bounded actual prior-release manifest/ownership record and never transplant the old dpkg DB. After safe readiness and absence of active references, use normal dpkg removal for any actually installed prior package, and the helper's recorded ownership to clean only verified residual prior files no longer package-owned after root replacement. Unowned/unverified files are not automatically erased. No artificial success by claiming a prior runtime is package-owned in new root if it is not represented in actual installed package metadata.

## 13. Distribution and build infrastructure

### 13.1 Canonical deliverables and construction boundaries

The product build yields exactly one user-facing bootable standalone AMD64 Tilanux Recovery ISO, not a live ISO, trial edition, separate offline/online image or normal desktop image. The canonical installable compressed system artifact is separately available through the authenticated online release channel for internal Recovery. Internal Recovery runtime is independently versioned package content. Construction and delivery outputs:

| Output | Semantics |
| --- | --- |
| Tilanux Recovery.iso | Trusted UEFI boot bootstrap, independently constructed Recovery kernel/initramfs/runtime, full authenticated offline system and required package/deployment closure |
| system.tar.zst | Canonical authenticated installed mutable root, no target identity or user state |
| recovery.squashfs | Independent versioned read-only runtime, Zstandard |
| Recovery versioned .deb closure and matched boot inputs | APT maintenance/initial installation of independent runtime and coherent boot artifacts |
| Other native .deb source/binary packages | Standard Debian/Tilanux installation/upgrade, actual dependency and file ownership |
| Signed release manifest and package index/manifest | Exact compatible artifact and intended package/release identities with integrity verification |
| Checksums + provenance | Actual digest/bytes of final artifacts and exact source commit/package/toolchain/signing-input evidence |

Use existing build infrastructure, validated standard Debian bootstrap, debhelper/sbuild or existing proven package tooling, mksquashfs, tar/zstd, initramfs-tools, UEFI image/ISO construction tools (xorriso/standard El Torito EFI image or actual established equivalent), and existing signature/checksum facilities. No live-build desktop session, fake login or writable live medium. The external ISO boots via standards-compliant x86-64 UEFI removable/optical and USB-written media path, with required suitable FAT EFI boot image and appropriate read-only source identity. Actual UEFI hybrid/media behavior must be tested, not assumed from successful ISO construction. Do not write to boot medium or require network for offline path.

Build inputs, package versions, source commits and upstream archive verification are captured. Construction must avoid host contamination, uncontrolled scripts, untracked binary downloads and secret copies. Exact bit-for-bit reproducibility is measured and reported where supported; do not claim it without independent verification. Build processes use consistent filesystem ownership and documented compression/tool settings; compare resulting artifacts to signed manifest. Artifact signing only after verified construction and correct intended commit. Include exact bytes/SHA-256 and installed package manifest. No unvalidated public release/promotion.

### 13.2 On-demand integration and verification before automation

Throughout reconstruction use explicitly authorized GitHub Actions builds/verification for affected native components, Debian source/binary packaging, disposable UEFI/QEMU integration and media generation where required by current integration boundary. Existing successful component, package archive, public APT deployment, installed SDK and native desktop evidence remains baseline, not proof of new architecture. Preserve real independent tests and appropriate developer tooling; do not spend effort on speculative generic infrastructure or a second production build system. Do not call a compile-only or ephemeral desktop launch end-to-end verification. Use meaningful integration assertions and actual framebuffer/log/partition/package evidence. No local production OS build requirement. Temporary disposable test fixtures may use upstream stock Type 1 boot during early verification until the installed patched boot trust integration is completed; fixtures are not a second product or deliverable.

Each integration state identifies exact code commit, environment/dependency versions, required build results and actual evidence. Skipped tests, hardware coverage and external blockers are explicitly recorded. Reproducing an old baseline result does not make new changes verified. Actual final integrated product must be tested after the intended architecture is assembled. Public repository publication, merging into main or public OS release requires explicit maintainership authorization; no early production publication merely to prove build.

### 13.3 Automated upstream/native package delivery is the final work

Automation begins only when source architecture, standard installed root, native Recovery, both installation/reinstallation policies, SetupAssistant, boot/EFI/trust, APT/Recovery update and cleanup are established and verified. Normal earlier build scripts and manually dispatched CI are allowed to prove engineering, not implement speculative automatic rebuilds first. The final pipeline is an integrated extension of proven package/build/publish code:

- Track actual upstream Debian change inputs relevant to native compatibility and Recovery construction, and exact systemd upstream/Debian source version for the narrow EFI patch. Debian's official stock kernel/base/driver packages need not be rebuilt by Tilanux. Use signed upstream repositories and verified source tarballs/packages, maintain source/patch provenance and compatible inputs. Automated detection does not equal automatic blind merge or arbitrary update.
- Determine affected native source packages from actual dependency/build input changes, rebuild in clean Debian Trixie environments and compatible versioning; keep a controlled complete consistent set when shared ABI changes require coordination. Track fingerprints, source revision, package versions/architectures, package dependencies, reverse dependencies and real file ownership. No automatic pinning of unrelated upstream packages.
- Reapply the narrow systemd-boot patch against exact reviewed upstream source; reject conflict, semantic change, failing tests, signing/trust failure or incompatible ABI. Build and sign only the intended EFI executable/package with protected key, retaining standard systemd suite. No silent patch strip or substitution of unsigned/stock installed binary.
- Rebuild Recovery runtime image packages when affected kernel/firmware/graphics/network/native closure changes, from approved upstream packages. Verify image size, kernel ABI, dependency closure, boot/service functionality, offline/online installation compatibility and APT replacement. Keep versioned immutable release outputs; no pretend dynamic updates inside read-only runtime.
- Verify package transitions and independent installed SDK client, normal clean install and upgrade without unexpected held/removal packages, kernel/initramfs/driver and Recovery maintenance, complete native/reinstall lifecycle as appropriate to affected release. Never publish failed or unverified outputs. Maintain proper dependency-index coherence before publication.
- Construct intended signed APT archive, exact release manifest, canonical system and Recovery media artifacts and checksums/provenance. Publish one consistent authenticated snapshot, using atomic/safe staging so old valid signed responses are not mistaken for newly published intended revision. Independently fetch exact public intended release, package/source indices and manifest; verify identity, signatures, file hashes/bytes and actual package install against served archive. Reject stale but valid previous release until intended publication is observed or timeout is reported. Do not declare publicly available new release based on old cache.
- Store secrets in appropriate protected CI/key-management facilities, minimal permissions and intentional release authorization. Do not run signing/publishing with untrusted pull-request code. No public OS release creation or merge without explicit maintainer approval. Keep necessary authentic sources/licenses/source offers and transparent provenance. Do not use pipeline as a reason to reintroduce custom native updater, image rollback or downstream Linux fork.

The pipeline should be as simple as proven responsibilities allow: one authoritative package construction graph, native archive signing/publication and image assembly consuming the authenticated verified closure. Do not create unnecessary new language/toolchain, release orchestration framework, external server or duplicated packaging repositories solely to automate it. Establish exact supported automated triggers and versioning policy using current repository mechanics and actual evidence; changes that require human source review remain gated.

## 14. Security, native engineering quality and licensing

### 14.1 Security model and operational trust

A mutable ordinary Debian root is intentionally not defended against its legitimate root administrator. Required protection is against unintended destructive actions, confused deputy/unauthorized processes, untrusted artifacts, malformed metadata/archive/device paths, accidental cross-environment dependencies, unauthorized access to protected data, package trust misconfiguration and incomplete lifecycle operations. Hardware-specific Secure Boot and encryption guarantees are accurately bounded in Sections 5 and 11.

Every elevated service has explicit authority, controlled peers and narrow typed requests; validate paths, operation parameters, storage topology, consent and stage independently. No generic root command execution, shell string from UI, insecure arbitrary request URI, credential logging, hidden grant of installed permissions, normal PAM bypass or root graphical desktop. Validate source role before mounting; read-only inspection by default. Never trust a volume label, filesystem UUID alone, metadata from an untrusted mounted volume, or UI status alone to establish authorization. Protect against path traversal, symlink/hardlink/archive escapes, races, mount/device substitution, integer overflow, malformed sizes and resource exhaustion; bound memory, external decompression, parse sizes, network transfer and file I/O based on validated expected metadata.

Use actual standard filesystem permissions, group/polkit/systemd service restrictions, legitimate PAM/seat use and normal Linux process/device policy; do not invent an authentication subsystem. Provide consistent security error handling without leaking password/hash, private keys, sensitive paths beyond legitimate diagnostic need or unexpected privilege. All secrets are transient or stored with normal intended system protection; no plaintext records in association, artifacts, setup state, logs or Git. Preserve ordinary system authentication security and existing normal user permissions. Data-preserving reinstallation cannot promise restoration or access to lost credentials; clean reinstall explicitly destroys previous visible personal state without claim of forensic erasure. Real destructive operations always need actual explicit authorized target and correct scope even without Recovery account login.

Bootable Recovery independent of System must not become a mechanism that erases foreign partitions or automates unauthorized unlocking. In this phase no new encrypted installation mechanism, TPM security system, full verified root, public remote Recovery administration, general Startup Repair or OS rollback. Do not add intrusive runtime controls or broad privileges as substitutes for correct dependency and operation design.

### 14.2 C++ and general native code requirements

Follow repository's established C++ language standard, CMake/toolchain and tested native framework contracts. Use idiomatic modern C++ with meaningful ownership and lifetime (RAII, scoped handles, clear move/copy semantics, standard types/containers, correctness around non-owning views). Explicit ownership for file descriptors, mounts, device handles/locks, GPU objects, event/callback and service lifetime; no leaked unmanaged allocation, manual cleanup repeated across exception/error branches, unsafe detached work or use-after-free across rendering/async teardown. Favor value semantics and small cohesive types; use smart pointers only for actual ownership requirements. Existing APIs and style remain consistent; adopt C++ standard changes only if required and verified.

- Model operations/state as typed invariants and validated inputs; explicit error/result semantics, no ambiguous booleans/default paths for destructive modes, stringly encoded arbitrary shell commands or broad catch-all hiding errors.
- Check arithmetic, sizes, indexes, ranges, parse inputs and conversions; use standard facilities and checked arithmetic for disk geometry and archive/resource sizes. Do not use undefined behavior, broad casts or unchecked pointers to get tests passing.
- Long disk/network/verification/compression operations do not block the render/input thread. Scope threads/tasks/cancellation, deliver state/progress to proper UI context, avoid data races and lifetime leaks, coordinate concurrency and cleanup. Do not add arbitrary sleeps/poll loops to mask race or focus flicker; use actual event/condition and transaction boundaries.
- Stable component behavior, true dependency direction and correct state owner take priority over cosmetic code splitting. Extract shared logic when multiple real consumers need it; no generic base class, helper layer or new process by default. Minimal fix means correct native architecture with unnecessary logic removed, not a small workaround stacked on flawed code.
- Reuse known-compatible upstream libraries/tools rather than reimplement ELF/EFI, filesystem, archive decompression, crypto, package management, account/driver, networking or device discovery. Integrate through real documented APIs/argument boundaries; no blind script execution or glue invoking shell commands without controlled semantics.
- No stubs, placeholders, dead branches, commented-out old implementations, fake progress/network status, unused flags, temporary passwords or proof-only production paths. Test fixtures are clearly isolated and cannot modify real user disks. Do not retain redundant old and new owner paths to ease cutover.
- Keep source/repo naming intentional, professional English, concise meaningful comments that explain nonobvious invariants or upstream constraints rather than narrate code; no assistant prose, autogenerated filler, excessive section comments, unnecessary TODOs or redundant documentation. Write understandable maintainable code, not token-saving hacks.
- Maintain warning cleanliness for changed components, appropriate static analysis/sanitizers where useful, real unit/contract/integration tests for risk, stable dependency and public API boundaries. Avoid gratuitous testing layers, re-testing upstream internals or fragile fake smoke tests that do not check actual intended behavior. Never disable a failing required test or make a mocked success pass as real operation.

### 14.3 Licensing and attribution

Reuse open-source code/assets only under actual compatible rights. Inspect exact upstream repository/version/file copyright, modification and redistribution obligations, SPDX identifiers, NOTICE, source-offer and bundled/dependency terms before import. Preserve upstream author attribution and copyright/license headers and applicable notices; do not rebrand external code as original Tilanux or replace upstream license with restrictive terms. The existing project licence and actual per-file license govern contributions. Newly authored original Tilanux code uses intentional project-appropriate attribution to Asaad Khan where headers/credit are required; no false claims of authorship for reused upstream work, no rewriting historic authorship to remove credit, no invented copyright ownership. Keep source patches and modifications clearly attributable as appropriate. Do not copy Apple, Microsoft or proprietary implementation code, fonts/artwork/menu assets or distinctive exact UI. Use existing Tilanux-owned or correctly licensed resources and create original native compositions.

Track source provenance for bundled open-source code, patched systemd-boot source revisions, Debian package/firmware redistribution and optional third-party libraries/assets. Offer corresponding source/patches as required by their licenses; do not distribute firmware whose terms prohibit redistribution, even if it can be installed by a user. Legal compliance is verified using actual files and license texts; no unsupported blanket assertion that every package is redistributable.

## 15. Removal, replacement and transition

### 15.1 Required final cleanup boundary

No redundant production path remains active or dormant solely as compatibility for an abandoned design. Delete obsolete implementations, build targets, package dependencies, systemd units, scripts, PAM/polkit/IPC registrations, configuration keys, hook dependencies, translations, assets, workflow entrypoints, tests, documentation and website claims when they no longer describe actual supported behavior. Preserve Git history and valid reusable logic via relocation/refactor, not by keeping old source behind disabled compile flags. This is the final structural boundary, not an instruction to remove unrelated working features indiscriminately.

| Superseded area | Required final disposition |
| --- | --- |
| GRUB/grub-install, ISOLINUX, legacy BIOS/MBR, LiveImage boot hooks | Removed from product construction, package dependencies, active source, docs; standard UEFI Type 1 only |
| Live desktop/temporary session/try mode/live persistence | Remove LiveImage source and active workflows, 0086/0087 and other session/autologin/password exception scripts, desktop autostart Installer, live medium teardown-specific product accommodations |
| Standalone Installer identity | Rename/relocate useful implementation into Recovery domain and its install/reinstall operations; remove obsolete org.tilanux.Installer, service/unit/policy desktop identifiers and package registrations except actual shipped compatible transition needed |
| Recovery tied to installed root/session/login | Remove normal DM fabricated session, installed PAM/reinstall password auth, root-dependent themes/libraries/backend, desktop policy switch; independent Recovery services and closure |
| SystemUIServer naming and inappropriate engine-owned shell | Actual sibling DesktopShell ownership and build boundary, preserved shared engine and desktop behavior; no parallel old shell owner |
| Old immutable system/OSTree/EROFS, UKI/artifact generations | Remove custom root handoff, ostree commits/deltas, generation state/activation, EROFS alternate runtime, ukify/embedded obsolete splash, custom kernel/pinning required solely by discarded architecture |
| Startup Repair and OS rollback | Remove UI, operational code, D-Bus/CLI entrypoints, old state/export/generation assumptions; retain genuine diagnostics and stage retry only |
| Custom update engine and Update Assistant | Remove custom generation/image update authority, duplicate services/package-manager UI, extra kernel management; standard APT and small Recovery deployment helper |
| Permanent local full system recovery blob | Remove local offline full-system archive/copies, dual offline/online products; online internal Recovery with bounded staging, authenticated system artifact included offline external ISO |
| Duplicated service/app backend logic | Reuse/relocate actual capability to shared owner and delete private duplicates; no source importing another environment |
| Unneeded Recovery drivers/apps/assets and desktop closure | Curate real dependency/package closure without sacrificing required broad hardware support; no desktop disabled by restrictions |
| Old CI/metadata/workflows/prior architecture claims | Remove or reconcile obsolete delivery and tests, docs; one actual distribution lifecycle and source-of-truth specification |

Search for actual obsolete code concepts as well as names: wrong boot source selection, missing mount fallback, user/Recovery authentication hacks, hardcoded disk identities, duplicated local/offline payloads, old marker/generation state, package-manifest mismatches, false release detection and environment-specific policy in normal engine. Preserve only intentional compatibility for genuinely shipped packages/protocols and documented upgrade paths; do not leave experimental alternate architecture in case future work needs it. Resolve all references, direct and transitive dependencies. Verify absence in actual constructed package/image closure, not simply grep names or hide UI.

### 15.2 Migration of actual installed systems

Existing tested ordinary Tilanux Debian installations must be able to receive compatible native package updates without automated repartitioning, arbitrary mount changes, changing login policy, installing a Recovery image into underlying root, overwriting foreign ESP or migrating to new layout in a normal APT transaction. Supported already configured users retain ordinary login and data. Where an existing installation lacks dedicated System/Data/Recovery/ESP roles, the new Recovery installer supports only explicitly validated layout transitions described in this specification; it does not infer preservation promises for unsupported layouts. Existing legacy users may prepare supported blank/unallocated target or maintain explicit backups and install from external Recovery. Do not claim seamless migration of old unshipped immutable layouts. Avoid home movement, disk resizing or replacing boot architecture from a package maintainer script without explicit authorized install and verified roles.

Use actual package transition metadata for installed old names and real released dependency relationships. Handle mixed version/upgrade from known baseline; preserve supported API/ABI and SDK contracts without retaining old architecture. Remove obsolete source names and runtime services after correct ownership is established, not by destroying existing useful functionality first. No force-push, history erasure, unauthorized merge or public release. Prior source/evidence may remain historical in Git, outside active production closure.

## 16. Acceptance and verification contracts

Architecture is complete only when actual integrated behavior satisfies the following contracts. These are definition-of-done criteria and required evidence, not an implementation task register. Assert the real intended behavior on the exact tested commit/artifacts; a source file or successful build is not proof. Tests should be focused and meaningful, use disposable target disks and known controlled fixtures, never write to a user's actual foreign partitions or live production storage. Reuse prior valid component/SDK/system test infrastructure. Real QEMU/OVMF UEFI guest verification proves virtual paths; explicitly distinguish hardware-only observations and unresolved blockers.

### 16.1 Source structure and normal desktop

Source/build graph proves canonical shared functionality and independent sibling owners. Actual Recovery binary/link/package/unit closure lacks DesktopShell, normal LoginWindow/PAM user session, full normal apps and installed-root dependencies. Main normal system operates when Recovery is not mounted. Existing native controls, rendering/Skia private link, GPU lifetimes, compositor protocol, native toolkit and SDK independent client, shell/menu/Dock/Launcher/Control Center, application/data/file services, user settings and established normal applications are regression-tested against the known-good baseline. Normal graphical session/lock/PAM remains legitimate. No duplicate backend/service runtime or fake session.

Build/installed package evidence: all affected components build and test; standard source/binary packages install/reinstall in clean environments and update supported previous installations without unexpected removal, hold or package state divergence; independent installed SDK application compiles and renders. Record actual tests and failures/skips explicitly; prior reported results not counted again for changed code. Unrelated normal functionality preserved.

### 16.2 Stock kernel, driver and package maintenance

Installed root uses official Debian stock kernel/versioned package dependencies, real standard dpkg DB, normal modules/firmware and selected official archive inputs. Verify standard kernel install/update, corresponding modules/initramfs generation, actual normal boot, appropriate previous-kernel retention/removal, theme persistence and missing/wrong/full ESP rejection. Normal APT source and keyring scoped, genuine package version selection and upgrades, actual native shared package ownership and secure archive. User-installed compatible driver via ordinary APT/DKMS (where applicable) exercises actual load and dependent initramfs/reboot behavior; no custom driver channel or pinned upstream kernel. Hardware GPU/driver switching coverage is evidence-specific; unresolved dGPU/physical hardware scenarios documented. Recovery stock kernel may differ and stays valid across normal kernel update.

### 16.3 Storage, source and destructive boundaries

Prove actual UEFI GPT role layout and extents on disposable blank and prepartitioned foreign-OS fixture; correct measured capacities, alignment including logical/physical sector size where available, independent FAT32 ESP, ext4 System/Data/Recovery, /home mount, actual PARTUUID/filesystem UUID associations and absence of surplus deployment partitions. Verify on 512-byte and native 4K sector fixtures where environment supports. Pre/post disk comparison protects existing foreign partition table entries, filesystem contents, ESP bytes and unrelated UEFI entries. Use a fixture with small foreign ESP to demonstrate no sharing/resizing. Test dual boot across same disk independent ESP and different disks, actual Windows hardware test separately.

Unknown/corrupt/unreadable or ambiguous disks are never assumed free. Test duplicate UUIDs/clones, topology hotplug/change after plan, bad alignment/overlap/overflow, unexpected mounted targets, device/mount substitution, source medium as target, foreign ESP, invalid encrypted layout and legitimate supported unlock limits, insufficient required System/Data/ESP/Recovery capacity, stale consent, malformed policy, unauthorized caller and concurrency. Fail before destructive side effects. Confirm source and staged payload remain intact throughout actual planned destructive scope, including local clean reinstall transfer before Data format. Check actual read-only external media/runtime and controlled mount cleanup.

### 16.4 Recovery runtime and actual native interaction

Boot independent Recovery from external ISO and local dedicated storage. With installed System destroyed/detached/unmountable in disposable fixture, Recovery reaches actual native graphical environment and required utilities/network, with no system-root files, normal login or temp session. Include matching own stock kernel/modules, firmware and actual SquashFS/Zstandard compression; measure compressed bytes, initramfs size, boot/memory and necessary runtime closure. External removable/optical and USB-equivalent UEFI path tested. No intentional live/try desktop, installed dependency, embedded complete internal system blob or obsolete root handoff.

Inspect real framebuffer and interaction: static Tilanux wallpaper properly covers display, real blur and contrast/software fallback, intentional native utility window and top bar, menus/keyboard/focus/scaling/pointer/accessibility, functional Disk Utility, Terminal, diagnostics, Wi-Fi/wired and restart/shutdown. Verify normal desktop UI not present; no inert controls or fake progress. Check actual supported physical/virtual network scan, association, password error, reconnect, route/DNS/Internet/download, correct different connectivity states and explicit offline path. Test small-screen and display configuration; actual driver/hardware Wi-Fi, GPU and display assertions beyond VM require physical verification. Verify restriction of IPC/Terminal and independence from installed credentials; no secret leakage. Test required utility operations and active-job power behavior.

### 16.5 Authenticated construction and actual install operations

Verify exact manifest signed bytes/trusted key, supported schema/base/architecture, canonical package/root identity, actual bytes/digests/provenance, safe archive metadata and extraction behavior with numeric owners, modes, symlink/hardlink, ACL/xattr/capabilities fixtures. Verify external ISO has all required offline system/deployment inputs and complete install with network removed; internal Recovery obtains same canonical artifact format online from intended release through actual network/service, not a simulated network or stale publication. Reject bad signature/hash, stale signed release, malformed/path escape metadata/archive, TLS/clock failure, incomplete transfer and failed staging; no existing System/Data erasure on authentication/acquisition failure. Actual root installed has expected standard package DB/dependencies, proper separate mounts, unique host identity, no test credentials or cloned secrets, required setup state and independently bootable correct boot artifacts.

Fresh install from supported blank and unallocated target reaches actual installed system then SetupAssistant and normal authenticated permanent account (combined evidence after Setup integration). Verify actual normal/Recovery boots from installed disk; removal of source media does not prevent installed use. Cancel and inject interruption at actual storage, extraction, configuration and boot stage; durable incomplete detection, safe idempotent retry, no false completion, independently surviving Recovery where existing. Test restart/shutdown handling, wrong source/target/ESP, small capacity and partial staging with controlled errors.

### 16.6 Both reinstall policies

The same native Reinstall Tilanux UI/engine supports checked-preserve and unchecked-clean from local online and external offline Recovery. Verify checkbox checked by default for newly selected existing target, correct real intent/action/explanation, distinct destructive confirmation, Cancel default, no writes inferred from checkbox, policy/target/artifact change invalidates confirmation and missing/malformed policy rejected. A failed preserve check never changes mode or wipes Data. Ambiguous target identity blocks both. Fresh install has no preservation checkbox. No separate engine or product.

Data-preserving reinstall test fixture includes multiple interactive accounts with validated UID/GID/home mapping, sample personal files, hidden configs, user-local software, protected file permissions/ACLs and actual normal package/driver additions. Compare before/after content hashes, ownership and Data filesystem ID (not formatted), ensure supported identity/settings/auth and normal login where valid, accurate compatible package reconciliation/reporting, actual new dpkg state, bounded no-secret staging cleanup, unchanged foreign roles. Test both readable old root and destroyed/inaccessible root with independently valid Data association, actual explicit identity-reconciliation behavior without invented credentials/ownership. No preservation claim for unsupported system-wide state.

Clean reinstall fixture includes existing users, settings, personal and system files, optional packages/drivers and prior setup-complete marker. Verify explicitly confirmed erasure of only identified System/Data, fresh formatted identities and association, no old accounts, files/settings/user-local software/preserved package replay, new setup-required state and actual fresh SetupAssistant/normal login. Independent Recovery, source backing image, dedicated ESP role, foreign volumes/partitions/EFI files/firmware entries survive. Test internal online staging transfer with actual data written, verified hash/capacity and removal ordering; insufficient capacity and injected transfer error must not erase Data. Cancel destructive confirmation, simulate fault before System replacement, after System replacement but before Data format and after Data format; verify true stage and no false preservation, same durable policy and explicit validated recovery. No secure-sanitization claim or system rollback.

### 16.7 Setup and login

Prove installed SetupAssistant performs actual machine configuration, locale/keyboard/network/time/hostname/account/home and appearance choices through shared normal services. Offline setup works. Fresh and clean reinstall run first-start state; preserved valid completed setup does not duplicate account or unnecessarily rerun; degraded preservation has explicit safe identity reconciliation. Test failed/duplicate user, missing Data mount, partial account/configuration, interrupted/restarted setup, durable state write failure, no duplicate account/home overwrite/password leak or privilege escalation. Actual protected account state, real authentication via normal PAM/LoginWindow and desktop session, no fake success cached password/autologin/temporary login. Test normal greeter, session/VT, lock and ordinary account management regressions.

### 16.8 Boot trust, dual boot, visuals

Verify selected actual stock Type 1 separate boot artifact chain, dedicated Tilanux ESP only, default hidden menu, Space and independent Recovery one-shot, normal default restored. Rebuild/update standard kernel, theme, loader and Recovery and verify actual matching pairs, entries, mounts, package ownership and previous usable artifacts; failure injection low ESP, wrong/missing mount, interrupted update, stale entries and cleanup. Physical firmware's independent Windows/Tilanux boot chooser verified where possible; synthetic fixture not actual Windows. Narrow patch applies to exact upstream version and changes only intended EFI executable, other systemd packages remain Debian; actual parsing/discovery/duplicate/error behavior and verified firmware BootNext, default BootOrder preservation, no foreign file writes or loader copy. Verify multi-ESP firmware compatibility and actual Windows/BitLocker/TPM behavior where available. Do not claim universal boot compatibility.

Test intended Secure Boot chain with stock signed external bootstrap, legitimate MOK enrollment, Tilanux signed installed patched loader and Debian signed kernel, accepted/rejected signed artifacts and relevant module/DKMS trust, actual kernel/loader/Recovery updates. Record actual trust and coverage; no unsupported UKI/fully verified-root claim. If the fixed trust path is incompatible, block release/architecture completion pending explicit resolution; no silent removal of security. Capture actual before/after boot frame sequences/logs and graphical handoff into SetupAssistant/LoginWindow and Recovery; diagnose logo scale, redundant splash/VT cursor/blank transition while preserving diagnostics. Physical firmware/display behavior and GPU blanking may be genuine limitations.

### 16.9 Recovery APT lifecycle

Verify initial image package actual install/ownership with dedicated validated Recovery mount, exact version/kernel/initramfs/manifest/image digest, no underlying-root unpack or permanent full system payload, exact dpkg-owned package paths and verified same-inode runtime link, safe identical-version reinstall without changing active backing image. Actual ordinary APT pulls the appropriate independently versioned image; image deployment helper is shared with installation; no independent OS updater. Test active version and staged candidate, interrupted unpack/configure/deploy and ESP writes, missing/wrong/full mounts, malformed image, conflicting replacement, active package prerm/autoremove, duplicate files and genuine dpkg retry. Old known usable Recovery remains bootable through relevant failure, new readiness requires actual boot and native service state, proper bounded previous version cleanup via ordinary package removal. Normal boot remains independent and unaffected. Test preserving and clean reinstall while local Recovery active, including package ownership after replaced root and active source retention. Standard older conventional system updates do not force image unpack/repartition without dedicated layout. No claimed success from package installation alone.

### 16.10 Integrated delivery and maintenance

At intended final integration commit, one standalone Recovery ISO builds and boots, complete offline install + normal SetupAssistant + real login/native desk, internal online Recovery and both reinstall policies, normal ordinary kernel/driver/APT maintenance, independent Recovery package replacement and boot, protected dual-boot/ESP and trust/visual behavior. Verify exact artifact SHA-256, actual size, package manifest, source/patched-loader provenance and versions, no obsolete/live/custom updater/immutable/kernel fork path. Automated last-stage build/publication pipeline consumes same verified construction, rejects invalid patch/upstream/ABI/ownership/build or inconsistent signed publication; intended public APT release verified when publication authorized. No release based solely on build completion or previous signature cache.

Report every mandatory verification outcome as actually demonstrated, failed or blocked, with actual commit/run/artifact/log evidence and explicit skipped reasons. Required unresolved engineering conditions block applicable completion; no reduction to "smoke test passed." Physical UEFI firmware/installed-disk cold boots, GPU DMA-BUF, multi-display/hotplug/suspend/resume, hardware AV1 for existing desktop, actual Wi-Fi/device workflows, screen-reader completeness and Windows/Secure Boot/BitLocker remain hardware-dependent unless actually verified. Retain honest limitation rather than claiming virtual verification proves them.

## 17. Integration dependency plan and phase gates

The architecture is integrated in bounded meaningful phases and each stage has a verified state. This section defines sequencing and dependency gates; it is not a task list, prompt, estimated progress register or second architecture. The engineering implementation register is a separate derivative of this source of truth. At each phase boundary stop for explicit maintainer continuation. Do not implement subsequent phases opportunistically, restart already verified work after context interruption, rewrite this document to relax a failed requirement, or move automatic package publication before the system works. Preserve existing history and dirty user changes; reconcile prior agent/steering/prompt requirements against this governing source. Completed work should be committed coherently with actual evidence, not force-merged or publicly released without authorization.

| Phase | Integrated architectural state | Required acceptance before progression |
| --- | --- | --- |
| 0 — Baseline and authority | Exact actual branch/HEAD, source ownership/implementation inventory, known-good evidence, reconciliation of historical incompatible lifecycle requirements with this plan | One authoritative design, actual source/build/package map, phase boundaries and verification coverage mapped; no new speculative architecture |
| 1 — Stock platform and storage foundation | Conventional Debian mutable root, official normal kernel, standard drivers/package state, validated role/mount/required capacity and standard boot foundations | Real standard platform package/root behavior, stock boot fixture and storage safety, no custom Linux kernel/immutable root dependency |
| 2 — Native structural ownership | Shared frameworks/capabilities and WindowServer engine, independent DesktopShell sibling, preserved normal LoginWindow/native functionality, common display/storage/network/account abstractions only as needed | Real source/target/package ownership, native desktop/SDK regression and dependency boundaries proven; no unnecessary duplicate owner |
| 3 — Independent Recovery | One stock-kernel compressed Recovery runtime, dedicated RecoveryShell, native backdrop/top bar/utility/network/service identity, no live session/installed root dependency | Actual independent boot/graphics/network/utilities/authorization without installed root, correct image closure and no old session; installation actions only represented as working once Phase 4 establishes operation engine |
| 4 — Installation and both reinstall policies | Canonical signed system construction/acquisition, storage planner, single actual transaction for fresh/preserve/clean, explicit checkbox/confirmation, data and staging boundaries, real standard root/roles and independent Recovery deployment | Actual fresh and both reinstall transactions in fixtures, verified data/identity or clean erasure, failures, source protection, standard package state, intended setup markers and independent boots |
| 5 — Installed SetupAssistant | Native installed setup and legitimate first-start display/account/session state, valid preservation and degraded reconciling behavior, normal login | Actual fresh and clean setup, preserved login/identity reconciliation, interrupted setup, real account and normal authentication, existing desktop intact |
| 6 — Installed boot lifecycle and dual boot | Dedicated Type 1 UEFI, narrow signed patched systemd-boot EFI, cross-ESP/firmware selection, Space/one-shot Recovery, standard kernel hooks and branded handoff | Actual intended boot/trust/entry lifecycle and independent foreign EFI, patch tests, relevant real boot visuals and explicit unresolved hardware gates; no alternate product |
| 7 — APT and Recovery maintenance | Standard normal APT/driver/kernel/native package ownership and transition, actual versioned Recovery packages and common staged activation/retirement | Real APT install/upgrade, independent image/package lifecycle, interrupted/repeated operations and active-source safety, supported existing installation transition |
| 8 — Integrated reconstruction and cleanup | All obsolete source/package/config/workflow paths removed; one complete canonical verified Recovery ISO, online artifact and final integrated product | Section 16 full lifecycle acceptance at intended commit, exact artifact/manifests/provenance and truthful physical limitations; no competing architecture |
| 9 — Automated package and distribution lifecycle | Upstream monitoring/affected package rebuild, reviewed downstream EFI patch, independent Recovery image construction and verified authenticated archive/media publication | Actual verified automated construction/compatibility and coherent intended publication when authorized, no premature new release |

Early phases may use documented disposable stock Type 1 fixtures to isolate actual root/Recovery development until Phase 6 finalizes installed patched-trust path. External production media intentionally uses official Debian signed bootstrap; no temporary stock installed fallback remains in the product. Phase 4 verifies true install/reinstall engine and initial setup state, Phase 5 verifies complete actual installed first-start and authentication, Phase 6 closes final boot/security/dual-boot contract, Phase 7 closes actual APT maintenance, Phase 8 executes the complete integrated lifecycle. Security and destructive storage validation are required whenever those operations are introduced; temporary fixture does not waive them. Tests that require unavailable real hardware remain explicit blockers to unsupported claims, not silent pass. Phase 9 automation is last by design.

## 18. Authoritative completion standard

The completed architecture is one cohesive Tilanux product: a standard mutable Debian base and stock kernel/driver lifecycle; dedicated Tilanux EFI, System, Data and independent Recovery storage; physically independent other OS boot; conventional Type 1 UEFI with narrow scoped systemd-boot cross-ESP discovery and coherent Tilanux branding; native WindowServer/shared capabilities with separate DesktopShell, RecoveryShell and installed SetupAssistant; Recovery runtime independent of installed main root, own drivers and real Wi-Fi/utility UI; one external standalone offline-capable Recovery ISO and authenticated internal online acquisition; one installation engine with fresh installation, default data-preserving reinstall and explicitly confirmed clean reinstall; actual preservation/identity and fresh setup behavior; ordinary APT/dpkg and versioned safe independent Recovery update; appropriate licensing and original visuals; no live try desktop, temporary fake account, legacy boot, immutable system deployment, custom kernel, UKI, custom Update Assistant, startup repair, OS rollback or redundant paths. Automated package building/publishing is implemented last, using the actual already validated system construction.

This document specifies the product and engineering contract. It does not claim the architecture is already implemented, measured, verified on physical hardware or production-ready. Genuinely impossible/conflicting upstream or hardware realities require explicit maintainership decision rather than hidden simplification. Exact private code arrangements within the fixed source/operation contracts are normal engineering based on actual source, APIs and tests.

## 19. Primary technical references and source evidence

These references establish standard platform mechanisms, not proof that Tilanux's chosen integrated configuration already works. Use the precise Debian-compatible source, installed package versions and actual upstream documentation during implementation; cited technical facts do not replace verification.

- Tilanux integrated native platform baseline: https://github.com/Tilanux/tilanux/commit/e8e86a5709300282815a9ba53d6a1563fb55a9a3
- Lifecycle branch reference inspected: https://github.com/Tilanux/tilanux/commit/ea11d3e3e20649fc78827d554c3696488ed01d7b
- Debian Trixie signed EFI binary package: https://packages.debian.org/trixie/systemd-boot-efi-amd64-signed
- Debian Trixie systemd-boot integration package: https://packages.debian.org/trixie/systemd-boot
- Debian Secure Boot documentation: https://wiki.debian.org/SecureBoot
- Debian Trixie bootctl manual (entry selection and one-shot): https://manpages.debian.org/trixie/systemd-boot-tools/bootctl.1.en.html
- Linux SquashFS filesystem documentation (including supported compression): https://www.kernel.org/doc/html/latest/filesystems/squashfs.html
- Debian Policy, package maintainer scripts and installation procedures: https://www.debian.org/doc/debian-policy/ch-maintainerscripts
- Debian Developer's Reference (packaging practice and upstream maintenance): https://www.debian.org/doc/manuals/developers-reference/developers-reference.en.html
- Boot Loader Specification: https://uapi-group.org/specifications/specs/boot_loader_specification/
- systemd-boot upstream manual: https://www.freedesktop.org/software/systemd/man/latest/systemd-boot.html
- Official GNU tar manual: https://www.gnu.org/software/tar/manual/
- Debian Policy package relationships: https://www.debian.org/doc/debian-policy/ch-relationships.html
