<!-- Copyright (c) 2026 Asaad Khan. All rights reserved. See LICENSE and NOTICE. -->
# Tilanux lifecycle execution register

Use the approved architecture (section and matrix references below) and prompt
§§8–12, 50–56, 60–68. This register records work and evidence. Only the owner
can authorize advancement. Each phase requires the preceding gate and explicit
authorization. Within a phase follow the listed dependencies. Reconcile actual
source and evidence before resuming. Stop after each gate.

**C** verified and complete · **V** implemented awaiting verification ·
**I** in progress · **B** blocked · **N** not started · **E** external
verification outstanding. Phase status applies to its tasks unless marked.
A matrix ID below is an obligation until a result is recorded.
Phases 1–4 are complete. Phase 5 is authorized and in progress. Stop at G3.

## Phase 1 — Baseline and engineering inventory · G-baseline · C

Authorized scope ends at §51 G-baseline. No new engine, kernel, trust,
storage, boot or UI implementation in this gate.

### 1.1 Source freeze and controls · C (§§1–4, 7–8, 51–52)

- Initial clean single worktree on main at `e8e86a5709300282815a9ba53d6a1563fb55a9a3`,
  tree `40f834e81ce346cf3caf22c77e1bc9bbde2646ab`, 29,914 tracked files.
  Local and remote main and platform/native-system agreed. No stash, nested
  instructions, older root mandate, Kiro tree or lifecycle implementation
  branch found. Remote phase2/desktop-precision-motion-wallpapers at
  `e13c43b8` and both supplied desktop bundle heads `41123e7f`, `fd5b7432`
  are ancestors. No replay needed. Verification branch
  `verification/live-e8e86a57` at `d10b305d` changes only smoke-test.yml.
  Preserve its verified artifact handling and distinguish direct kernel testing.
- Work on `lifecycle/reconstruction`. Control commit `92c23d78`. Explicit
  owner placement and stop procedure govern §§51–52. Both supplied files
  compared byte-for-byte. SHA-256 for prompt.md is
  `9d08637d1053bb0aef6626eb888b49ae0e1c7e7025e835a29969b04d26d8491f`,
  for the architecture `775e9b05fa4f9e823637c807456980efbd4fb5238ec28c7be921364b6f70702b`.
- Development boundary checked in Debian build.sh (component-only
  `HEAD:$dir`, declared vendor paths or project packaging siblings),
  LiveImage/build.sh (config and package inputs), website.yml (Website
  subtree), CI artifact allowlists. None selects root control files. Repeat
  on actual new roots, object closures, packages and release artifacts at G1–G7.
- Engineering baseline in Documentation/{engineering,design-rules,SDK,COPYRIGHT,
  LICENSING,PROVENANCE,UPSTREAM}.md, LICENSE, NOTICE, LICENSES and package
  copyright. Native CMake C++20, Foundation public cxx_std_20, tilanux::base
  EventLoop, Process, typed D-Bus, logging, RAII, CTest/GoogleTest and private
  bus/headless tests. Existing Qt imageformat sets 17, ComputerUse uses Cargo.
  Preserve inherited boundaries, require C++20 for original native work.
  Retain BSD/MIT/Chromium, APSL, GPL theme, WhiteSur, CC and avatar terms
  and notices. Check corresponding source and firmware grants per closure.

### 1.2 Package and consumer register · C (after 1.1, §§3–4, 15, 22, 37, 41–47)

Paths are relative to the frozen tree. Project keys resolve through
`Distribution/Debian/versions` to the exact source directory and through
`Distribution/Debian/debian/<project>/debian/{control,changelog,rules}`
to packaging. The following reconciles all 31 projects and 37 declared
binary names with the signed snapshot. Versions include the upstream version
and exact Debian build. All outputs in a row share that build. Inputs are
direct internal Build-Depends/Depends project edges from libversion.sh
(transitive closure follows these rows). Runtime relationships also include
generated shlibs, services and recommendations. A-2 covers every retained
desktop row, P-1 covers every package.

| Project | Snapshot version | Binaries | Direct inputs | Disposition and test |
|---|---|---|---|---|
| tilanux-protocols | `1.0~tree20261215205727.e444b5de-1+t83e3d8a0` | tilanux-protocols | — | Keep versioned Wayland XML for UI, WindowServer and ComputerUse. Check client compatibility. |
| tilanux-foundation | `1.0~tree20261215205727.a557bbfe-1+t4e16ee2e` | tilanux-foundation, tilanux-foundation-dev | — | Keep base, IPC, LaunchServices, paths and independent SDK. Check registry and activation (A-1). |
| tilanux-toolkit | `2.0~tree20261215205727.f8f87efc-1+t21e5be30` | tilanux-toolkit, tilanux-ui1, tilanux-ui-dev, tilanux-platform-dev | tilanux-protocols, tilanux-foundation | Keep TilanuxUI and independent CoreGraphics rendering/link contract, separate public and private SDK. Check panels, scaling and input. |
| tilanux-framework | `2.0~tree20261215205727.bc85e744-1+t63235800` | tilanux-framework, tilanux-framework-dev | tilanux-toolkit | Keep SystemServices clients, files, PDF and hardware integration. Retire host PackageKit APIs after migration (U-1, A-1). |
| qt-plugins | `1.0~tree20261215205727.8eb7b3a1-1+t685eafab` | tilanux-qt-plugins | — | Keep platform theme, scrolling and image integration. Exercise real Qt and GTK clients. |
| icons | `1.0~tree20261215205727.191c219d-1+ta22cc654` | tilanux-icon-theme | — | Keep licensed icon lookup and dated calendar. Check theme cache and attribution. |
| wallpapers | `1.0~tree20261215205727.e57bebff-1+t6ad4837c` | tilanux-wallpapers | — | Keep static, motion and avatar resources. Scope recovery subset (R-5, H-2). |
| plymouth-theme | `1.1~tree20261215205727.b6a1f6a9-1+t181015ca` | tilanux-plymouth-theme | — | Keep logo/text, prompts, animation and handoff. Remove GRUB payload and hooks (B-1, B-7). |
| tilanux-core | `1.0~tree20261215205727.efba0215-1+t2c9e536d` | tilanux-core | tilanux-toolkit, tilanux-framework | Keep Session, power, policy, notifications, folders, locales and preference owners. Move update authority, replace writable system assumptions (U-1, A-1). |
| tilanux-compositor | `1.0~tree20261215205727.7ec65dae-1+tb3432b83` | tilanux-compositor | tilanux-protocols, tilanux-toolkit, tilanux-framework | Keep WindowServer, embedded SystemUIServer, Dock, menus, GPU and lock. Remove live exemptions, restrict recovery startup (R-5, H-2). |
| tilanux-dm | `1.0~tree20261215205727.406ef6ec-1+tb50f780a` | tilanux-dm | tilanux-foundation, tilanux-compositor | Keep LoginWindow PAM/logind, greeter and splash. Separate setup from authenticated login (S-1–2). |
| file-services | `1.0~tree20261215205727.3ac487b1-1+t7ee7e242` | tilanux-file-services | tilanux-toolkit, tilanux-framework | Keep file operations and mount daemons. Check IPC permissions, documents and volumes (A-1). |
| filemanager | `1.1~tree20261215205727.7ddd17f0-1+t5e5c2a91` | tilanux-filemanager | tilanux-toolkit, tilanux-framework, file-services | Keep Files, places, desktop, launch and copy. Test read-only system, writable data and associations. |
| tilanux-ghostty-vt | `1.0.1-1.20261215205727+tdf98992e` | tilanux-ghostty-vt-dev | — | Retain pinned VT static development input. Check actual Terminal linkage. |
| terminal | `1.0~tree20261215205727.3fccf438-1+t5ae26ddf` | tilanux-terminal | tilanux-toolkit, tilanux-ghostty-vt | Keep normal terminal and alternatives. Restrict recovery authority, isolate developer tools (R-5, A-1). |
| xdg-desktop-portal-tilanux | `1.0~tree20261215205727.669cc245-1+tb38f5d0c` | xdg-desktop-portal-tilanux | tilanux-foundation | Keep user portal activation, file selection, settings, URI, capture and Flatpak behavior (A-1). |
| tilanux-release | `0.1.1.20261215205727+teb6b367b` | tilanux-release | — | Retain accurate os-release and brand. Bind to booted product identity independently of Debian version (P-2). |
| settings | `1.1~tree20261215205727.cc53a4b3-1+t024a6a3c` | tilanux-settings | tilanux-toolkit, tilanux-framework, wallpapers, tilanux-release | Replace Software Update client, add Startup Disk. Verify accounts, network, privacy, input, time, audio and display pages (B-6, U-10). |
| system-information | `1.0~tree20261215205727.8d3c503a-1+ta7477afd` | tilanux-system-information | tilanux-toolkit, tilanux-framework, settings | Show booted release, architecture, kernel, trust, deployment and rollback, distinct from staged (U-10). |
| system-monitor | `1.0~tree20261215205727.318b9138-1+te420999c` | tilanux-system-monitor | tilanux-toolkit, tilanux-framework | Keep Activity Monitor and truthful process, CPU, memory, disk and GPU readings under new mounts. |
| disk-utility | `1.0~tree20261215205727.ee92eace-1+t23eb72a9` | tilanux-disk-utility | tilanux-toolkit | Keep UDisks2 UI and operations. Enforce shared role, source and transaction guards (I-3–6, R-4). |
| clock | `1.0~tree20261215205727.05e06687-1+t3faae21e` | tilanux-clock | tilanux-toolkit | Keep alarms, time zones, preferences and activation across transitions. |
| text-editor | `1.0~tree20261215205727.7b573f10-1+t5179dad4` | tilanux-text-editor | tilanux-toolkit | Keep document handoff, encoding, save, panels and preferences. |
| video-player | `1.0~tree20261215205727.55984b4c-1+t4529b3cd` | tilanux-video-player | tilanux-toolkit | Keep codecs, acceleration, associations, playback controls and settings (H-2). |
| calendar | `1.0~tree20261215205727.44037812-1+t6a5805e3` | tilanux-calendar | tilanux-toolkit | Preserve calendar data, dates, locale, shortcuts and preferences. |
| calculator | `1.0~tree20261215205727.b97a563b-1+tf16dad56` | tilanux-calculator | tilanux-toolkit | Preserve calculations, history behavior, keyboard and preferences. |
| preview | `1.0~tree20261215205727.71502177-1+t48ac26fe` | tilanux-preview | tilanux-toolkit, tilanux-framework | Keep PDFium rendering, documents, image handling, associations and GPU lifetime. |
| tilanux-computer-use | `1.0~tree20261215205727.fd13d4d5-1+t0938bc32` | tilanux-computer-use | tilanux-protocols, tilanux-compositor | Preserve optional operation and compositor consent/stop/input priority. Exclude from recovery, setup and privileged confirmations. |
| tilanux-installer | `1.1~tree20261215205727.808e6839-1+te51fff63` | tilanux-installer | tilanux-toolkit, tilanux-release | Replace live lifecycle, move to recovery only. Retain tested native and parsing primitives (I-1–7). |
| tilanux-archive-keyring | `1.1.20261215205727+tcb038327` | tilanux-archive-keyring | — | Keep signed construction trust and rotation separate from release and EFI trust (P-2). |
| tilanux-desktop | `1.3.20261215205727+tcb806874` | tilanux-desktop, tilanux-system | tilanux-foundation, tilanux-toolkit, tilanux-framework, qt-plugins, icons, wallpapers, plymouth-theme, tilanux-core, tilanux-dm, file-services, filemanager, terminal, xdg-desktop-portal-tilanux, settings, system-information, system-monitor, disk-utility, clock, text-editor, video-player, calendar, calculator, preview, tilanux-compositor, tilanux-release, tilanux-archive-keyring | Preserve old transition for legacy clients. Split managed compositions, retire host mutators, resolve removable recommendations (P-1, M-2). |

**Build and publication** (§§18, 23–26, 47). Protocols, five development
packages and both transition binaries are absent from the 29 live binaries.
Only the installer drops out of those 29 on installation. The system
metapackage pins internal dependencies at build time. Firefox ESR and
ComputerUse are explicit ISO additions but removable recommendations.
Preserve that choice pending a tested classification. No store in the image.

- Debian/debian/{preflight.sh,libversion.sh,fingerprint.sh,build.sh} check
  metadata, topologically order projects, fingerprint source, packaging,
  toolchain and dependency versions, reuse or rebuild. Keep control edges
  distinct from runtime services. Developer/Tools/build.sh constructs a
  selected closure, installs into /usr, writes locale and time settings and
  runs headless tests. Confine it, build-released.sh, build-deps.sh and
  install-packages.sh to build/developer environments. Retain independent
  consumer compilation, rendering and non-graphical link checks.
- TilanuxUI/scripts/fetch-skia.sh pins `ea1e651d7a105f5ca327dfd65d28957957279e2e`,
  SystemServices/scripts/fetch-pdfium.sh pins `99da130a26ad610843d041a509efd8ea68cc05b7`
  plus build/Dragonbox/fast_float revisions. tilanux-ghostty-vt/{upstream,zig}
  pins signed VT 1.0.1, dependencies and Zig 0.17.1. Preserve verification,
  notices and caches. Correct stale titanium paths in ThirdParty/README.md
  and ignore patterns during closure.
- .github/workflows/components.yml runs on filtered main pushes, PRs and
  dispatch. Preserve preflight, branding, CTest and Skia/compiler caches.
  build.yml on main or manual dispatch plans, restores/builds, assembles
  with publish.sh and signs the construction archive, checks committed
  keyring, installs/reinstates, tests SDK and upgrade, deploys to Tilanux/apt,
  publishes attested snapshot and verifies public bytes. Snapshot has write
  permissions. Never manually dispatch this publishing path for candidates.
  Preserve immutable pool and stale rejection in verify (expected InRelease,
  manifest, Packages.xz, gpgv, snapshot, source revision and product version).
  Active trixie-nightly source uses Signed-By. Both committed .gpg copies
  have SHA-256 `124f8f36b44140fa169a9af0fb0d0f469985ae1f6d2eb9a60d6b01652bc8ffa3`.
  These checks establish construction identity only.
- live-iso.yml consumes the selected signed build run or remote override on
  dispatch or a marked successful main build. Replace its live assumptions
  while retaining revision, installed-version, PAM, branding, source leak,
  checksums and provenance checks. release.yml dispatch has contents write
  and publishes legacy ISOs. Keep disabled for candidate use. Replace
  smoke-test.yml GRUB extraction and direct kernel evidence for new gates.
  website.yml publishes only Website on matching main changes or dispatch.
  Reconcile README, Documentation/{architecture,building,engineering,SDK}.md,
  Distribution/{Debian,LiveImage} docs and Website/{install,download,licensing}
  only against verified behavior. Keep historical licenses and migration
  references separate from active dependencies.

**Legacy paths and consumers** (§§19–22, 27–33, 37, 41–46). Source paths
below use Distribution, System/Library, its CoreServices and Frameworks,
and System/Applications as roots.

| Current producer → consumer and boundary | Disposition and evidence required |
|---|---|
| LiveImage/build.sh → live-build, trixie main/contrib/non-free-firmware, hybrid AMD64 BIOS/EFI, arm64 EFI condition, config/archives, config/bootloaders/{grub-pc,isolinux}, package-lists/bootloader{,-bios}.list.binary, desktop and firmware lists | Retire after dual media validation. Check Syslinux, ISOLINUX, GRUB, os-prober and all live dependencies including generated media and hooks (B-1–7). Preserve architecture-correct conditions without promising ARM hardware. |
| Generic linux-image-amd64 and 6.12.121+deb13-amd64 (6.12.121-1), initramfs-tools 0.148.4, systemd 257.13-1~deb13u1, Plymouth 24.004.60-5, AMD microcode 3.20250311.1, Intel 3.20260925.1~deb13u1 | Replace generic selection with approved stream and matching modules. Preserve AMD/Intel/NVIDIA graphics and GSP, SOF, Broadcom, Realtek, Atheros, MediaTek, Marvell, TI, Intel wireless, Bluetooth and other firmware in manifest. Check installer-style firmware downloads and redistribution. Preserve Mesa/VA, AV1/GStreamer, PipeWire, input/IME, Xwayland, fonts, power, zram, mobile and removable media support (K-1–2, H-2). |
| LiveImage/config/hooks/normal 0100 enables DM, 0110 shadows fcitx entries in /usr/local, 0120 restores APT recommends, 0130 edits GRUB, 0140 repairs os-release link, 0200 copies boot theme. includes.chroot supplies fastfetch resources and live/config/0086–0087 | Compose correct unit, IME visibility, identity and resources directly. Remove boot and APT edits, live user, overlay autologin, tilanux-auth and tilanux-dm PAM exceptions and power overrides. Verify normal authentication and sleep (B-7, A-2). |
| Boot/Plymouth/{tilanux-logo,tilanux-text,grub,defaults} → plymouth-theme/debian/install, postinst sets theme and updates initramfs/GRUB, prerm resets theme, **postrm** updates initramfs/GRUB | Actual removal hook invoking update-grub is postrm. Remove all GRUB payload and calls. Preserve original metallic mark, black background, text fallback, real activity, unlock and LoginWindow/daemon/Daemon.cpp deactivate/retain-splash sequence (B-1, K-2). |
| LoginWindow/data/tilanux-dm.service → PAM/logind greeter and user VT → Services/Session/session/{Application,ProcessManager,AutostartEntries,Power}.cpp → compositor, polkit agent, AppRuntime, tilanux-services and Files. WindowServer/src/{core/CompositorShell,session/SessionController}.cpp check /run/live/medium for password and lock | Remove both exemptions. Preserve ordinary login, lock, authorized autologin policy, application handoff, logout, power and restart. Do not launch this desktop graph for recovery or setup (S-1–2, A-2). |
| WindowServer/SystemUIServer/shell/{menubar,controlcenter,secrets,wallpaper} → MenuBarWindow, AppMenusModel, WirelessStatus, Battery, NetworkSecretAgent, NetworkDialogs, PowerActions, SessionServices, WallpaperCache, BarBackdrop, MotionDecoder | Share native menu, NetworkManager, keyboard, power and blur primitives. Decouple restricted commands from normal session bus dependencies and motion playback. Preserve Dock, Launchpad and wallpaper in normal use (R-5, H-2). |
| Installer/data desktop entries → src/Main.cpp --autostart, Pages, PartitionPage, InstallerWindow, Backend → org.tilanux.Installer. daemon/tilanux-installer.service.in checks live path. InstallerService checks options, sender polkit and rechecks before worker. Policy permits active callers. KeepAwake holds inhibitor | Remove autostart, Try, account step, session reboot dependency, old permission model and path-based eligibility. Reuse UI, translations, validation, typed messages and tested inhibitor patterns. Bind new recovery-only jobs to verified caller, source and immutable confirmed plan (I-4–5). |
| Installer/common/Partitioning and daemon/{Disks,Layout,Plan,InstallJob} → sysfs exclusion, sfdisk/lsblk, GPT erase or manual partitions, BIOS or ESP, swap and configurable mounts. DiskUtility/src/udisks/{System,Guard,Model,Operations} separately probes mountinfo, swaps, sysfs and /run/live | Keep proven parsing and UDisks2 actions. Replace generic roles, single source exclusion, path tests, broad releaseDisk swapoff/unmount and lazy cleanup with shared topology, identity, locking and managed-volume protection. Exercise real guards and retain meaningful PlanTest, DisksTest, PartitioningTest and SystemTest coverage (I-3–7, R-4). |
| InstallJob extracts squashfs, chroots, writes fstab, locale, machine ID, copies NetworkManager profiles, creates user and avatar, purges live packages, installs medium packages via trusted=yes, grub-install as debian or i386-pc, os-prober, update-grub and update-initramfs | Retire executor and its live path/test assumptions after migration. Keep diagnostic value and identity validation. Use one authenticated deployment path and separate setup. Confirm no old package source, boot hook or credential copying in new roots (B-7, I-1–2, S-1). |
| SystemSettings/src/pages/softwareupdate/{SoftwareUpdate,SoftwareUpdatePage} watches PackageKit and calls org.tilanux.Services.SoftwareUpdate → Session/tilanux-services/softwareupdate/SoftwareUpdate.cpp → SystemServices/SystemConfiguration/packagekit/{Updates,Transaction} refreshes, lists and updates packages | Migrate page, tests, session notifications and restart to one system authority. Migrate applicable preferences from services.conf. LastCheck and RestartBoot cannot establish acceptance (U-1–10). |
| Files/{app/Application,core/Launcher,model/FolderModel} and Session/ApplicationRuntime/{Main,AppRuntime} → tilanux-services/bundlerunner/{BundleRunner,InstallDialog} offers tilanux-reef via packagekit/Installer Resolve, RefreshCache, InstallPackages | Reef absent from the 31-project manifest. Remove host acquisition and preserve legitimate bundle launching. PackageKitClient also builds Catalog and Operation (install, file install, update, remove, simulate), with no other direct in-tree production callers found. Migrate or explicitly retire exposed APIs and tests. Remove packagekit dependency from **both** tilanux-core and tilanux-system and live list. DockModel's tilanux-debinstaller ID is a reference, no matching package or active .deb association found (A-1). |

**State and write ownership** (§§13–17, 34–41). These are migration
constraints on the current writers. Revalidate concrete schemas against
each future composition and every supported skipped-release transition.
Initialize missing state idempotently, preserve ownership, bound cleanup
to owned resources and block incompatible activation.

| Paths and initializer or writer | Lifetime, compatibility and cleanup check |
|---|---|
| /usr, /boot, ESP, modules, firmware, /usr/lib/os-release, /etc/os-release. tilanux-release preinst diverts Debian identity, postrm restores. tilanux-system.triggers activates update-initramfs. | Release-specific, signed after all generation. Preserve matching dpkg status, diversion and diagnostics per deployment. Never regenerate on client or delete reachable versions. Verify package identity after rollback (P-1–2, U-5). |
| /etc/alternatives, /var/lib/dpkg/{alternatives,triggers}, /etc/ld.so.cache, /usr/share/{applications,mime,icons}, fonts and locales. terminal and tilanux-core postinst/prerm manage x-terminal-emulator and x-session-manager | Generate matching defaults, links and caches at composition. Review debhelper, ldconfig, MIME, desktop, font, icon, glib, initramfs and kernel triggers. Session/locales/LocalesService and tilanux-locales.service.in currently allow localedef writes to /usr/lib/locale and /etc/locale.gen. Resolve generation before read-only activation and exercise language changes (S-1, A-2). |
| /etc/{fstab,hostname,hosts,localtime,default,locale.gen,machine-id}, /var/lib/dbus/machine-id, host keys, PAM, sudo, polkit, systemd, udev, AppArmor, XDG and modprobe defaults | Separate versioned policy from authorized machine configuration. Fresh identity per install, preserve secrets and machine identity across transitions. Verify merge and security changes. No blanket /etc restore (U-9). |
| passwd, shadow, group, gshadow, AccountsService users/icons, home IDs, PAM and fprint. Installer currently uses useradd/chpasswd. Settings accounts/PasswordChanger and SystemConfiguration/accounts change credentials | First administrator belongs to setup. Protect stable identities and current credential changes across bootable versions, including group changes, avatars and encrypted unlock. Keep inaccessible to unauthorized recovery (S-2, U-9). |
| tilanux-dm postinst creates system greeter and /var/lib/tilanux-dm. LoginWindow/daemon/Config.h loads /etc/tilanux-dm.conf, state.conf and backgrounds. Session/privacy unit and udev use /var/lib/tilanux-privacy/*-off | Recreate missing service directories with correct owner, preserve compatible greeter state and privacy controls. /run/tilanux-dm sockets and markers expire each boot. No cloned autologin (A-2). |
| NetworkManager /etc/NetworkManager/system-connections and /var/lib/NetworkManager, Bluetooth /var/lib/bluetooth, timedate, power, ALSA, modem and device services | Keep protected device pairings, connection profiles, clock and hardware settings under service ownership. Reconcile formats before rollback. Recovery uses independent networking. libcups2t64 present without cups daemon in fixture. Classify queues if added (R-5, U-9, H-2). |
| /home, XDG config/data/state, ~/.config/tilanux/{compositor.conf,display.json,shell.conf,services.conf,filemanager.conf}, per-app settings, mimeapps.list, xdg-terminals.list, portals, GTK, font and IME settings | Retain user files, preferences, keyrings and associations. Respect single writer and D-Bus setters from Documentation/architecture.md. Verify app-level readback and file metadata. Only regenerate disposable XDG, shader, thumbnail and font caches (A-1–2, U-9). |
| tilanux-core postinst creates /Applications root:sudo 2775 with sudo default ACL and /Volumes root:root 1777. Session/ApplicationFolders and SystemServices/DocumentServices/Files/ApplicationsFolder authorize staging/publication. FileServices mounts and Disk Utility handle media | Persist bundles, ACLs and ~/Applications. Clean only owned abandoned staging. /Volumes contents and /run/user mounts are runtime resources. Never import mounted data. Check privileged search path isolation (A-1, P-3). |
| Foundation/LaunchServices/base/{ApplicationBundle,ApplicationRegistry,AppLauncher}, Foundation/base/Paths, AppRuntime, desktop entries, Flatpak system/user installations, exports, ~/.var/app, /usr/local, portable and isolated apps | Preserve XDG, Flatpak exports, shared and user registry discovery, launch and updates. Keep Flathub remotes, Firefox policies and portals working. Restrict local overrides and isolated package databases. No global privileged plugin or binary lookup from writable roots (A-1). |
| /etc/apt/sources.list.d/tilanux.sources, Debian sources, apt-daily and upgrade scheduling, PackageKit, dpkg database, /var/lib/apt, /var/cache/apt | Legacy and build clients retain APT. Eliminate active managed-host installs, timers, hooks, associations and unattended upgrades. Keep read-only package data exact. No unattended-upgrades package in fixture (U-2, M-2). |
| /var/log, journal, coredumps, installer logs, /var/cache, /tmp, /run, swaps and future staging | Protected bounded diagnostics, versioned job and boot evidence, reclaim only owned caches and unreachable objects. Volatile sockets, inhibitors, locks and mounts are recreated and released. Never persist cleartext secrets (U-6–10, P-3). |

### 1.3 Historical evidence and reproducible installation · C (after 1.1–2, §§42–44, 47–51)

Verified GitHub run identities, conclusions, job logs and artifact metadata.
All historical source references below are the frozen main revision except
the explicitly named smoke branch. No publication job was dispatched.

| Actions evidence | Actual scope |
|---|---|
| [Components 49645859663](https://github.com/Tilanux/tilanux/actions/runs/49645859663) | 34 CTest summaries, 2,364 entries, 2,359 passed, 5 skipped, 0 failed. Headless component selection excludes separate timing/external suites. |
| [Build packages 49645859647](https://github.com/Tilanux/tilanux/actions/runs/49645859647) | Plan, build, signed repository 16934453831, clean install, removal/reinstatement, independent installed SDK and dependency closure, upgrade from packages-20261215191423, deploy, snapshot packages-20261215205854 and public APT checks succeeded. Public Tilanux/apt commit `a9c8715d9180b9c1ecce8b5915306dc30121434a`, InRelease SHA-256 `0e2f54879ea85a14043d08da09b23f79556d5ae9302e3fd7a3a65e51d4039e22`, matching index, manifest, signature and revision observed. This upgrade tests packages, not disk migration. |
| [Live ISO 49658254201](https://github.com/Tilanux/tilanux/actions/runs/49658254201) | Successful explicit test build from that signed repository. Automatic run 49658205383 skipped. Tilanux-live-test-e8e86a57-amd64.iso 16935837007, 1,691,189,248 bytes, SHA-256 `d1596fabcab046c1e955f15ddf0cd7e349a4cc9fd225732bec920d981b55c3c3`. Checked SHA256SUMS 16936033106, PROVENANCE.txt 16936171532 and .packages 16936697414 against artifact digests, source, build and project versions. |
| [Smoke 49722849241](https://github.com/Tilanux/tilanux/actions/runs/49722849241) | Verification branch `d10b305d` consumed that image. Live identity, display manager, nonuniform 1280×800 framebuffer and serial poweroff passed via direct kernel. No installer or firmware assurance. |
| [Legacy install 49763205041](https://github.com/Tilanux/tilanux/actions/runs/49763205041) and [repeat 49764245245](https://github.com/Tilanux/tilanux/actions/runs/49764245245) | New read-only-permission Actions fixture at `d6e84da7` and `c6adc0fd`. Both completed. Compared actual disk inventories. [Second inventory](https://github.com/Tilanux/tilanux/actions/runs/49764245245/artifacts/16980834946) includes exact upstream source and binary versions, dependency edges, layout, EFI listing, fstab and identity. |

Skipped baseline cases and carry-forward checks from test source and logs

- ControlsTest.CalendarIconShowsTheDate needs a dated icon theme. Exercise
  installed theme at A-2.
- FilesTest.CopyThatCannotFitFailsBeforeWriting needs a suitable limited
  runtime filesystem and larger source space. Exercise no-partial-write
  behavior at A-2 with constrained space.
- ScreenRecorderEncoderTest.ReplacedBuffersLoseTheirImports needs supported
  DMA-BUF allocation/conversion. Recheck import lifetime at H-2.
- SessionTest.CurrentDirBehindAProgramOfAnotherUser requires ssh-agent.
  Test cross-user Terminal path handling at A-2.
- SignalTest.RejectForeignProcess needs non-root and visible kthreadd.
  Check foreign process protection at A-2.

**Reproduction.** Re-run the legacy installation Actions job with the
frozen inputs. .github/workflows/legacy-fixture.yml triggers on the
dedicated branch for its own changes and .github/legacy only. Use its
[retained test inputs](https://github.com/Tilanux/tilanux/actions/runs/49764245245/artifacts/16982551551)
or original IDs, validating both inner digests. Original artifacts expire
2026-12-29. The retained copy and second inventory expire 2027-03-16 UTC.
Recheck retention before migration. If unavailable, recover identical
verified inputs or independently verify a baseline package reconstruction
under §44. Never silently substitute latest.

- .github/legacy/fixture.sh uses a temporary optical copy with serial
  observation and .github/legacy/install.py added. Original squashfs,
  installer and package pool are the source. QEMU q35, 4 GiB, two CPUs,
  private OVMF variables, no NIC, a blank 24 GiB virtio target with
  fixture serial. Guest checks EFI, medium, serial, size and no partitions
  before calling the shipped system bus installer with a synthetic user
  and random in-memory password. Original installer and policy unchanged.
- After guest shutdown the job reads the closed file with sfdisk, mtools and debugfs.
  Both runs found GPT, 512 MiB ESP, EFI/debian and EFI/BOOT, GRUB and shim,
  ext4 root, UUID mounts, fixture account, active archive, PackageKit,
  matching 6.12.121+deb13-amd64 GRUB configuration and Tilanux 0.1.1.
  Live list SHA-256 `78269b729de05c26c0393561cab7a08a574b517390793e56f1f1e008a3363a02`
  (964 packages). Installed `ac25e08eb1edff223ad6ac81fff3a426dc7e2d12cd607bb9b760fa31860d4879`
  (960). Removed live-boot, live-boot-initramfs-tools, live-config,
  live-config-systemd, live-tools and tilanux-installer. Added grub-efi-amd64
  2.12-9+deb13u4 and ucf 3.0052. Remaining 28 platform binaries match.
  Reproduced package state, with fresh identifiers per disk.
- Second run indexed 960 dependency rows, 510 maintainer script hashes,
  2,426 script references, 634 trigger lines, 1,984 owned paths and 773
  service/tmpfiles references. Confirmed generated icon-cache and unit
  hooks, apt-daily timers, 20packagekit, packagekit-offline-update.service
  in system-update.target.wants, pk-debconf-helper, kernel GRUB hooks,
  b43 installer firmware paths and initramfs triggers beyond Tilanux
  (udev, storage, busybox, kmod). Include systemd-localed's /usr/lib/locale
  permission alongside Tilanux locales. Classify AccountsService, bluetooth,
  upower, power-profiles, backlight/rfkill, linger, timesync, pstore,
  coredump and tmpfiles machine-id link when composing new roots.
  These are static ownership and reference records. Presence does not
  imply activation or prove every dynamic write. Trace generated and runtime
  writes in the actual new compositions at G1, G2 and G4.
- This fixture verifies the legacy installer service and disk contents.
  No standalone installed-disk boot, UI interaction, Secure Boot, migration
  or new lifecycle claim. Keep G6 populated user, prior upgrade and foreign
  EFI fixtures separate. Prior owner desktop testing is historical evidence
  only. No physical storage or host boot changes.

### 1.4 Baseline exit and prerequisites · C (after 1.1–3, §§5, 10–12, 51, 57)

Frozen tree, graph, protected components, mutation and state register,
historical CI and reproducible old installation satisfy G-baseline. Compared all 31 rows with libversion.sh ordering and 65 direct internal
edges, checked all 37 binary declarations against control files and both
installed package lists, and matched all 45 §49 IDs to later work. The
authored changes pass Git whitespace checks. The supplied architecture
retains its original Markdown line breaks and final blank line by design.
No unresolved Phase 1 blocker at handoff.

G0 needs a controlled trixie package and kernel matrix, isolated test signing,
OVMF test trust and private variables, disposable GPT disks and corruption
fixtures, two distinct signed minimal closures, serial/journal and identity
capture, and resource measurements. No production trust, engine choice, root
selection, filesystem, capacity, encryption, optional app distribution or
legacy migration eligibility is inferred from this audit.

## Verification rules for all subsequent phases (§§7–9, 47–50, 55–57)

Gate IDs below refer to every condition of §49. Require source and consumer
review, observable tests and actual artifacts. Use Actions on trixie. Run
targeted diagnostics, sanitizers where supported, units, actual services,
typed IPC and filesystem integration before costly cross-layer verification.
Cover parser and arithmetic limits, transition legality, authorization,
retry, retention and shutdown. Use separate disposable disks, isolated
OVMF variables and test keys. Attach actual devices and media without
direct kernel boot. Restart from the same disk, ESP and variables after
fault injection. Assert both expected changes and absence of unintended
writes, including unchanged active bytes before commit, foreign partitions,
personal files, credential privacy and continued known-good or recovery
access. No shipping bypass, mock acceptance or timer-only success.

For each result retain source SHA, artifact and manifest digests, run link,
scenario, exit status, serial, journal, guest identity, engine state,
layout/EFI checks, screenshots and actual UI interactions as applicable.
Use synthetic data, redact secrets and preserve failure evidence. Record
skips with reason, risk and outstanding check. Diagnose, fix and rerun
affected gates. Never count a skipped test as success. Measure Actions
space, time, transfer, compression and retention. Keep development controls
out of every payload and isolate signing and promotion.

## Phase 2 — Binding architecture validation · G0 · C

Requires G-baseline and owner authorization. Prototype only (§§5–6, 9–17,
19–21, 24–25, 34, 48–51, 56–57).

- **2.1** Pin real trixie tools, sources, flags and kernel configuration.
  Inspect OSTree signatures, composefs/fs-verity and prepare-root, crypto,
  stub, ukify, boot counting, shim and discovery. Write threat model for
  firmware, release/channel, verified tree, local authority, encryption,
  data and physical control. Establish exact signed manifest location,
  permitted arguments, identity mapping and boot-attempt state. Test a
  generic signed UKI on differing disks, ambiguity, clones, removable and
  encrypted profiles. No machine signing or trust in mutable selectors.
- **2.2** After 2.1, **G0-1**. Build two genuinely distinct signed minimal
  deployments with matching kernel, initramfs, microcode, modules, markers
  and digests. Install A on GPT with ESP, one pool and independent recovery.
  Boot via OVMF, systemd-boot, UKI and authenticated tree with ordinary
  UEFI and isolated Secure Boot trust. Stage and boot exact B. Reject
  untrusted EFI, altered metadata, content, root, init, argument and
  deployment mismatches. Prove runtime integrity beyond read-only mounts.
- **2.3** After 2.2, **G0-2**. Import complete closure offline, stage
  source-bound upstream delta, recover missing objects, compare target
  and bytes, refuse partial activation. Boot recovery without viable main
  and reinstall offline. Verify protected /usr, boot-specific dpkg and
  /etc merge, shared /var, home, applications, UID and changed credentials
  after compatible migration and rollback.
- **2.4** After 2.2–3, **G0-3**. Force early, late and hung trials, cut
  power before and after finalization, ESP and selection writes. Prove
  bounded retries, reason and actual matching A or explicit recovery.
  Measure full/import/staged/rollback space, FAT headroom, replacement
  recovery capacity, delta traffic, restart and watchdog budgets.
- **Exit** Record decision, dependencies, manifests, failed experiments,
  boot IDs and digests with CI proof. Start with OSTree/ext4. Require
  demonstrated need for Btrfs. Evaluate systemd-sysupdate only if the
  preferred engine fails and against identical criteria. Select one engine,
  filesystem and maintainable authenticated boot contract or block G1.

### 2.1 Test profile and decision evidence

Authorized by the owner after 5ba876d9. Rechecked main, the supplied file
hashes, the legacy fixture code, the successful second job and both retained
artifacts. Only .github/g0 and .github/workflows/g0.yml participate in the
spike. The workflow runs on path-filtered reconstruction pushes, reads
contents, uses no production credentials and exports evidence only. No
product, deployment channel or publishing path consumes it.

- Stock trixie ostree 2025.2-1 reports ex-fsverity and GPGME without
  composefs or sign-ed25519. Debian rules disable composefs. No assumption
  that config alone enables this. Inspected upstream 2025.2 configure,
  src/libotcore, switchroot/ostree-prepare-root.c, repo verity/checkout,
  sysroot deployment, sign and static delta sources. Use the same unmodified
  upstream source with composefs, libsodium Ed25519, libmount and systemd.
  No FUSE hardlink helper, SELinux, in-engine HTTP or GPG required here.
  Use the Debian pool .dsc SHA-256 values in tools.sh for ostree 2025.2
  (LGPL-2+ and LGPL-2.1+, retain bundled notices) and composefs 1.0.8
  (dual GPL-2.0-or-later or Apache-2.0 library). No copied source or
  patches. Track upstream for both, including experimental signed composefs
  support. Preserve exact source and license records at G1 before shipping.
- trixie-slim by digest, signed APT indexes, pinned amd64 6.12.117-1
  and security 6.12.121-1, AMD microcode 3.20250311.1, systemd-boot,
  stub and ukify 257.13-1~deb13u1. Test the modular EFI, virtio, loop,
  ext4, EROFS and overlay drivers and built-in fs-verity and SHA-256.
  Evidence includes kernel configs, input hashes, actual source and tool
  versions, module and PE section digests. Minimal VM hardware subset,
  no claim of microcode application on physical CPUs or full desktop closure.
- Controlled q35 OVMF with fresh private variables. Disposable test cert
  only in PK, KEK and db, separate release RSA/SHA-256, OSTree Ed25519
  and TLS identities generated per job. Only public trust on clients.
  Firmware checks signed systemd-boot and UKIs. No shim reliance or implied
  Debian/Microsoft trust. Production requires owner-controlled enrollment
  of an approved public db cert alongside existing trust where permitted,
  protected signing, rotation and revocation tests. Unsupported firmware
  remains outside that profile. No automatic disablement. Ordinary UEFI
  offers software checks but no hardware anchor. A physical attacker can
  destroy data or replace unprotected machine state. Neither Secure Boot
  nor verity provides confidentiality or protects mutable account data.
  No encryption feature offered at G0. Fail closed on non-ext4 pools.
- The signed normal UKI supplies a fixed command line, commit and verification
  key. /proc/cmdline must match byte-for-byte. LoaderDevicePartUUID selects
  the unique matching virtio GPT ESP in this fixture. Only a sibling pool
  is eligible. /ostree/g0-<commit> locates a machine-specific deployment
  instance. Resolve its canonical path under the fixed stateroot, check the
  commit object SHA-256, then require upstream prepare-root signature and
  signed composefs digest validation. The link, BLS entry and EFI variables
  carry no authority to authenticate content. System policy and tools are
  in the verified tree or UKI, never sourced from writable /etc or /var.
  No support for hostile firmware, live privileged writers or rollback
  resistance against a physical disk replacement. Signed older releases
  may remain bootable for explicit local rollback. Channel sequence,
  rotation, freshness and machine authorization remain separate gates.

### G0 experiment log

Run IDs below are under [Actions](https://github.com/Tilanux/tilanux/actions).
Failures block their corresponding check until a corrected run passes.

| Run | Observation and disposition |
|---|---|
| 49771242881 | Stock capabilities and both kernel configurations captured. Configure required Bison. Added it and removed the unrecognized grub2 option. |
| 49771674424 | Default rofiles-fuse build needs FUSE. Omitted this unused helper. |
| 49771946190 | Rebuilt features and manager signature passed. Resolve blkid through PATH for the builder. |
| 49772440829 | Filter multi-executable ldd headings from library paths. |
| 49772696812 | Full and incremental imports and checks passed. Recovery kernel lacked the modular efivarfs driver in its initrd. Included it and the required NLS modules. |
| 49773353325 | Uppercase firmware GUID vs lowercase libblkid text and an attributes byte in place of SecureBoot. Match GUIDs case-insensitively and extract the byte following the EFI attribute header. |
| 49773816206 | Secure Boot=1 and recovery signatures confirmed. libglnx glnx_open_anonymous_tmpfile defaults to /var/tmp. Set TMPDIR to bounded tmpfs in the minimal guest. |
| 49774333725 | A installed and verified mount succeeded. The minimal root lacked the standard /ostree → sysroot/ostree link for ostree admin status. Added it and assert the booted deployment in status. |
| 49774934669 | Verified A marker, module tree, kernel metadata and protected /usr. mkdir through dangling /home and /Applications failed. Initialize the stateroot directories before using either link. |
| 49775379530 | 40 scenarios passed through both update paths, blessing, rollback, negative deliveries, bounded failure and all six power cuts. Ordinary OVMF_CODE_4M.fd stopped at the EFI state read before reporting a byte. Use the same Secure Boot capable firmware with fresh unenrolled VARs and require an explicit zero for this test. |
| 49776306706 | Explicit SecureBoot=0, changed ESP ID, clone refusal, ignored override and offline local redeployment passed. The unauthorized PE was denied with Access denied at image_start. The harness expected a different error string. Match this exact file and denial and check both signing identities. |

### 2.2–4 Firmware, deployment and recovery evidence

**Decision.** OSTree with signed composefs on one ext4 pool with verity
enabled, a FAT32 ESP and independent ext4 recovery meets the headless G0
contract. No reason to switch to Btrfs, add snapshots or evaluate another
engine. The only provisioning done by the host fixture is on regular sparse
files. Real GPT and filesystems preexist guest install. Firmware uses the
removable EFI/BOOT/BOOTX64.EFI path on these private disks. No shared-ESP
write policy, physical USB/optical, arbitrary disks or on-device key enrollment
is established by this test.

- **G0-1.** .github/g0/{tools.sh,compose.sh,media.sh} produce the minimal
  commits and UKIs. Both carry the same verified tool closure but different
  Debian kernels, modules, dpkg kernel records, defaults and release markers.
  Verified PE .linux against deployment vmlinuz, .initrd, .ucode and
  command line against inputs and EFI signatures against test trust.
  The signed external A.release and B.release in transport, alongside .sig,
  bind identity, source SHA, endpoint commits and file hashes. Recovery
  retains A.release, signature, full compressed A closure, boot manager,
  normal and recovery UKIs at its filesystem root. B metadata binds both
  transports to the same commit. Per-run trust prevents cross-job inputs.
  No signed transport data is evaluated as shell code.
- .github/g0/{Select.cpp,init} check loader, BLS role, ESP and exact signed
  root policy. systemd-stub ignores injected init/root/ostree arguments
  under Secure Boot. Same signed A boots under another GPT ESP UUID and
  refuses a duplicate. Neither a UKI signed by a non-db test identity nor
  a trusted A substituted under the B entry reaches trusted userspace.
  An actual LUKS2 fixture is refused. R boots without using that pool.
  Normal startup invokes upstream ostree-prepare-root in signed mode.
  SHA-256 module tree, running ABI, virtio_blk vermagic, dpkg-query,
  release, mount, active ostree admin status and denied /usr write all
  checked after switch_root. A different verity-enabled backing file under
  B yields EIO on read, not just a write failure.
- **G0-2.** .github/g0/transaction is a serial-controlled CI test only.
  Install and reinstall A with no NIC using upstream inline static delta
  from empty, verify signed commit and fsck, deploy and retain via OSTree.
  Original disk boots with media detached. Removing its A locator breaks
  normal discovery. Independent local R verifies the retained payload and
  redeploys A as .1 without formatting. Document, shared app, UID/GID,
  default ACL, credential and admin edit survive. The test harness points the
  loader back to normal. This proves offline deployment and
  independence, not the G3 installer, authorization or UI.
- Download signed B metadata, UKI and A→B delta over verified test HTTPS
  from A. Check actual source before transfer and final signed commit
  before deployment. A second path detects a missing busybox object via
  fsck on an isolated base copy, downloads full B and imports it into the
  intact pool. Independently import full B into an empty repo and compare
  with incremental. Truncated metadata and payload rejected before deploy,
  A boots again. A remains running through staging. B receives the local
  /etc edit and new default. Shared /var holds the protected credential,
  personal data, /Applications and a compatible additive schema change.
  A after accepted B still sees the new credential digest and added data
  with its own old default and packages. Synthetic account hashes only,
  no proof of PAM/session flows or arbitrary schema compatibility.
- **G0-3.** UKIs under EFI/Tilanux, loader/entries type 1 with common
  sort-key and versions 2 (B), 1 (A), 0 (R). Publish the counted entry
  last after flushed UKI and deployment. Two attempts in tilanux-b+2.conf.
  Verify real systemd-bless-boot good rename after identity and state checks
  and a second accepted B boot. On wrong deployment, late incompatible
  schema, hung guest (i6300esb watchdog) and backing object substitution,
  two B attempts reach +0-2, then the default boots exact A. Check persistent
  reason (exhaustion for early failure) and A state. No counter reset by
  the harness. QEMU exits at shutdown/reset and CI cold-starts the same
  disk and variables. Snapshots restore independent cases only.
- .github/g0/validate.py kills QEMU on either side of deployment, UKI
  write and publication. Each pre-publication case boots A, post-publication
  boots B. These are flush boundaries. Sector tearing, device loss, hangs
  on real hardware, write interruption within each operation, manager
  update and production health integration still require later gates.

### G0 acceptance · C

[Actions 49776953051](https://github.com/Tilanux/tilanux/actions/runs/49776953051),
attempt 1 at `e87bee423022ab4f8b102e962dd9ae6794d920f6`. Rechecked
[g0-evidence 16986984901](https://github.com/Tilanux/tilanux/actions/runs/49776953051/artifacts/16986984901)
(90 days, expires 2027-03-16 UTC), SHA-256
`0c279e8d44d102ac93248916c7170a8146d3c3ebe2c6405bd8678162c637afbf`.
Verified ZIP integrity, both manifest signatures with the run's release
public key, 318 builder package rows and four input hashes. OVMF
2025.02-8+deb13u1, QEMU 1:10.0.13+ds-0+deb13u1, python3-virt-firmware
24.11-2, sbsigntool 0.9.4-3.2+deb13u1, libsodium 1.0.18-1+deb13u1.
shim-signed candidate 1.51~1+deb13u1+16.1-2~deb13u1 not installed.
Compiler diagnostics for Select.cpp clean with C++20, Wall, Wextra,
Wconversion and Werror. Upstream parser Yacc compatibility, optional
gtk-doc and unused functions in disabled feature paths observed. No
upstream patch. Tracked sources and test evidence contain no signing
secrets or guest disks. No host disk or boot operations.

51 firmware scenarios met assertions, zero failed or skipped. 50 distinct
kernel boot IDs (49 Secure Boot, one unenrolled), one rejection before
kernel execution. Reconciled all 42 switched roots with signed manifests,
verified mounts, kernel records, OSTree status and write refusal. Assertions
include intentional error exits and forced cuts. No graphical or journald
runtime in this minimal test. Refer to serial logs, times, GPT layouts,
config, sections, signed metadata and modules in the artifact.

| Identity | Observed value |
|---|---|
| A commit | `63b42db112ebf68b719c4f7425a6cb4c04eaacfed1dd0cc124a35d0ea817a4c5` |
| B commit | `8b5ea38f4db33141a1d3cb53429c7b5725b926ce3f367ede33dd96f3fc761301` |
| First A / trial B | `b4f26263-9852-4579-9cc6-273aa6926c65` / `42c46e15-a56a-428f-be03-27a70fa17d91` |
| Accepted B / rollback A | `c6a95484-11e0-4606-995d-744e5904b383` / `41b7dabb-0220-4985-bd7b-7f0ff172af58` |
| Local R / reinstalled A | `ae5d6238-3a24-459a-8cd6-36c4e82d1311` / `d9a57019-2a85-467f-a965-220d1efd44f9` |

**Capacity and retention rules from this test** (§§10, 13–14, 20–21).
Use actual allocated sizes rounded to the volume allocation unit. Recompute
on production closures and recheck available bytes before mutation and
activation. The fixture dimensions below are verified sufficient, not
desktop minima. No assumption of compression savings or deduplication.

- A.full 27,943,880 bytes. B.full 28,017,888 vs AB.delta 12,582,952.
  Actual received bytes including B UKI, metadata and signature 63,566,730
  full vs 48,131,794 incremental, excluding TLS framing. Acquisition used
  62,088 vs 47,016 KiB. Budget for full fallback, temporary partial data
  and verified import workspace. Fixture caps 128 MiB per download, 512 MiB
  /run and 256 MiB temporary filesystem, with 3 GiB guest RAM.
- 2 GiB pool used 63,992 KiB after A import, 64,360 deployed, 78,016
  after B import, 90,356 staged and 90,360 after rollback. Retain current,
  previous accepted and staged until health and cleanup permit. Budget
  each full unshared expansion plus checkout, verity metadata, import
  scratch, acquisition, personal data, filesystem overhead and operating
  reserve. Do not budget just the measured 25,996 KiB staging increase.
- 384 MiB ESP used 69,568 KiB initially, 104,288 staged. Manager 125,968
  bytes. UKIs A 35,522,064, B and R 35,548,176 each. Allow four retained
  UKIs plus largest replacement and two manager copies (177,992,816 bytes
  at this maximum before FAT rounding, entries, overhead, unrelated files
  and reserve). 632 MiB recovery used 97,012 KiB. Require simultaneous
  old and new complete sets plus staging, metadata, overhead and reserve.
  Protect the last usable recovery. Refuse inadequate space.
- Runner reported 85 GiB remaining. Elapsed seconds from QEMU launch through
  guest shutdown include firmware and assertions. Install 6.228, first A
  2.668, incremental stage 4.722, full stage 5.666, trial 2.709, accepted
  reboot 2.668, rollback 2.648, local reinstall 3.923. The 8-second
  watchdog armed in the hung test yielded 10.646 and 10.675 second cycles
  then A in 2.666. Two attempts for G0. Derive production deadlines from
  actual slow hardware and service readiness, never bless on elapsed time.

G0-1, G0-2 and G0-3 satisfied within the approved validation scope. Physical
hardware, production trust, delivery artifacts, desktop readiness and
later failure matrices are outstanding at their respective gates. No
production build, release, channel change or merge. Stop before G1.

## Phase 3 — Kernel and system construction · G1 · C

Requires G0 (§§6, 8–9, 18–19, 23–26, 45–49).

- **3.1 K-1, K-2** Pin signed supported Debian stable/security kernel
  source, config diff, reviewed necessary patches with origin, rationale,
  tests and removal conditions. Track advisories, accelerated security
  builds, changelog, rebase, ABI and driver review. Produce distinct
  approved versions, headers, modules and corresponding source even with
  zero patches. Verify EFI, integrity, crypto, storage, USB, DRM/KMS,
  DMA-BUF, audio, wireless, power, zram, input, namespaces, AppArmor,
  virtualization and inventory hardware coverage. Bind firmware and
  microcode. Block generic metapackage replacement and arbitrary DKMS.
  Admit only reviewed signed per-release extensions or declare unsupported.
- **3.2 P-1** Extend versions, build order, trigger paths, cache keys and
  fingerprints for affected nodes only. Pin signed upstream snapshot,
  builder, suite, architecture, recommends, keys and exact dependency
  closure. Prove clean signed construction installs, compatible upgrade,
  independent SDK and reuse including kernel-only changes.
- **3.3** After 3.1–2, independently compose installed and minimal recovery
  roots with mmdebstrap or validated equivalent and separate developer
  environment. Validate per-package scripts and triggers without service
  starts, normalize build inputs, users, symlinks, capabilities, xattrs,
  units, PAM, caches, locale, MIME, fonts, AppArmor and udev. Remove build
  identity and host-mutating dependencies. Decide Firefox and ComputerUse
  distribution with actual integration tests. Compare complete manifests
  and inspect both trees. Distinguish reproducible inputs from byte equality.
- **3.4 P-2** Bind product ID, architecture, channel, monotonic sequence,
  source, upstream snapshot, package digests, kernel inputs, ABI, OS commit,
  boot policy, UKI hashes and signers, environment, transition and schema
  ranges, recovery and payload compatibility, delta endpoints, sizes,
  hashes, provenance and notes. Separate signed external transport from
  stable content identity. Reject inconsistent references. Separate test,
  archive, EFI and protected release keys.
- **Exit** Exact approved construction and separate roots, verified archive
  and SDK, signed metadata examples, licensing and repeatable inputs.

### G1 implementation and evidence

Authorized after 9558fd1e. Rechecked both supplied hashes, one clean
reconstruction worktree, unchanged main, G0 run SHA and conclusion,
the ZIP digest, both release signatures, 51 scenarios and 42 matching
switched roots. No prerequisite defect found. G1 remains construction
only. G2 owns deployment and boot. G3, G4 and G5 own the new restricted
session and installer, setup and update services respectively.

- **3.1** 88e94e00 and 8eda7bba. Debian trixie-security linux
  6.12.121-1, high urgency 6 December upload. Reviewed the stable delta
  (42 distinct CVE references including virtio balloon shutdown,
  mac80211, Bluetooth, block and networking fixes), display, NVMe and
  CPU power changes and Debian's 82-entry quilt list. Same release as
  G0 B and the legacy installation. No further source patch justified.
  Keep amd64's driver config and BTF. Require signed modules even
  outside firmware trust, use Kbuild's ephemeral key, separate build
  salt and ABI. No third-party DKMS. SystemInfo.cpp already takes the
  running release from uname. See Documentation/building.md for upgrade
  review and security maintenance. First run 49779880338 verified the
  source checksums then stopped on absent gpgv. Install it explicitly.
- **3.2** d87bc10b removes both live-medium decisions in WindowServer,
  the two PackageKit dependencies and GRUB assets and invocations from
  Plymouth packaging. The original locks now use their normal password
  requirement. No UI redesign. Existing source materials and license
  notices remain. Legacy clients stay on their original channel. The
  signed candidate archive excludes the old installer project. The
  production archive and independent dispatch paths were not invoked.
  [Components 49781830339](https://github.com/Tilanux/tilanux/actions/runs/49781830339)
  at 2f5990a7 passed 171/171 selected WindowServer CTest entries,
  including session_lock_test, auth_controller_test and auth_ui_test.
  Both compiler warnings also appear at baseline. ClipboardProtocolTest
  compares two protocol error enum kinds and GCC warns about an inlined
  vector copy of one pointer in OverviewPixelTest. Reviewed unchanged
  test paths, no new diagnostics or suppression.
- **3.2–3** 2f5990a7 and fbfd0e10 build the signed Debian source
  packages for composefs 1.0.8-3 (backported from the Debian pool,
  absent from the trixie index) and OSTree 2025.2-1+tilanux1.
  Original archive hashes match G0. Both maintainer signatures verified
  under 9A3C07BD06DE2F416E813A5D612EF1613E050F54. Preserve upstream
  notices and debian/copyright including libcomposefs dual licensing,
  bundled exceptions and LGPL library terms. Retain source and build
  information alongside the recipe. OSTree uses composefs and Ed25519,
  keeps Debian's Flatpak library ABI, GPGME, curl and libsoup, and excludes
  GRUB and dracut packaging. 49781120935 failed at checkout after the
  digest test because composefs-info was absent. Installed the matching
  tools in the builder. [Deployment packages 49782335807](https://github.com/Tilanux/tilanux/actions/runs/49782335807)
  passed all six composefs tests and 952 OSTree checks with zero errors
  or failures. 24 upstream skips include root, sudo, FUSE, namespace,
  xattr, whiteout, SELinux, reflink, user-mode checksum, strace,
  Coccinelle, GNU parallel and unstable repeat tests. See the job's
  individual SKIP lines. These properties are not certified by the
  container suite. Recheck actual mounted deployment semantics in G2.
  Installed the packages with Flatpak 1.16.6 and asserted engine features.
  Artifact 16991233199 is pinned in Distribution/Images/versions.

### G1 construction checks

- [Kernel 49780165034](https://github.com/Tilanux/tilanux/actions/runs/49780165034)
  at 8eda7bba produced 16995618694 (276,079,808 bytes). Verified
  Salvatore Bonaccorso's signature and config SHA-256 d96e674f…21083.
  Both kernel and headers are 6.12.121-1+tilanux1. Only compiler name
  spelling, local version, signature settings, key fields and salt
  differ. GCC 14.2.0-19. 86 GiB free before compilation, 65 GiB after
  packaging. The corresponding source includes the signed .dsc, orig
  and Debian archives, base and final configs, series and build scripts.
- [Archive 49780551672](https://github.com/Tilanux/tilanux/actions/runs/49780551672)
  at d87bc10b produced 16992219138 (156,418,311 bytes). Signed baseline
  packages-20261215205854 and manifest authenticated, 24 projects reused.
  Rebuilt Plymouth, core, compositor, LoginWindow, ComputerUse and
  metapackage. 30 sources, 36 binaries including development and
  transitional outputs. 18 ComputerUse tests passed. Verified test
  signature, clean install, Flathub, identity diversion removal and
  reinstatement, exact upgrade (14 upgraded, zero removals) and separate
  DocumentList SDK build, render and five library linkage checks.
  Packaging warns about snapshot ordering against unreleased changelogs,
  the existing base-files diversion and a nonempty legacy GRUB directory
  on package upgrade. No attempt to erase foreign files. LaunchpadModel
  line 529 still ignores symlink failure for desktop shortcuts, outside
  the lock change. Revisit in A-2. Kernel-only pushes did not trigger
  native builds. Images check Git trees, Actions provenance and exact
  digests, including the unchanged package and engine inputs.
- **3.3** fd83b443 and 57a029b4. Each role resolves against empty dpkg
  state and the same signed trixie 13.8 and 20261215T000000Z security
  indexes. Project source and binaries are pinned by the signed archive
  and its outer artifact. Local closure indexed and test signed before
  separate network-disabled mmdebstrap 1.5.7-1+deb13u1 essential roots.
  No recommends, live copy or host APT. Preserve dpkg records, permissions,
  capabilities, ACLs and notices. Normalize tar order and timestamps.
  No equality claim for independently regenerated signatures or archives.
  Keep the existing metapackage source definition for isolated package
  clients only. Managed roots omit sources, APT, PackageKit, DKMS and
  legacy boot. Existing unserved PackageKit clients still require G5
  migration. Firefox ESR and ComputerUse are installed release content
  to retain coordinated browser menu policies and trusted server path.
  Check executable, configured association, menu preferences and
  unprivileged protocol initialization. Interactive portal, consent and
  browser menu behavior still require G4/G5.
- 49792774041 stopped at IVTV's individual licensing prompt. No
  automatic agreement. 515c6b7a excludes it alongside IPW2x00 and
  externally downloaded b43/legacy firmware. Retain Debian's drivers
  and redistributable firmware. 49793204895 composed installed but
  Firefox could not locate itself after proc teardown. f29ed5d7 uses
  private read-only proc and sysfs and unprivileged checks. First
  successful [roots 49794228339](https://github.com/Tilanux/tilanux/actions/runs/49794228339)
  verified 926 installed and 550 recovery packages and six release tests.
  Compared the installed manifest with the legacy disk and restored
  INDI camera, bzip2, gettext-base and debconf-i18n support in 9a9fdd72.
- **3.4** 78fb0dbc and 9a9fdd72. Distribution/Releases defines canonical
  candidate JSON, exact desired identity, bounded file hashes and sizes,
  package ABI, role and transport constraints. The internal identity
  excludes transport digests. External test signature uses a separate
  ephemeral RSA key after construction checks. Workflow run number and
  attempt determine the candidate sequence. Never trust a bundled key
  alone. Pin the artifact using the verified Actions result. No production
  signer, channel, active deployment or authenticated boot claim. Only
  construction records signed at G1. The release schema tests use
  unsigned synthetic transport references. Real matching commits, UKIs,
  full payload and incremental objects remain gated by G2–G5.

### G1 acceptance · C

[System roots 49795913457](https://github.com/Tilanux/tilanux/actions/runs/49795913457)
at 9a9fdd72203b41456578b716cb4acaffe6b37966 passed. Candidate
`tilanux-0.1.1-candidate.4001-amd64`, release.json SHA-256
`71892e00bcca03c82a58bc3e02757f9f25e730ec08584a25382e605aa548939a`.
Checked all 49 signed entries in CI and seven release tests including
invalid signature, identity, ABI, stale sequence, construction versus
release, artifact and transport mismatch. Verified ZIP digest of
[evidence 16998479718](https://github.com/Tilanux/tilanux/actions/runs/49795913457/artifacts/16998479718)
`978daecbc5862815bc95229ed0fd23877e21b5dadc4fa61afaa2e30983eda748`
and independently rechecked its signed inventory, both test InRelease
signatures and 43 metadata file hashes. The six large files were checked
in CI. [Roots 16996594609](https://github.com/Tilanux/tilanux/actions/runs/49795913457/artifacts/16996594609)
2,941,679,909 bytes, Actions SHA-256
`487c556a69b6a8b02926fcdfa29757bb34c57ec0ca884a3c5c8d7981741167df`,
expire 30 December 2026. Evidence and prerequisite artifacts expire
16 March 2027. Revalidate availability before reuse.

| Result | Installed | Recovery |
|---|---:|---:|
| Packages with exact versions and copyright hashes | 936 | 550 |
| Maintainer script and trigger hashes | 1,060 | 678 |
| Composition seconds | 115.728 | 87.316 |
| Root tar.zst bytes | 1,478,471,419 | 1,063,192,253 |
| Initramfs bytes | 139,496,797 | 139,503,000 |

- 542 common binary names at identical versions. Eight recovery-only
  tools and dependencies. 944 deployed binaries across both roles.
  948 package acquisition records include apt, Debian keyring, libapt
  and sqv only in the build pool. 2,038 source file checksums covering
  606 source/version pairs plus separately retained kernel and tree
  source inputs. Installed and recovery manifest SHA-256 respectively
  `9227d2e5d0542b832ba8e75fce05eee8d5d78d6737e010178d6a91e5a9912962`
  and `cd5b38b812b89b4da7bfba48f52aadbbd54699016b99f4c7d8d54ffd4fef4424`.
  NetworkManager owns networking without ifupdown. No installer, normal
  session or personal login in recovery. Checked PAM, masks and units,
  locked accounts, identity cleanup, generated caches, desktop settings,
  executable dependencies, archive contents and ACL/capability readback.
- Exact image and headers, compiled uninstalled ABI probe and compared
  4,230 modules per root, signer fields, vermagic and checksums. No
  modular driver loss. Checked early storage, crypto, EFI, graphics,
  both CPU microcode archives and Plymouth logo. AMD 3.20250311.1,
  Intel 3.20260925.1~deb13u1, NVIDIA GSP 550.163.01-2, SOF 2025.01-1.
  Runner reported 73 GiB free after root packaging. Actual boot and
  runtime KMS and splash behavior are G2 obligations. H-1/H-2 external.
- G1 exit met for construction. No deployment activation, physical tests,
  production signing, public release, channel change or merge. Stop at G1.

## Phase 4 — Deployment and UEFI boot infrastructure · G2 · C

Requires G1 (§§11–22, 24–25, 45–50).

- **4.1** Implement one native deployment boundary for import, delta, verify,
  inspect, stage, activate, health, rollback and reference-based prune.
  Use upstream transactions, system-owned locks and durable reconciliation
  across pool, FAT, recovery and firmware. Keep formatting installation-only.
  Implement every state row in 1.2, idempotent service initialization,
  compatible skipped-version migrations and protected machine/credential
  authority. Delay irreversible steps until acceptance or block. Exercise
  read-only policy, merge conflicts, identity and rollback (**U-9**).
- **4.2 B-3, B-4, B-7** After 4.1, build versioned signed normal and
  independent recovery UKIs after triggers. Inspect PE architecture, sections,
  signatures, embedded policy, early drivers, root, microcode, initramfs,
  splash and module binding. Test controlled enrollment and explicit
  unsupported/non-secure reporting, no firmware key replacement or auto
  disable. Reject BIOS/CSM, IA32 and unsupported targets. Inspect files,
  dependencies, services and PAM for legacy absence in managed root.
- **4.3 B-5, B-6** Use validated BLS/UKI discovery, Tilanux entries, default,
  one-shot, previous and recovery with authorized Startup Disk. Preserve
  shared foreign entries and fallback file. Test removable boot, ignored
  BootOrder, locked/missing variables, insufficient ESP and safe refusal
  or proven additional storage. Verify destinations, sync versioned files,
  publish defaults last, interrupt every write including manager updates.
  Require reachable target and fallback without firmware flashing.
- **4.4 U-5, U-6** After 4.2–3, verify black metallic Plymouth handoff,
  honest activity, prompts, logs and diagnostics. Bless only exact booted
  candidate, mounts, matching modules, migrations, service and graphical
  login/setup readiness without requiring login. Bound attempts, distinguish
  slow and hung startup, persist reasons, actually boot previous or recovery.
- **Exit** Two complete installed releases boot through firmware, integrity,
  data preservation, manual choice and automatic fallback demonstrated.

### G2 implementation and gate evidence · C

Authorized after afd28d40. Rechecked the two supplied files byte for
byte, clean reconstruction branch, G1 source, Actions conclusion and
both artifact digests. [Input verification 49798781097](https://github.com/Tilanux/tilanux/actions/runs/49798781097)
at b0bb1f28 checked the pinned ZIPs and all signed construction bytes,
inspected both extracted roots and captured service state. No production
keys, physical devices, publication, installer or setup changes.

- e28f0cbd. Distribution/Deployment C++20 core, Distribution/Releases
  recovery commit binding. [Build 49800197510](https://github.com/Tilanux/tilanux/actions/runs/49800197510)
  built both executables with warnings as errors. [Schema and roots 49800197336](https://github.com/Tilanux/tilanux/actions/runs/49800197336)
  succeeded. No boot claim from these runs.
- 013c9765. Distribution/Boot/UEFI uses systemd 257.13, Debian initramfs
  hooks and signed prepare-root. 49800656625 stopped when the sparse
  checkout omitted tilanux-release. Fixed the path. 7d2e0735 added
  machine state transfer before login and disposable disk tests.
  49801353138 verified four signed UKIs including both microcodes,
  exact initramfs, kernel, splash and policy. OVMF started the signed
  fixture, but its assumed second drive was the read-only boot medium.
  d42ae4d7 addresses the fixture by filesystem label and checks actual
  target block identities against sibling GPT roles. This test-only
  source mechanism carries no product boot authority.
- 9cfda9f1 adds General → Startup Disk with typed system bus methods
  and interactive administrator authorization. Root operations stay in
  the deployment engine. Do not count boots of G1 inputs as verification
  of this new package.
- 49802813956 reached native selection but refused the unrelated raw
  FAT fixture. afb89c8e distinguishes unpartitioned volumes from I/O
  failure. [49804791714](https://github.com/Tilanux/tilanux/actions/runs/49804791714)
  then completed both full imports, signed deployments, FAT publication
  and Tilanux Boot0003 registration. On restart OVMF attempted only
  Boot0002 at PCI slot 3 and found no bootable option. No successful
  installed boot or health inference from that run.
- 49802005692 built the service but failed compiling the page with an
  incomplete ColumnLayout. 50c9ac51 includes CellLayout.h and reuses the
  G1 archive by digest, signature and fingerprint. [Construction 49805358365](https://github.com/Tilanux/tilanux/actions/runs/49805358365)
  passed clean install, upgrade and SDK checks. Settings, System
  Information and desktop packages rebuilt, old installer excluded.
  0a1741b2 pins archive 17005670165. [System roots 49807651900](https://github.com/Tilanux/tilanux/actions/runs/49807651900)
  passed for candidate.6001 with the Startup Disk unit in installed.
  54f04b77 pins 17005028594 and 17005268620, removes the post-provisioning
  QEMU bootindex override and verifies GPT and both manager copies.
- 49809762878 checked both manager digests and GPT, yet the firmware
  failed both entry paths. The 48 GiB disk geometry gave the forced
  FAT32 ESP too few data clusters. 72b8188c checks mounted cluster count
  and formats the fixture at its own size. 49812034687 started the
  manager but early init restarted before discovery. Debian's init
  would have created /proc after the policy check. e72da1c1 creates
  it before the first read. [49816957017](https://github.com/Tilanux/tilanux/actions/runs/49816957017)
  booted the installed system twice via Secure Boot with kernel, modules,
  composed mounts and trial blessing. The D-Bus denial assertion failed
  without capturing the error. Black captures and journal order also
  exposed premature acceptance on an open DRM node. Do not count those
  boots as graphical readiness.
- 87448a14 reports a secure frame from WindowServer in the dedicated
  greeter runtime. [Components 49823242833](https://github.com/Tilanux/tilanux/actions/runs/49823242833)
  passed 171 WindowServer and 169 Settings tests, with the same two
  pre-existing compiler diagnostics as G1. [Archive 49823235230](https://github.com/Tilanux/tilanux/actions/runs/49823235230)
  passed, pinned by 1e449dcd. d92f8f81 collects startup frames and
  checks the D-Bus error by name, message and unchanged one-shot state.
  [Disk fixture 49823411527](https://github.com/Tilanux/tilanux/actions/runs/49823411527)
  used the prior composition for disk tests. Observed metallic logo on
  black, ordinary UEFI and Secure Boot, bad signature and full ESP
  refusal. After the final entry cut, B refused the compatibility
  symlink /etc/default/locale. Confirmed the relative link and canonical
  locale.conf in the pinned locales 2.41-12+deb13u6 postinst.
- [System roots 49828420968](https://github.com/Tilanux/tilanux/actions/runs/49828420968)
  at 1e449dcd passed. Rechecked the pinned evidence ZIP, release and
  both construction signatures, 43 metadata hashes and manifest counts
  (936 installed, 550 recovery, 4,230 matching modules). 83a1f151
  checks checkout identity and system account compatibility, and
  ec4e84fc keeps the earlier manager when changing the registered path.
  49830348568 and 49831119777 each reached the correct verified
  deployment but timed out waiting for graphical readiness. 7dbf4bf2
  added pre-reboot evidence. [49835156508](https://github.com/Tilanux/tilanux/actions/runs/49835156508)
  showed LoginWindow, the greeter-owned frame record, PID 757 and its
  DRM descriptors. The health namespace had been isolated before the
  logind user tmpfs appeared. 54ef37b4 waits before mount isolation and
  rechecks the live greeter in the private namespace before blessing.
- [49839209225](https://github.com/Tilanux/tilanux/actions/runs/49839209225)
  passed first graphical boot, unenrolled UEFI, signature and capacity
  refusals, recovery of A after the manager write cut and both failed
  early trials followed by automatic A fallback. The post-entry cut,
  late trial and normal B boot all stopped on /etc/vconsole.conf.
  Verified the signed-input systemd 257.13 tmpfiles rule creates that
  link to default/keyboard. fc0328da transfers only the canonical file
  and checks the link and modified content on each boot.
- [49844595550](https://github.com/Tilanux/tilanux/actions/runs/49844595550)
  booted both releases and independent recovery. Both early attempts
  failed as intended. The late test raced journal teardown on the
  second reboot. The observer saw the B identity but missed the unit
  status. 259450cf records each failed attempt with its actual boot ID
  and unit before reboot. The fallback guest reads both records and
  the test reconciles them with the two rejected guests.

### G2 acceptance · C

[Verified deployment 49850967844](https://github.com/Tilanux/tilanux/actions/runs/49850967844)
at `259450cf56fd99a7951a59f07862d564b3b6e9f5` passed. Rechecked the
[evidence ZIP 17027930932](https://github.com/Tilanux/tilanux/actions/runs/49850967844/artifacts/17027930932)
(59,901,056 bytes, expires 16 March 2027 UTC), SHA-256
`491ea1913529410e7c5385e7ffb332626818e53140778915bbb0ff51da94cb55`,
ZIP integrity, extracted bytes, revision, both RSA signatures, test
certificate digest, UKI policies, delta endpoints, boot IDs, journal
and graphical captures. Test trust only. The archived evidence contains
public material and verification records. No signing secrets or guest
disks. These candidates expire independently of artifact retention.

| Candidate | OSTree commit | First guest boot ID |
|---|---|---|
| 99701935689 A | `89b2fffff3da4cc34723f794bf9951b5661e65161b0524fdb6c288fed34b8231` | `d62d3e27-e4ee-4903-a4de-4ca2a69e2102` |
| 99701935690 B (normal trial) | `8c620884715cf057ce9d60b480e013cce78693014e0d8e50f4b447db9a63bd9a` | `c0e93ed8-5dd3-4ea5-b998-f6278be4d5bc` |
| Independent A recovery | `5dd1ef7001b32f62d52657ef9593ceaafe0271a4a615163b6084d12e293aec38` | `3ecad635-9893-444d-99c2-e556c2ff018b` |

- 34 OVMF invocations with all expected outcomes, no skipped cases.
  One provisioning fixture, two early refusals and one firmware rejection
  precede the managed root. Of 30 distinct switched roots, 29 reported
  SecureBoot=1 and one SecureBoot=0. 23 completed guest checks, five
  intentional power cuts and two late reboots. No direct kernel launch.
  q35 KVM, 5 GiB RAM, three CPUs, no NIC, isolated variable store,
  48 GiB GPT image, 1536 MiB ESP, 30 GiB verity pool and 15 GiB
  independent recovery. Fixture sizes only. See Documentation/building.md.
- **4.1** Signed EROFS transport with OSTree pull-local and native static
  delta. Checked signed commits, fsck, actual active instance and read-only
  composefs, separate merged /etc and shared /var. Both 936-package roots
  use the G1 kernel 6.12.121-tilanux1-amd64 and identical module set.
  A and B vary release identity, defaults, commit and signed boot files.
  Full OS closures 2,203,930,624 bytes each, recovery 1,514,348,544 each.
  A→B delta 12,156 bytes for this small change only. Actual changed
  kernel and cumulative release acquisition remain G5. Schema 1 only.
  Reject incompatible account defaults. Machine ID, current changed
  shadow, UID, document, keyboard, locale, administrator change, network
  profile, native bundle and default ACL survived version switches.
  OSTree reported 62,843 objects, none unreachable at retained A+B.
- **4.2** Pinned systemd 257.13-1~deb13u1, OSTree 2025.2-1+tilanux1,
  erofs-utils 1.8.6-1 and OpenSSL 3.5.10-1~deb13u1. Four signed
  UKIs, 176,666,040 bytes installed and 176,641,976 recovery. PE
  sections bind kernel, both early microcodes, initramfs, original
  splash, version and role to the exact commit. Rejected altered
  metadata, broken locator and non-db signer. UEFI x64 only. G1
  package checks and actual ESP inspection exclude legacy boot paths.
  No physical, BIOS, IA32, shim or encrypted-profile support claim.
- **4.3** Firmware BootOrder, removable path with fresh variables,
  changed signed manager at a versioned path, preserved original
  manager, fallback and foreign EFI bytes, full ESP refusal, locked
  variable refusal and unauthorized Startup Disk D-Bus denial with no
  one-shot write. Privileged one-shot A, durable default A, automatic
  default restoration, B and one-shot recovery all booted. The manager
  replacement uses a new signature over the same approved upstream
  version. No inference about future incompatible managers. The native
  Settings page compiled and passed the component suite. The authorized
  operations were exercised directly in the guest. Interactive Settings
  and administrator prompt coverage carries to G4, recovery UI to G3.
- **4.4** Inspected 1280×800 metallic logo on black and native LoginWindow
  captures. 27 ready boots with graphical readback, checks of the active
  greeter, required services, ABI, mounts, package and module hashes.
  First A 16.49 s, normal B trial 13.96 s and recovery 10.59 s including
  firmware, assertions and shutdown. Cuts after checkout, UKI, manager
  and registration returned to A. After entry publication B booted and
  was blessed. Two early and two late failures exhausted attempts and
  booted exact A, respectively `ad19a126-9bf5-4c0d-a54b-f5605aae36ed`
  and `988493fc-206e-4653-8fde-609490cbe5fd`. Both failed late IDs
  matched persisted accounts-daemon errors. G0 watchdog proof remains
  separate. Broader device faults, mid-write failures, data migrations
  and slow physical machines remain G5–G7 checks. No guarantee of
  gap-free video across firmware mode changes.

G2 exit met for the approved candidate profile. Independent recovery
boot here establishes its deployment and boot path only. No recovery UI,
installer, setup or update service implementation in this phase.
Physical H-1/H-2, production trust and public release remain outstanding.
No merge, promotion, production archive change or client channel switch.
Stop before G3.

## Phase 5 — Recovery and installer · G3 · I

Requires G2 (§§13–17, 19–23, 26–34, 45–50).

- **5.1 B-1, B-2, R-1** Boot offline external, smaller network external
  and independent installed local entry through the same restricted
  unprivileged runtime. Test absent/corrupt main, missing home, invalid
  accounts and failed candidate. Provide verified independent kernel,
  modules, libraries, input, localization, fonts, assistive technology,
  graphics and network firmware. No desktop session, personal login,
  discovery, Dock, Launchpad, motion pipeline, Try or unrelated services.
- **5.2 R-5** Reuse native windows, existing static approved wallpaper
  with legible blur/tint and embedded persistent top bar. Provide left
  system/tool menus, Startup Disk, safe power, scoped Terminal, Disk Utility,
  diagnostics and redacted export to chosen removable storage. Right side
  has input layout, appropriate battery/clock, Ethernet and Wi-Fi state.
  Reuse NetworkManager and prompts for scan, signal/security, hidden support,
  credentials, connect/disconnect, full configuration and retry. Exercise
  DHCP, DNS, reachability, proxy, captive portal, clock/TLS and absent
  hardware before and during transfer. No implicit saved credentials.
  Verify focus return, pointer, keyboard, accessible names, localization,
  scaling, low/high and multiple displays, light/dark and software rendering
  with actions and captures throughout §27. Utilities preserve job state.
- **5.3 I-3, I-4, I-6, I-7, R-4** Build typed role plan and exact preview
  for blank/explicit whole erase, selected supported GPT/free space, recognized
  Tilanux-only erase and preserving reinstall. Preserve foreign files and
  ESP. No implicit resizing. Reject unproved LVM/RAID, encryption and
  unsupported topology. Bind release, loss consent, GUIDs, generation,
  udev ancestry, major/minor, serial/WWN, capacity, geometry and partitions.
  Verify recovery-only caller and admin where required, independent secure
  unlock and physical consent. Recheck before mutation. Lock against all
  clients. Reject live source disk, loops, mapped parents, clones, swaps,
  foreign use, stale plans, unsafe inputs, hot unplug and overflows. Exercise
  512e/4Kn, NVMe, SATA, USB, private mounts and authorized owned cleanup.
- **5.4 I-1, I-2, I-5** After 5.1–3, replace executor and pages. Discover,
  select locale/source and authenticate full inputs before destruction.
  Reserve measured space including staging and recovery replacement.
  Confirm exact effects, initialize approved roles, import via shared
  engine, persist recovery then boot selection. Verify actual tree, identities,
  entries, setup requirement, absence of legacy and clean unmount. Provide
  measured progress, durable job reconnect, failure, safe cancellation,
  inhibitor, deferred power, retry with renewed consent and media removal.
  Prove zero early target writes and honest partial-format outcomes.
- **5.5 R-2, R-3, P-3** Install and verify complete compressed offline
  payload even from network. Show exact retained release, detect lost,
  incompatible and corrupt recovery. Stage and flush replacements before
  selection, restore safely or request external media. Test offline reinstall
  without formatting or losing settings, UID, credentials, encryption, app
  state or setup. Offer valid rollback first. Verify no local full source
  erase, scoped consent for resets, shutdown and mount teardown.
- **Exit** Offline and online install same release, real disk boot without
  USB, independent local rescue, protected dual boot and interruption matrix.

### G3 progress and evidence · I

G2 was rechecked against run 49850967844, revision 259450cf, and the
recorded archive digest. Phase 5 authorization covers G3 only.

- **5.1 I** Builder-only tilanux-media in Distribution/Deployment uses the
  shared engine and a dedicated ESP and recovery GPT role. Both disposable
  external images booted via the removable manager with fresh OVMF variables
  and no installed disk. Network has a 7 GiB recovery partition, offline
  12 GiB. Both have 512 MiB ESPs. Local recovery booted after hiding the
  main pool GPT type. That test leaves its bytes intact. All three selected
  the same signed recovery commit. CI injected an observer into disposable
  /etc. No shipped UI, physical USB or graphical recovery result yet.
- **5.2 I** Restricted WindowServer and SystemUIServer, dedicated identity,
  native utilities, networking, power policy and UI tests remain open.
- **5.3 I** Boot/UEFI measures both trees without sparse or hard-link
  discounts. Releases signs the expanded sizes and Deployment checks free
  space for the import, retained releases, interfaces to firmware and a
  replacement recovery set. Candidate A measured 4,152,098,816 installed
  and 2,896,412,672 recovery bytes. CTest recovery-layout passed for 512
  and 4096 byte sector arithmetic, selected space, shared ESP, overlaps,
  bounds, low capacity and delta exclusion. No real 4Kn or disk mutation
  proof from these calculations. Device identity, generation, use checks,
  privilege policy, consent and service integration remain open.
- **5.4 I** Legacy installer remains excluded from candidate roots. Its
  readLayout can fall through to an empty table on probe failure. Never
  interpret this as authorization to initialize a disk. The VM fixture
  supplies formatted volumes. Real blank-disk install, download, plan
  execution, interruption and foreign system protection still need proof.
- **5.5 I** Initialize now stages signed metadata, manager, both UKIs,
  compressed system.full and recovery.runtime under the recovery commit.
  It verifies copied bytes and flushes before publishing the directory
  and boot entry. The root-only offline operation checks the running
  commit and identity and reauthenticates the full retained set. Local and
  offline external boots rejected substituted bad signatures and truncated
  runtime and system objects, then verified the intact set. Network media
  correctly lacked that offline set. Network acquisition, preserving
  reinstall and interrupted recovery replacement remain open. The
  isolated candidate signatures still expire after one day.

Actions on lifecycle/reconstruction, isolated test keys only

- e4a35a56 run 49859227242 passed, artifact 17031690527. d13d6034
  run 49859680566 passed, artifact 17032256745.
- 4120d80b System roots run 49860318488 passed, 936 installed and 550
  recovery packages, 7 release tests. Evidence 17029886285, 49 signed
  entries. Independently checked evidence digest, release and archive
  signatures and available entry hashes. Candidate roots 17029711674.
- 4120d80b Verified deployment run 49860318376 passed against the pinned
  G2 construction inputs. Evidence 17030134488 SHA-256
  `8824e88d714bea89c04437ad1c93d5b7860993a852c71b34bd0547ab67b0bbfd`.
  Independently checked ZIP digest, release signatures, firmware sections,
  commit identity and serial records. 38 invocations, 32 distinct switched
  boot IDs, including all three recovery boots of
  `aa61c2bc3d6dc40ce5894bf05f6e533df918f13934a31676c310c27433681304`.
  Network disabled in the guests. Media generated only for disposable
  tests. No distributable media or production trust.

### G3 native implementation and verification

Resumed at 465356c6 with the recorded G2 and G3 evidence ZIP digests
rechecked. All runs below are isolated candidates on lifecycle/reconstruction.

- **5.1–2 I** b2c584df adds restricted WindowServer startup with the
  existing embedded shell, still wallpaper and menu classes, keyboard
  layouts, NetworkManager popover and password agent. No Xwayland, normal
  shell registry, overview, Dock, Launchpad, app launcher, motion asset,
  capture or computer control. 49871005506 exposed missing KeyboardSettings
  symbols in three test programs. 57d6a881 links the dependency to the
  shell. [Components 49872616963](https://github.com/Tilanux/tilanux/actions/runs/49872616963)
  passed 171/171 CTest entries including recovery menu activation over a
  private bus. Two existing test compiler diagnostics, Node action warnings
  and a cache save warning. No physical UI evidence from this run.
- **5.2–4 I** 930a0758 replaces the old pages and desktop/autostart entries
  with an unprivileged TilanuxUI controller and a typed system bus client.
  Disk Utility recognizes /sysroot and inactive pool and recovery GPT types.
  [Components 49872415406](https://github.com/Tilanux/tilanux/actions/runs/49872415406)
  passed 301 Disk Utility and 11 installer validation tests. Legacy
  installer tests depended on removed options and UI. The old daemon and
  partition sources are outside the build and still require removal and
  replacement coverage. 49871004029 failed with HTTP 404 fetching the
  prior G1 construction run. c25fd21a switches reuse to verified G2
  archive 17014150880. Construction 49871292568 passed before adding
  the new installer package.
- **5.1–5 I** 675ba19d and 16897965 wire verified temporary recovery
  defaults, a dedicated locked service user, an approved CC0 Ocean Surf
  derivative, systemd and D-Bus policy, HTTPS acquisition and private
  mount workers to the shared deployment engine. New libfdisk and
  libsystemd build dependencies use signed trixie 2.41.5-0+deb13u1 and
  257.13-1~deb13u1. Existing libcurl HTTPS transport, candidate-only
  trust. No new encryption profile. 49875084666 caught a C++ name lookup
  collision with the file reader. Qualified the POSIX eventfd read.
  [Native 49875349222](https://github.com/Tilanux/tilanux/actions/runs/49875349222)
  compiled the service and deployment executables under ASan and UBSan,
  passed recovery-layout, refused service startup outside recovery.
  No firmware job on that revision because new composition inputs
  were not yet pinned. This does not exercise the installer.

- **5.1–4 I** Construction 49872414633 and
  [49872616308](https://github.com/Tilanux/tilanux/actions/runs/49872616308)
  succeeded. The latter on 57d6a881 produced 37 binaries with the
  installer built and tested separately from the installed composition.
  Clean installation, removal and reinstatement, 17 upgrades without
  removals and independent SDK checks passed. 9b31b25f pins artifact
  17037320141, SHA-256
  `d8bae139a7f6cf73e33790d6298a906e2eb90c5fb10ad1a206dc4cf344717353`.
  Installer sources now participate in input tree equality checks.

- [System roots 49876785996](https://github.com/Tilanux/tilanux/actions/runs/49876785996)
  passed, 936 installed and 551 recovery packages. Independently verified
  the digest and available signed entries from 17037631034. c68f8a72
  pinned roots 17037441428 for the first recovery controller run.
  [OVMF 49878484600](https://github.com/Tilanux/tilanux/actions/runs/49878484600)
  stopped at the /etc check after the signed external recovery root switch.
  Rechecked evidence 17038721988. The untrusted-settings sentinel was
  absent, but both OSTree's writable /etc bind and the temporary /etc
  were mounted. d2706ebe unmounts that bind before creating temporary
  state. The original single-mount test remains in force.
- **5.2–5 I** d3a99bb9 removes the excluded live daemon, generic partition
  planner and associated policies. Preserves independent validation,
  language and time-zone helpers. Uses a recovery-owned PAM stack and
  private read-only account mounts for preserving reinstalls with personal
  accounts. Password input uses an anonymous pipe. Adds transient appearance
  and language properties on the private session bus. New strings have
  partial Spanish, German and French coverage. No full localization claim.
  [Components 49880002375](https://github.com/Tilanux/tilanux/actions/runs/49880002375)
  passed 11 installer and 171 WindowServer tests. The earlier compiler,
  Node and cache warnings remain. These tests do not demonstrate PAM
  authentication or an installed disk boot.
- 49880001404 caught an attributed libc function pointer in TableTest.
  6db36a77 keeps the fclose operation in a deleter.
  [Native 49880389493](https://github.com/Tilanux/tilanux/actions/runs/49880389493)
  passed both ASan/UBSan CTest cases and out-of-recovery refusal. The new
  case stages a GPT with libfdisk, writes and reopens a disposable file,
  reuses its EFI role and rejects a displaced shared ESP for 512 and 4096
  byte sectors. Device and firmware evidence remain independent.
- [Construction 49880001547](https://github.com/Tilanux/tilanux/actions/runs/49880001547)
  passed, 37 binaries, clean install, 17 upgrades with no removal and
  independent SDK. 16448d8a pins 17039417343.
  [System roots 49885099624](https://github.com/Tilanux/tilanux/actions/runs/49885099624)
  passed, 7 release tests, 936 installed and 551 recovery packages.
  Rechecked 49-entry signed inventory, available file hashes and both
  InRelease signatures in 17038764184. d2706ebe pins the corresponding
  candidate.10001 roots 17040787272, SHA-256
  `ae72a96102050d339fc87595d2aa0c31e24444552e23cc5b4314f6509c269ba3`.
  The G3 VM harness includes CI-only observers and a TLS peer using
  isolated trust. Disposable guest builds must never be distributed.

G3 remains open. No Phase 6 work authorized.

## Phase 6 — Setup Assistant and system integration · G4 · N

Requires G3 (§§4, 15–16, 21, 35–36, 41, 45–46).

- **6.1 S-1** From LoginWindow launch unprivileged native Setup Assistant
  only for protected fresh-install state. Scope IPC for region, language,
  keyboard, accessibility, optional network, timezone, hostname, local
  administrator and summary. Reuse account validation, credential
  confirmation, correct input layout, visibility and optional picture.
  Prove offline setup and authenticated normal login without defaults.
- **6.2 S-2** Checkpoint durable identity, UID and account ownership before
  continuing. Re-prompt for uncommitted secrets. Prove atomic completion
  after verification. Interrupt every step, including account errors,
  power loss and display failure. Check reserved/duplicate names, unlock,
  locales, displays and slow rendering. No repeated setup after ordinary
  logout, update or preserving reinstall, no unprotected failure path.
- **6.3 A-2** After 6.1–2, exercise every 1.2 protected row and §46 path.
  Verify multiuser PAM, sudo, policy prompts, lock, discovery, portal,
  file permissions, removable mounts, shared controls, document panels,
  activation, keyboard, localization, accessibility, native settings,
  appearance propagation, session ordering and power. Inspect journal and
  actual writes for service failures, package calls or protected mutations.
  Check rendering, acceleration, resource metrics, motion and standalone
  SDK including CoreGraphics. Revisit historical skips.
- **Exit** Durable setup, genuine normal desktop and applications, working
  third-party discovery, no live exceptions, hardware limits recorded.

## Phase 7 — System updates and third-party software · G5 · N

Requires G4 (§§15–17, 21, 24–25, 29, 37–41, 45–50).

- **7.1 U-1, U-7, U-8** One supervised system daemon owns protected trust,
  metadata, IDs, transitions, locks, schedule and boot outcome. Implement
  typed status and per-action authorization for checks, policy, channel,
  download, stage, restart and rollback. Minimize privileged parsing and
  filesystem/network access. No client-selected URL, file, package or
  digest. Test multiuser concurrency, idempotence, IPC denial, power,
  battery and metered timers without desktop.
- **7.2 U-2, U-3** After 7.1, authenticate monotonic compatible releases,
  source-specific deltas, missing objects and complete fallback to the
  same verified commit. Test A to C skipping B with kernel, driver and
  application changes. Bound redirects, TLS, proxy, clock, retry, resume,
  decompression, extraction and reservations. Check transfer bytes and
  absence of host APT/dpkg transactions. Resume only valid checkpoints
  after network loss, suspend, logout, UI or service crash.
- **7.3 U-4, U-5, U-6, U-9** Stage in background without active mutation,
  enforce safe cancellation and deferred critical steps. Persist and
  reconcile every §38 state. Verify actual controlled restart, finite
  trials, early/late failure, previous exact boot, authorized manual
  rollback with warnings and recovery if no previous. Test every §49
  interruption boundary and old/new state compatibility, passwords,
  services and data. Pin references, reclaim only unreachable content.
  Cleanup failure cannot change accepted identity.
- **7.4 R-3, U-10** After 7.2–3, verify complete official recovery refresh,
  measured incremental reuse or full cost, automatic policy, offline
  version and compatibility/revocation gates. Retain working old recovery
  through any failure. Verify previous boot after manager and payload changes.
- **7.5 U-4, U-10** Convert Software Update, session notifications and
  native Update Assistant into clients of 7.1–4. Test shared current,
  candidate, previous and recovery identities, notes, bytes, controls,
  real progress, accessibility, restart scheduling and save/quit veto,
  service loss, retry, acceptance-only success and fallback diagnostics.
  No surprise restart. Verify System Information and UI reconnection.
- **7.6 A-1** Remove all 1.2 host mutation paths after consumer migration.
  Exercise Flatpak trust/remotes, portal and exports, ACL-protected native
  bundles, SDK compatibility, portable apps, isolated Debian filesystems,
  independent APT databases and explicit exports. No host root bind,
  privileged lookup from writable paths or unsigned extensions. Define
  background service limits. Preserve launchers, user data, associations,
  removable browser menu and permissions. Independent updater failures
  must leave OS trust and health unaffected.
- **Exit** Real cumulative and fallback transfers, staged restart, acceptance,
  failure rollback, supported recovery and independent apps all verified.

## Phase 8 — Migration, security and compatibility · G6 · N

Requires G5 (§§11–16, 20–21, 25, 31–34, 40–44, 48–50).

- **8.1 M-1, M-2** Reproduce task 1.3 baseline and prior upgrade from verified
  sources. Populate normal/admin accounts, changed password, networks,
  documents, applications, Flatpak, ACLs and foreign EFI. Establish eligible
  source versions and APT availability. Preserve old boot and channels.
  Test UEFI new disk/free region and separate new-format reinstall.
  Require proven layout, verified external backup and interruption safety
  for any same-disk conversion. Otherwise implement explicit refusal and
  tested backup, fresh install and restore. No automatic BIOS, MBR, firmware
  or partition conversion. Test small ESP, absent recovery space, unsupported
  filesystem/encryption, incomplete backup and wrong release.
- **8.2 U-9, R-2, I-3** Verify restored hashes, owners, groups, permissions,
  symlinks, ACLs, xattrs, credentials, settings, application data, bundles,
  exported app lists and foreign boot by readback. Report incompatible
  items and manual follow-up. Exclude old system executables, unreviewed
  services, live policy, dpkg and repositories. No erasure before validation.
- **8.3 I-4, I-6, I-7, B-3–6** Complete disk, hotplug, sector, multi-disk,
  firmware and authorization matrix. If supported verify LUKS2 install,
  independent recovery, no-TPM unlock, wrong keys, layouts, rollback and
  preserving reinstall. Test any recovery key and TPM policy or withhold
  claims. Otherwise expose clear unencrypted profile and refuse unsupported
  encryption. No plaintext, silent fallback, unauthorized access or key loss.
- **8.4 U-6–8, R-3–4, P-2–3** Verify rotation, expiry, revocation, offline
  and incorrect clock behavior including old media. Distinguish local
  rollback from replay. Test forged metadata, sizes, traversal, symlinks,
  device nodes, downgrade, wrong arch/channel, boot or tree tampering,
  unauthorized IPC and stale plans. Inject disk pressure, concurrent
  changes and deterministic power/service failures at acquisition, import,
  migration, boot writes, bless, recovery refresh and prune. Check all
  §50 invariants after reboot. Recheck old-client isolation.
- **Exit** Supported migration or verified refusal and restoration, no lost
  data, foreign writes or trust regression. All critical cases closed.

## Phase 9 — Final closure and delivery · G7 · N

Requires G6 (§§22–26, 42–55 and prompt §§64–68).

- **9.1 B-7, P-1, P-3** Audit migrated consumers and delete remaining
  superseded production code, dependencies, hooks, UI, services, workflows
  and spike artifacts. Inspect source, dependency closures, generated PAM,
  units, media, EFI, packages and deployment bytes. No live/legacy paths,
  host mutators, duplicate authority or control files. Keep necessary
  migration detection, historical artifacts, attribution and foreign files.
  Verify clean teardown without live-medium warnings.
- **9.2** Update all documentation surfaces in 1.2 and §53. Explain actual
  UEFI/GPT AMD64 requirements, artifact and signature verification, storage,
  trust, enrollment, encryption, hardware and ARM limits, kernel support,
  installation, first boot, recovery menu, utilities, diagnostics, external
  media, retained payload, updates, rollback, applications, isolated APT,
  SDK and legacy migration. Troubleshoot boot entries, network/TLS/time,
  space, failed trials, damaged payload, encrypted unlock and disk failure.
  No unproved claims, unsafe remediation or nonexistent links.
- **9.3 P-1, P-2** After 9.1–2 produce exact candidate AMD64 UEFI offline
  and smaller network media, OS objects, complete compressed bundle,
  incremental artifacts, signed normal and recovery boot files, independent
  recovery and refresh payload, kernel packages, headers, configuration,
  source and patches, construction and SDK packages, both package manifests,
  corresponding source, licenses, checksums, authenticated identity/channel
  and provenance. Verify immutable bytes first and pointer last in isolated
  candidate delivery. Exercise stale rejection, anti-replay and retention.
  No production promotion or public OS release.
- **9.4** Re-run all applicable §49 gates on exact candidate artifacts.
  Verify fresh boot, network and offline media as advertised, disk without
  media, native interactions, service boundaries, failure and fallback,
  package and independent installed SDK. Audit every binding requirement
  including cross-phase regressions. Reconcile every failure and skip.
- **9.5 H-1, H-2** Owner hardware verification depends on 9.3–4. Record
  firmware profile, real USB install/reinstall, selection, recovery, update,
  rollback, desktop, GPU/DMA-BUF/AV1, display/scale, audio, storage, wireless,
  hotplug, suspend and interactive applications. Mark E while external
  evidence is outstanding. Never infer physical success from CI.
- **Exit** Clean reviewed candidate with all applicable automated gates
  passed, owner test artifacts and §54 report including commit and branch,
  changes, decisions, removed paths, run and download links, digests,
  measured versions, capacity, sizes, transfer, timings, pass/fail/skip
  counts, physical status, limits, risks and publication state. Critical
  defects block closure. Integration and public release require separate
  authorization.
