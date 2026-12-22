<!-- Copyright (c) 2026 Asaad Khan. All rights reserved.
Part of Tilanux. See LICENSE and NOTICE at the repository root. -->
# Tilanux implementation register

**Phase 8 complete. Stop here.** Phase 9 awaits explicit continuation.
The [plan](Tilanux-System-Architecture-and-Lifecycle-Plan.md) §17 sets the order.
Apply §§14–16 at every relevant gate and [prompt.md](prompt.md) §5 for execution.
Keep results, commits, skips and blockers with each deliverable.

## Phase 0 — Baseline and authority · Complete · §§1–2, 13–17

**Authority.** Started on `lifecycle/reconstruction` at `ea11d3e3e20649fc78827d554c3696488ed01d7b`,
equal to its local tracking ref, 74 commits beyond native baseline
`e8e86a5709300282815a9ba53d6a1563fb55a9a3` (main). One worktree, no staged changes,
no stash or nested instructions. The incoming changes were the removed
agent file and old plan, revised mandate and new plan. Commit `1d074427`
records that plan replacement and the supplied texts unchanged. Reconciled
[AGENTS.md](AGENTS.md) and the desktop and build guides. The historical
`Task.md` is [TASKS.md](TASKS.md) here, unchanged Git blob
`ebbfe50592420d2310759aed1c979b881ec1b0f2`. No former gate carries over.

**Source and package inventory at entry.** [versions](Distribution/Debian/versions)
maps project to source. Under `Distribution/Debian/debian`, each project's
`debian/control` declares outputs and relationships. `libversion.sh` orders
projects and feeds `fingerprint.sh` and `build.sh`. Local trixie 13.8 metadata
[preflight](Distribution/Debian/debian/preflight.sh) passed with zero notes.
Resolved 31 projects, 37 binary names and 67 direct internal dependency edges
including the installer's Terminal and Disk Utility dependencies. These counts
exclude generated runtime dependencies. Root controls fall outside component
archives and Website inputs. Recheck exclusion in assembled images.

| Current owner and integration | Reuse and migration boundary |
| --- | --- |
| `System/Library/Frameworks` → tilanux-foundation, tilanux-toolkit (tilanux-ui1), tilanux-framework | Preserve LaunchServices, TilanuxUI/src/CoreGraphics, private Skia linkage, SDK and SystemServices/SystemConfiguration clients. Share NetworkManager, accounts, display, DiskUtility/src/udisks and Terminal capabilities below consumers. |
| `CoreServices/WindowServer` → tilanux-compositor, LoginWindow → tilanux-dm, Services/Session → tilanux-core | Preserve compositor, real PAM helper, lock fixes, FileServices, portals and apps. Separate embedded SystemUIServer (`tilanux-shell`) and remove the `--recovery` switch from `b2c584df`. DesktopShell, RecoveryShell and SetupAssistant are absent. |
| `Distribution/Installer` → tilanux-installer, `Deployment/CMakeLists.txt` builds Recovery's service against deployment, fdisk, systemd, curl and PAM | Reuse native controls, typed jobs, bounded transfer and GPT checks. Old live daemon already removed. Replace org.tilanux.Installer, logind user session, installed-account PAM, tmpfs payload staging, shared ESP and pool planner. UEFI composition currently injects the service and policies. |
| `Distribution/Images`, Kernel, Releases, Deployment and Boot/UEFI | Keep mmdebstrap isolation, package inventories, hashes, capacity checks and Plymouth. Replace custom ABI, APT exclusion in check.py, OSTree/composefs, EROFS, UKIs, retained system.full, trial/rollback and dual media. Adapt candidate signature handling to §9. Settings Startup Disk invokes tilanux-deploy. |
| `tilanux-desktop` → tilanux-system, archive keyring and scoped tilanux.sources | Preserve transitions and ordinary Settings/Session PackageKit clients. No versioned Recovery packages or shared deployment helper yet. Retire LiveImage, 0086/0087, GRUB/ISOLINUX and obsolete CI with their consumers. Images still sources fastfetch assets there. |

**Evidence checked.** Frameworks, Services, LoginWindow and Developer trees
match the desktop baseline. Its [component log](https://github.com/Tilanux/tilanux/actions/runs/49645859663)
has 2,359 passes, zero failures and five skips (dated icon, limited space,
DMA-BUF, ssh-agent and foreign process). Revisit in Phases 2 and 8.
[Package jobs](https://github.com/Tilanux/tilanux/actions/runs/49645859647)
passed install, reinstatement, upgrade, installed SDK rendering and public
archive checks. Reuse components.yml and construction.yml for candidate checks.
build.yml can publish. Keep release and publication paths out of candidate work.

[Construction](https://github.com/Tilanux/tilanux/actions/runs/49880001547)
at `d3a99bb9` and [roots](https://github.com/Tilanux/tilanux/actions/runs/49885099624)
at `16448d8a` passed for the superseded design. The pinned root inputs still
match entry HEAD. [Deployment at entry](https://github.com/Tilanux/tilanux/actions/runs/49902569688)
passed both sanitized layout/GPT tests. OVMF job `153794267411` failed on
serial EOF while waiting for Wi-Fi DHCP. Verified the SHA-256, ZIP integrity
and revision of [evidence 17050028034](https://github.com/Tilanux/tilanux/actions/runs/49902569688/artifacts/17050028034).
The virtual radio log reached WPA2 discovery without a DHCP success marker.
Carry network verification to Phase 3.

**Exit.** Checked §17 phase order, 36 relative links, Git whitespace and the
incoming SHA-256 values of both governing texts and the historical register.
Only documentation changed. No Phase 0 blocker. No OS builds, feasibility
reruns or hardware tests for this gate.

## Phase 1 — Stock platform and storage foundation · Complete · §§3–5, 11–12, 16.2–3

**Stock system.** `5a302c7f`, `a2d8f386`, `7d19856a` and `798e03fd` replace
the custom ABI and tree deployment inputs with Debian's signed kernel and
header metapackages, normal APT, DKMS, drivers and scoped sources. Retained
the existing native archive, Plymouth and mmdebstrap. Removed the obsolete
Settings selector, service and policies. [Settings](https://github.com/Tilanux/tilanux/actions/runs/50012915862)
passed 169/169. [Signed candidate](https://github.com/Tilanux/tilanux/actions/runs/50012915896)
reused 28 projects and rebuilt three. Clean install, upgrade, installed SDK
and Debian preflight passed. [Roots](https://github.com/Tilanux/tilanux/actions/runs/50018721414)
at `519405a9` have 978 installed and 544 Recovery base packages with stock
`6.12.121+deb13-amd64` (6.12.121-1) and 4,230 matching modules each. Verified
candidate signature, both signed indexes and 34 metadata hashes locally.
CI verified all 39 artifacts. The remaining Debian libostree serves Flatpak only.

**Storage and boot.** `25d94889` and `bf7fa66f` move the checked layout,
libfdisk and device inventory into `Recovery/Installation`. Replaced shared
EFI and pool selection with measured four-role planning, exclusive target
access and pinned mount validation. Retired immutable boot, deployment and
its dependent installer backend. Reuse compatible transfer and job code
from `ea11d3e3` when implementing §10. The [first fixture](https://github.com/Tilanux/tilanux/actions/runs/50012464528)
mounted System, Data and ESP but timed out before observer evidence.
[Retest](https://github.com/Tilanux/tilanux/actions/runs/50016917524)
at `be7bb9c0` passed after isolating the observer but exposed missing first-boot
fsck. `519405a9` supplies ext4 to the Debian hook during construction.

**Exit.** [Final Actions run](https://github.com/Tilanux/tilanux/actions/runs/50020820185)
at `edbdd764` passed both sanitizer tests and four stock Type 1 QEMU/OVMF boots
(512e with a foreign ESP and blank 4Kn, two boots each). Checked the
[evidence ZIP](https://github.com/Tilanux/tilanux/actions/runs/50020820185/artifacts/17100800725)
digest, distinct boot IDs, fsck, GPT and mount identities, /home persistence,
kernel reinstall, APT, DKMS and rebuilt initramfs. Wrong, missing, overmounted,
undersized, stale, source and busy targets were refused. The 96 MiB foreign
ESP and its GPT entry matched byte and field checks. No Phase 1 blocker.

These are disposable fixtures. Recovery sizing used the measured compressed
base pending Phase 3. Secure Boot was off. The unenrolled v4l2loopback key
produced a kernel taint. Final installed hooks, trust, upgrades and physical
coverage remain at their §17 gates.

## Phase 2 — Native structural ownership · Complete · §§2, 6, 16.1

**Native owners.** `397694fa`, `9235e136`, `0878222b`, `f58f3826`, `80f07c1a`
separate DesktopShell from WindowServer, share seat startup and embedded
status controls, move UDisks below Disk Utility and retain the existing
network, account and display clients. Removed the restricted compositor
mode, live autologin and passwordless lock. After fixing the motion and
power-profile links, [targeted CI](https://github.com/Tilanux/tilanux/actions/runs/50054790050)
verified both libraries and their dependency graph. [Desktop CI](https://github.com/Tilanux/tilanux/actions/runs/50055462263)
at `ad9553a9` passed 2,333 CTest entries across 33 summaries, zero failures.
Limited-space copy and ssh-agent now passed. Dated icon, DMA-BUF recording
and foreign-process visibility remained skipped. Timing and external suites
are excluded by the component runner.

**Package and session gate.** `39e2382f` restored pinned Skia and PDFium
fetches on cache misses. [Full archive](https://github.com/Tilanux/tilanux/actions/runs/50054592422)
rebuilt 31 projects. Clean install, upgrade (36 upgraded, one added, none
removed) and standalone SDK render passed. [Client isolation](https://github.com/Tilanux/tilanux/actions/runs/50066223609)
passed after `b38b2a03`. [Roots](https://github.com/Tilanux/tilanux/actions/runs/50066223646)
at `1ef64880` have 979 installed and 443 Recovery base packages. Verified
the candidate signature, two signed indexes and 33 metadata files. Both
include the shared clients. Recovery excludes DesktopShell, LoginWindow,
normal session, motion, lock helpers and the old installer.

**Exit.** The [first login run](https://github.com/Tilanux/tilanux/actions/runs/50067942804)
reached the greeter only. `0cc25b16` verified masked keyboard feedback and
`15e923b5` required settled desktop and launcher frames. [Final OVMF run](https://github.com/Tilanux/tilanux/actions/runs/50072768007)
passed four boots on 512e and 4Kn with unchanged foreign ESP. Verified the
[evidence archive](https://github.com/Tilanux/tilanux/actions/runs/50072768007/artifacts/17125074715)
digest, session log and six frames. The 512e guest authenticated a disposable
account through LoginWindow and PAM on VT2 with Recovery unmounted. One
compositor owned the Dock, menu bar, launcher and notifications. Disk Utility
displayed real volumes. Lock rejected a bad credential and resumed the same
session after keyboard authentication. Virtual EGL reported DRI2 warnings.
Physical graphics, fingerprint hardware and Secure Boot remain unverified.
No Phase 2 blocker. The independent Recovery runtime belongs to Phase 3.

## Phase 3 — Independent Recovery · Complete · §§4, 6, 8, 16.1, 16.4

**Composition.** `3faed7b8` moved the Terminal engine and view into Frameworks.
[Terminal](https://github.com/Tilanux/tilanux/actions/runs/50079475733) passed 105/105.
`7f9cdca4`, `669592f7` and `a0aee983` replaced the standalone installer with
RecoveryShell on shared WindowServer, TilanuxUI and system clients. Reuse
eligible Phase 4 controls from `3faed7b8`. [Components](https://github.com/Tilanux/tilanux/actions/runs/50082531669)
linked RecoveryShell and passed 171/171 compositor tests. Recovery is tested
in guests. [Diagnostics](https://github.com/Tilanux/tilanux/actions/runs/50114738322)
identified a denied proc mount and NetworkManager authorization. `96ff3592`
and `84657199` confine the PTY without proc, support Bubblewrap's openat2
and private namespace limit and handle real authentication failures. Four
network actions allow the service UID when NM 1.52 supplies no pidfd.
Power and SMART retain the unit check. Verified 83 French messages.

**Runtime.** `4b248ca3`, `bae92b8c`, `77543443` and `379e17a7` bind the
initramfs to the Zstandard level 15 SquashFS, fix optical boot and keep its
backing mount under /run/initramfs through shutdown. [Signed archive](https://github.com/Tilanux/tilanux/actions/runs/50131346578)
passed clean install, upgrade and SDK. [Candidate 19001](https://github.com/Tilanux/tilanux/actions/runs/50140816647)
has 445 Recovery packages, stock 6.12.121+deb13-amd64, 4,230 modules,
139,266,252-byte initramfs and 886,272,000-byte image (SHA-256
`f3db6e52bf6596a172dd97c3fef272998a98e890c8c7f98486fde2e22c07cda4`).
Verified both signed indexes, candidate signature and 35 metadata files
locally. CI checked all artifacts.

**Exit.** [Final OVMF run](https://github.com/Tilanux/tilanux/actions/runs/50142479485)
at `c234adab` passed all three jobs. Verified [Recovery](https://github.com/Tilanux/tilanux/actions/runs/50142479485/artifacts/17158187963)
and [platform](https://github.com/Tilanux/tilanux/actions/runs/50142479485/artifacts/17156254807)
ZIP digests, serial logs and graphical evidence. One image booted without
System on optical, USB and internal GPT at 800×600, 1024×768 and 1280×800.
Seatd on VT1, no login, observer at 11.23–13.32 s, 237,724–241,652 KiB
shell RSS. Checked 34 captured frames via guest tests, keyboard scrolling,
contrast, input, disk inspection, diagnostics, isolated terminal UID 989,
authorization denial, offline state, WPA2 wrong key, DHCP, reconnect,
private profile, lack of uplink, wired DNS/HTTPS, active-operation warning,
cancel, shutdown and restart. Absent, cloned and corrupted sources refused.
Media hashes unchanged. All filesystems unmounted. Debian systemd counts
one intentionally pinned root loop at shutdown. Four installed boots,
authenticated desktop, storage sanitizers and foreign EFI checks passed.

No Phase 3 blocker. Disposable stock Type 1 fixtures, llvmpipe and virtual
radios only. Physical Wi-Fi, graphics, SMART, multi-monitor and assistive
hardware remain unverified. Secure Boot was off. Installation and its
offline payload remain in Phase 4. No publication or merge.

## Phase 4 — Installation and both reinstall policies · Complete · §§5, 8–10, 12.3–4, 16.3–6

**Engine and inputs.** `dcece8d0`, `9fac92ac`, `ccfe8d0c`, `c6a72430`
and `1ce1ff40` reuse the native storage, Recovery controls and transfer code
in one peer-bound transaction. Added signed acquisition, versioned dpkg
deployment, default preservation, separate clean consent and explicit APT
selection. Fixed UTF-8 and udev handling, root lock lookup, resolver permissions,
EFI replacement and ext4 checkpoints in `6d860d5b`, `f86c1794`, `6b8aa93b`,
`80c770da` and `d20eb74c`. After [interruption tests](https://github.com/Tilanux/tilanux/actions/runs/50243713420),
`d6460187` corrected the post-format retry screen and staging cleanup.
148 translated messages. [Package checks](https://github.com/Tilanux/tilanux/actions/runs/50246894550)
passed clean install, upgrade and SDK. [Candidate 29001](https://github.com/Tilanux/tilanux/actions/runs/50248781603)
at `efc1d3c6` has 979 installed and 447 Recovery packages. Verified release
signature, both signed indexes and 40 evidence files locally. CI checked
all 46, including system.tar.zst (1,469,516,167 bytes, SHA-256
`11a2254d35e92d55709f857b5920c52005ffdb3fd5496497bd57ed4e0bff0ddf`)
and the 1,038,848,192-byte Recovery package.

**Exit.** [Final OVMF run](https://github.com/Tilanux/tilanux/actions/runs/50251792868)
at `b355a698` passed all five jobs with the packaged service. Verified ZIPs
17207330697, 17206749323, 17207208905 and 17207124217 against their
digests and revisions. Storage sanitizers, 14 parser refusals, extraction
metadata, four platform boots and independent Recovery regressions passed.
21 installation sessions and seven installed boots across 512e with a
96 MiB foreign ESP and blank 4Kn exercised fresh, offline and online
preserve and clean, plus destroyed-root reconciliation. Checked two users,
hashes, UID/GID, ACLs, xattrs, links, APT hello selection, unselected DKMS
reporting, new machine IDs, dpkg ownership, active hard link and setup
states. Bad trust, interrupted transfer, space, busy mount, hotplug and
cancel kept existing role identities. A transfer fault left Data intact.
Power cuts during extraction, after Data format, configuration and EFI
publication required explicit retry. Verified no repeated Data format,
no staging residue, unchanged foreign ESP/GPT and source media. FAT
reported unclean shutdown after forced cuts. Retries and boots passed.

Disposable test keys, HTTPS origin, stock Type 1 entries and instrumented
media only. Secure Boot off. Physical devices, production publication,
SetupAssistant and installed boot and APT maintenance remain at their
respective gates. No Phase 4 blocker or merge.

## Phase 5 — Installed SetupAssistant · Complete · §§5.6, 7, 16.5–7

**Installed startup.** §6.2, §7. `7a86dc33` shares embedded seat, display and
network controls. `a01e3e35` gates LoginWindow on protected setup state
and verified mounts. Setup runs as a locked service identity, applies
machine and native user settings and releases its seat before normal PAM.
Metadata preflight passed with zero notes. Verified 87 French messages.
[Components](https://github.com/Tilanux/tilanux/actions/runs/50261347695)
passed 171 compositor and two DM tests. Recovery has no CTest suite.
[Archive](https://github.com/Tilanux/tilanux/actions/runs/50261346599)
passed clean install, upgrade (36 upgraded, one added, none removed) and SDK.
[Candidate 30001](https://github.com/Tilanux/tilanux/actions/runs/50264750033)
at `37b95e19` has 980 installed and 447 Recovery packages. Verified the
candidate signature, both signed indexes and 40 evidence files locally.
CI checked all 46 artifacts.

**Exit.** `58d8eb05` replaced the fixture completion marker with native
setup and real account input. After correcting input timing, focus and
reconciliation row detection, [all jobs passed](https://github.com/Tilanux/tilanux/actions/runs/50277229742).
Some captures still showed earlier VT frames. `85487143` required settled
greeter, menu bar and Dock images. [Final OVMF run](https://github.com/Tilanux/tilanux/actions/runs/50280692443)
passed all five jobs. Verified ZIP digests and revisions for 17220601586,
17219768905, 17220716914 and 17219323216. Storage sanitizers, conventional
login, lock, independent Recovery and foreign ESP checks passed. Across
512e and 4Kn, checked 21 installation sessions, eight installed boots and
seven authenticated VT2 desktops. Verified offline setup, Ethernet DHCP
reconnection, UK locale and keyboard, London time zone, timesyncd,
hostname, dark appearance, sudo membership, locked root and account
management. Missing Data, read-only state, duplicate names, an existing
home and weak password were refused. A power cut resumed the same locked
account and home. Preserved accounts skipped setup. With System destroyed,
reconciliation assigned UID/GID 1002 and left both prior homes and their
content, ownership and access controls intact. Clean reinstall required
fresh setup.

Disposable stock Type 1, test keys, virtual graphics and Ethernet only
for setup. Recovery exercised virtual Wi-Fi. Physical hardware and Secure
Boot remain unverified. No Phase 5 blocker, publication or merge.

## Phase 6 — Installed boot lifecycle and dual boot · Complete · §§11, 16.2, 16.8

**Ownership and presentation.** `78fd9ded`, `3c36a323`, `bb4e864c` and
`5abbdbd1` integrate the EFI-only systemd-boot patch, Debian shim 16.1,
MokManager, dedicated Type 1 kernel-install hooks and Settings restart.
Retired GRUB branding.
`21ffde5a` through `d8e511ed` separate signed external and installed
loaders and fix the workflow filters. [Components](https://github.com/Tilanux/tilanux/actions/runs/50305773959)
passed 200 with one DMA-BUF skip. After a visible console flash,
`6fc9f224` and `c4cf03ca` defer Plymouth quit until actual presentation.
[Compositor and DM](https://github.com/Tilanux/tilanux/actions/runs/50750226387)
passed 173/173. Recovery runs in guests.

**Maintenance and construction.** [Power loss](https://github.com/Tilanux/tilanux/actions/runs/50801263435)
left a zero-byte FAT owner. `35d92a91` records the exact reservation on
verified System. `50559a55` reconciles uppercase EFI GUIDs with inventory.
[Archive 17444905945](https://github.com/Tilanux/tilanux/actions/runs/50813356456)
passed clean install, upgrade and SDK. Checked signed indexes, 39 binaries,
32 source packages, systemd 257.13-1~deb13u1 patch replay and signatures.
[Candidate 36001](https://github.com/Tilanux/tilanux/actions/runs/50816855538)
at `7b81cf68` contains 983 installed and 449 Recovery packages. Verified
44 hashes and three signatures locally. CI verified all 53 artifacts.

**Exit.** `46f6d45c` pins the matching roots. `8983ed6b` and `b6052e0f`
check the actual return page and masked authorization field. [All six jobs](https://github.com/Tilanux/tilanux/actions/runs/50825202860)
passed at `b6052e0f9eefd9d7aae67430bdb34b99b6825e89` with no skipped
suite. Verified ZIP digests and revisions for platform 17448736707,
Recovery 17449116904, installation 17449544348, interruption 17448718968
and [Secure Boot 17448268090](https://github.com/Tilanux/tilanux/actions/runs/50825202860/artifacts/17448268090).
QEMU 10.0.13 and OVMF 2025.02 exercised both firmware security states,
512e and 4Kn, fresh and both reinstall policies, lock and PAM. Captures
show the centered 279×41 mark on 1280×800, SetupAssistant, LoginWindow
and Recovery. Space revealed the hidden menu. Same-disk and separate-disk
BootNext launches preserved boot order and foreign bytes. Maintenance and
authorized Settings each booted unmodified internal Recovery once.

Verified signed external bootstrap, virtual keyboard MOK confirmation,
patched loader and signed Debian kernels. Rejected the unenrolled loader,
altered kernel, unenrolled DKMS module, invalid entry, unowned marker and
wrong, absent and full ESP. Reinstalled 6.12.121, theme, loader and tools,
booted and removed 6.12.117. Both reservation and initramfs copy cuts
preserved active hashes through retry. Disposable trust and synthetic
Microsoft paths only. Physical firmware, Windows, TPM, BitLocker and GPU
handoff remain unverified. Type 1 does not authenticate the entire root
or separate initramfs. No Phase 6 blocker, release or merge.

## Phase 7 — APT and independent Recovery maintenance · Complete · §§12, 15.2, 16.2, 16.9

**Ownership and activation.** `bbc707a6`, `a77b1957`, `54a9d8e2`,
`c8e1bc9b`, `08b7a674` and `63dbce7d` integrate the coordinator, versioned
images and shared deployment helper with dpkg. The bootloader package
provides the helper. Recovery records readiness after native presentation
and service checks. [Reinstall](https://github.com/Tilanux/tilanux/actions/runs/50895828700)
exposed a premature installed-state check. `fe1ffb19` preserves selection
and inode during repeated configuration. After a [busy inspection mount](https://github.com/Tilanux/tilanux/actions/runs/50917880073),
`b7647956` isolates the read-only probe. The writable lease pins both
mounts through dpkg exit.

**Construction.** [Archive 17490907778](https://github.com/Tilanux/tilanux/actions/runs/50921761713)
passed clean install, installed SDK and conventional upgrade from the
signed desktop baseline. 36 upgraded, one added, zero removed. Retained
account and home file without adopting the new layout. Verified signed
indexes, 39 binaries and 32 sources. [Candidate 39001](https://github.com/Tilanux/tilanux/actions/runs/50925236058)
at `cb9ae6f8` uses Debian 6.12.122-1, 983 installed and 449 Recovery
packages. Verified three signatures and 45 hashes locally, all 55 in CI.
Recovery package 1,039,114,432 bytes, SquashFS 887,562,240 bytes.

**Exit.** `3661bdb1` requires matching deployment sources. [All six jobs](https://github.com/Tilanux/tilanux/actions/runs/50927319574)
passed without skips at `3661bdb190312119bac1c344cc43885f37e6fdd2`.
Checked ZIP digests and revisions for platform 17493545142, Recovery
17493341765, installation 17493281450, interruption 17493926003 and
[Secure Boot 17494310604](https://github.com/Tilanux/tilanux/actions/runs/50927319574/artifacts/17494310604).
Both sanitizer tests passed. QEMU 10.0.13 and OVMF 2025.02 exercised
512e and 4Kn, stock kernels, initramfs, DKMS, PAM, foreign EFI isolation
and both reinstall policies. A signed APT upgrade over HTTPS preserved
the active inode. 39001 booted after cuts in unpack, configuration and
EFI copy. Verified dpkg retry, 39002 activation, autoremove and direct removal guards.
Rejected wrong, missing, read-only and full mounts, duplicate and corrupt
payloads, a third image and stale readiness. APT retired 39001 only
after 39002 recorded readiness. Offline clean reinstall retained 39002 outside the new
dpkg database until 39001 booted and verified cleanup succeeded.

Disposable keys and virtual firmware only. Physical hardware and production
signing remain unverified. No Phase 7 blocker, public release or merge.

## Phase 8 — Integrated reconstruction and cleanup · Complete · §§13–16, 18

**Closure.** `7d678c62` moves Fastfetch resources into tilanux-system.
[Old archive refused](https://github.com/Tilanux/tilanux/actions/runs/50981074783)
on the changed packaging tree. At `5308b939` the [replacement archive](https://github.com/Tilanux/tilanux/actions/runs/50981203238)
17514389714 passed clean install, signed upgrade (36 upgraded, one added,
none removed) and the independent SDK client. [Components](https://github.com/Tilanux/tilanux/actions/runs/50981204645)
reported 2,325 passes and three skips (dated icon absent, no DMA-BUF
render node, no visible kthreadd). Timing and integration labels excluded.

**Media.** `7544d89e` removes LiveImage, legacy fixtures and release workflows,
updates documentation and website source, and builds one UEFI Recovery ISO.
[Candidate 41001](https://github.com/Tilanux/tilanux/actions/runs/50983376893)
verified Debian 6.12.122, 983 installed and 449 Recovery packages, signed
inputs, six manifest tests and ISO readback. Evidence 17516331372,
roots 17515323404, [medium 17515178988](https://github.com/Tilanux/tilanux/actions/runs/50983376893/artifacts/17515178988).
ISO 3,652,950,016 bytes, SHA-256
`30f1dce5931e5129f7cd6c903fad74f54644120b3ccce5b8e64e192e5529ef04`.
Signed release.json SHA-256
`cc7d573098a7b4b982e8a95649550fe6a6f0e6fd5c84add1f635e0aeebe491d7`.

Online system.tar.zst 1,473,625,674 bytes, SHA-256
`534c2662de0b9d19028c037aa43de2181e707ecc954292e3841212c2c72644c4`.
Checked four signatures and 45 manifest digests locally, all 55 in CI.

**Verification.** `02af260f` binds OVMF to the signed medium and online
payloads. The [first run](https://github.com/Tilanux/tilanux/actions/runs/50986678476)
matched “System verified” before boot publication. `fd41b4f8` waits for
the final removal instruction. `6f68aeb7` fixes the website source table.
All seven pages passed structure and local link checks.

**Exit.** [All six jobs](https://github.com/Tilanux/tilanux/actions/runs/50989668255)
passed without skips at `fd41b4f89a1003c0955ff42eb728fce0a8cafb9b`.
ASan/UBSan and release tests passed. QEMU 10.0.13 and OVMF 2025.02
verified 512e and 4Kn, DKMS, cold boot, PAM login, lock and desktop
(platform 17519016922). Recovery 17518802609 booted the intact USB
image. Disposable observer copies covered isolation, virtual Wi-Fi,
Ethernet, utilities and damaged or ambiguous sources.
Installation 17518984497 and interruption 17519136793 exercised offline
and HTTPS preserve and clean policies, setup, identity reconciliation,
staging refusals and power cuts. Preserve kept Data and clean replaced
it. Both replaced System and retained foreign EFI and Recovery inode 131080.

[Secure Boot 17518324035](https://github.com/Tilanux/tilanux/actions/runs/50989668255/artifacts/17518324035)
used the unchanged optical ISO for MOK enrollment, offline fresh and clean
installation. Verified patched loader, rejected unenrolled loader and
altered kernel, same-disk and separate-disk BootNext, graphical handoff,
kernel and initramfs maintenance, one-shot Recovery, signed APT 41001 to
41002, interruption, readiness, retirement and reinstall cleanup.
Candidate keys, isolated HTTPS and synthetic foreign entries only.
Reproducibility, physical UEFI, graphics, Wi-Fi, screen reader coverage,
Windows, TPM and BitLocker remain unverified.
No merge, publication or Phase 9 automation.

## Phase 9 — Automated package and distribution lifecycle · Pending · §§13.3, 16.10, 18

Verify upstream monitoring, affected rebuilds, EFI patch and Recovery compatibility,
signed snapshot coherence and failure gates. Verify served identity and installation
on explicitly authorized publication.
