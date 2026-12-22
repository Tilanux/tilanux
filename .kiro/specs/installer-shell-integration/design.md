# Design Document

## Overview

This design implements the requirements in `requirements.md` on branch `integration/installer-shell`, based on `main` at `e8783bbd69a2bd7d8596c5c5b891ff7168497ffd`. The approved mandate remains authoritative.

The work has three parts:

1. **Source organization.** `System/Library` is dissolved into responsibility-named branches. The embedded shell leaves the compositor tree and becomes `System/Shells`. Misplaced responsibilities are corrected in Foundation, TilanuxUI, SystemServices, the installer and the native applications. Packages, executables, identifiers and SDK include paths stay unchanged.
2. **Reversible presentation.** A small `ShellTransition` owns an explicit presentation state. `InstallationPresentation` and `DesktopPresentation` become independently owned compositions that are prepared, committed and retired in both directions inside the one live session and the one compositor. The Window_Manager gains presentation scoping, which hides out-of-scope windows without closing them, and a trusted installation utility stack.
3. **Verification and delivery.** The existing Developer/Tools, GoogleTest, GPU shell tests, packaging and QEMU workflows are extended with static analysis, sanitizers, fuzzing, property tests, lifecycle stress and the complete reversible VM scenario. These run against a candidate ISO built from the integration branch.

### Established findings carried forward

- `ShellComposition` (`SystemUIServer/shell/composition`) owns the shared components: wallpaper, notifications service, OSD, not-responding sheets, secret prompts, capture, menu bar and control center. `activateDesktop()` creates `DesktopShell` once and never destroys it while the session runs. `InstallationShell.cpp` holds `ShellComposition` members (installer PID tracking, the `org.tilanux.LiveShell` object, recovery dialog, job watch). It is not an independent presentation.
- `CompositorShell::initShell` installs accelerator lambdas that capture a raw `DesktopShell*` inside `onDesktopReady`. These are valid only because the desktop is never destroyed.
- `MenuBarWindow` changes one way through `m_installation` and `activateDesktop()`. `AppMenusModel::setInstallation` adds a `Utilities` dropdown (Terminal, Disk Utility), a `Window` menu and "Open Installer".
- The installer (`Distribution/Installer/src/Main.cpp`) queries `desktopActive` and calls `openLive(true)`. This mode lifts the window constraints and jumps to `Step::Disk`. `InstallerWindow::tryDesktop` quits the application after a successful handoff. `requestQuit` offers "Quit Installer and try Tilanux?".
- The installer process is identified by D-Bus `GetConnectionUnixProcessID` plus `/proc/<pid>/exe == /usr/bin/tilanux-installer`, and its windows by matching `TaskWindows` PIDs.
- `wm::Window` already provides `setHidden`, `setDeskHidden` and `skipTaskbar`. The Shell_Host can create compositor-issued XDG activation tokens (`createShellToken`).
- `base/BlockDeviceLock.h` combines `lockDisk()` and `reserveLiveSession()`. Consumers: Disk Utility `udisks/Operations.cpp`, Session `ProcessManager.cpp`, installer `InstallerService.cpp` and `Backend.cpp`.
- The component manifest maps each project to one directory. `Distribution/Debian/debian/build.sh` archives `HEAD:<dir>` with `git archive`, and `libversion.sh` fingerprints that directory.
- TilanuxUI installs public headers at `include/tilanux-ui/<dir>` derived from source paths. CoreGraphics (`TilanuxUI/src/CoreGraphics`) shares the private Skia link inside the same CMake project.
- `InstallJob::removeLivePackages` purges `live-boot*`, `live-config*`, `live-tools`, `live-task-*`, `tilanux-installer` and `calamares*`, then removes `/usr/lib/live`. `0087-tilanux-live-session` writes PAM and power overrides into the live overlay only.
- `candidate-vm.yml` accepts only ISO runs with `head_branch == "main"`. `boot.py` couples manual partitioning to BIOS.
- The local workstation lacks CMake, Clang, Cppcheck, QEMU and `/dev/kvm`, and has 4 CPUs and 3 GB RAM. Builds, analysis, sanitizers and VM runs therefore execute through GitHub Actions dispatched on the integration branch. The working tree contains pre-existing unstaged deletions of `.gitignore`, `.github/FUNDING.yml` and five workflows. These deletions are not part of this work and are never staged.

### Key decisions

| # | Decision | Rationale | Alternatives rejected |
|---|----------|-----------|-----------------------|
| D1 | The component manifest accepts a comma-separated directory list. The first entry is the CMake source root, and the archive keeps repository-relative paths. | The compositor and its embedded shells must build in one CMake project, because shells use compositor internals and the compositor hosts the shells. CoreGraphics must stay in the TilanuxUI project for the private Skia link. | Keeping shells under the compositor tree contradicts the mandate. Building shells as a separate package creates a cyclic dependency. |
| D2 | TilanuxUI sources move into responsibility groups. An explicit header map stages `ui/<Name>.h` in the build tree and installs it at the unchanged SDK path. | This keeps the SDK and internal include paths with no source copies or forwarding headers. | Flat layout (no organization). Forwarding headers (permanent compatibility copies). |
| D3 | The Window_Manager gains a generic presentation scope (`Desktop`, `Installation`, `System`) and an active scope. The policy for which window belongs where lives in `System/Shells`. | Uses the existing scene visibility, activation and stacking. There is no installation logic in compositor internals, and applications are never closed or minimized. | Minimizing or closing applications. Per-presentation desks, which conflict with user desks. |
| D4 | Installation utilities are associated only through compositor-issued activation tokens that the Installation_Presentation creates when it launches them. Child windows inherit through the xdg_toplevel parent. | Trusted and race-free. It distinguishes installation instances from desktop instances of the same application, and never trusts app IDs or titles. | Matching titles or app IDs. Granting privileges by PID alone. |
| D5 | Desktop and installation compositions are created on prepare and destroyed on retire. Shared components stay owned by `ShellComposition`. Clipboard history storage moves to shared ownership, and only its picker stays desktop-owned. | No inactive presentation is retained indefinitely, the lifetime is explicit, and clipboard history survives switching. | Building the full desktop and hiding parts behind flags. |
| D6 | Accelerators route through the stable `ShellComposition` and check the active presentation when invoked. They never capture presentation pointers. | Removes the dangling-capture defect in `CompositorShell::initShell`. | Rebinding lambdas on each commit, which is error-prone across failures. |
| D7 | `PresentationTransition` is a pure value model (state, generation, pending waiters, decisions). `ShellTransition` applies its decisions to components. | The state rules can be property-tested deterministically without a GPU. There is no generic state-machine framework. | Encoding state in object existence. A framework. |
| D8 | The installer keeps one process and one window. The compositor suspends the window through the scope. On return, the compositor emits `InstallationRequested(generation)`. The installer resets its workflow and answers `installationPrepared(generation)`, and the commit follows the installer's next frame. | Window continuity, observable readiness, stale-generation safety. | Re-launching the installer. Fixed delays. |
| D9 | `org.tilanux.LiveShell` stays the live-only, installer-verified interface and is extended in place. It is published only while `/run/live/medium` exists. | Both ends are in this repository. No new service or process is needed. | A new D-Bus service. A generic shell-control interface. |
| D10 | Property tests use RapidCheck (`librapidcheck-dev`, BSD-2-Clause, Debian) through `rc::gtest` as a test-only build dependency. Fuzzing uses Clang libFuzzer in the diagnostics workflow. | Established libraries available in Debian. GoogleTest is already in use. | A hand-written generator framework. |
| D11 | After a successful installation in the session, the restored installation presentation shows the existing Result page (Restart Now / Keep Trying) instead of the chooser. | Avoids inviting a second installation onto the disk that was just deployed. The job state comes from the Installation_Service. | Always showing the chooser. |
| D12 | The installation `Window` menu is retained and lists only installation-context windows. | The mandate does not list it for removal, and it gives a keyboard route between the installer and open utilities. | Removing it. |
| D13 | Candidate workflows accept an integration-branch ISO only when the ISO run's `head_sha` equals the commit the verification run was dispatched on, and its branch equals that run's ref. | Strengthens provenance instead of weakening it. Production publication stays main-only. | Dropping the branch check. |

## Architecture

### Target source organization

Top-level component directories use PascalCase. Component-internal directories keep the existing lowercase convention (`src`, `tests`, `data`, `po`). Final file and class names follow the actual code. The names below record the intended ownership.

| Current location | Target location | Package (unchanged) |
|---|---|---|
| `System/Library/Frameworks/Foundation` (incl. `LaunchServices`) | `System/Frameworks/Foundation` | tilanux-foundation |
| `System/Library/Frameworks/TilanuxUI` (`src/ui`, `src/wayland`) | `System/Frameworks/TilanuxUI` | tilanux-toolkit |
| `System/Library/Frameworks/TilanuxUI/src/CoreGraphics` | `System/Graphics/CoreGraphics` (second manifest directory of tilanux-toolkit) | tilanux-toolkit |
| `System/Library/Frameworks/SystemServices` | `System/Frameworks/SystemServices` | tilanux-framework |
| `System/Library/CoreServices/WindowServer` (minus `SystemUIServer`) | `System/Graphics/Compositor` | tilanux-compositor |
| `System/Library/CoreServices/WindowServer/SystemUIServer/shell` | `System/Shells/*` (second manifest directory of tilanux-compositor) | tilanux-compositor |
| `System/Library/CoreServices/LoginWindow` | `System/Services/DisplayManager` | tilanux-dm |
| `System/Library/CoreServices/FileServices` | `System/Services/FileServices` | file-services |
| `System/Library/CoreServices/DesktopPortals` | `System/Services/DesktopPortals` | xdg-desktop-portal-tilanux |
| `System/Library/Services/Session` | `System/Services/Session` | tilanux-core |
| `System/Library/Services/ComputerUse` | `System/Services/ComputerUse` | tilanux-computer-use |
| `System/Library/Protocols` | `System/Protocols` | tilanux-protocols |
| `System/Library/Compatibility/Qt` | `System/Compatibility/Qt` | qt-plugins |
| `System/Library/Resources/{Icons,Wallpapers,Branding}` | `System/Resources/{Icons,Wallpapers,Branding}` | icons, wallpapers |

**`System/Shells`** (compiled into `tilanux-compositor`):

| Component | Responsibility | Source origin |
|---|---|---|
| `Hosting` | Embedded shell host, shell windows, shell input, drag, text input, window rendering | `shell/Shell*`, `WindowRenderer` |
| `Composition` | `ShellComposition` (owner of shared components), `ShellTransition`, `PresentationTransition` model, accelerator routing | `composition/ShellComposition*`, parts of `CompositorShell.cpp` |
| `Desktop` | `DesktopPresentation`, Dock, Launchpad, clipboard picker, desktop notification UI, desktop menu commands, Files desktop surface request | `composition/DesktopShell*`, `dock`, `launchpad`, `clipboard/ClipboardPicker*` |
| `Installation` | `InstallationPresentation`, installer connection and verification, installation menu commands, utility stack policy, recovery surface | `composition/InstallationShell.cpp`, installation parts of `AppMenusModel` |
| `Menus` | Menu bar rendering, application menu model and view, DBus/Gtk menu import, popups | `menubar` (non-indicator parts) |
| `SystemIndicators` | Control center, status panels, battery, brightness, Wi-Fi, input source, device usage, tray and status notifier items, VPN notices, media controls | `controlcenter`, indicator parts of `menubar` |
| `Wallpaper` | Wallpaper rendering, cache, motion playback, bar backdrop | `wallpaper` |
| `Notifications` | Notification server, settings, models, cards, popups, centre | `notification` |
| `Clipboard` | Clipboard history store, monitor and its D-Bus service | `clipboard/ClipboardHistory*`, `ClipboardMonitor*`, `ClipboardStore*` |
| `ApplicationTracking` | Applications, running applications, task manager, task windows, badges | `common/Applications*`, `RunningApplications*`, `TaskManager*`, `TaskWindows.h`, `WmTaskWindows*`, `ApplicationBadges*`, `CountBadge*` |
| `ScreenCapture` | Capture overlay, toolbar, grabber, recording, notifier | `screenshot` |
| `AuthorizationPrompts` | Secret agent, secret dialogs, Bluetooth pairing, VPN secret fields | `secrets` |
| `OnScreenDisplay` | OSD levels and track | `osd` |
| `NotResponding` | Not-responding sheets | `notresponding` |
| `SecurePresentation` | Login and lock-screen views, where they can be separated from the authentication backends that stay in the compositor | `src/auth/AuthUI*`, `AuthView*` |

The remaining `shell/common` helpers (`FileThemeIcon`, `MimeIcons`, `FileThread`, `ListModel`, `SyncedList`, `SenderFilter`, `ServiceOwner`, `TextMatch`) move to the component that owns their use. A helper with several shell consumers joins `Hosting` under a precise name. `common` is removed.

**`System/Graphics/Compositor`** keeps its existing internal groups (`wayland`, `wm`, `scene`, `render`, `display`, `input`, `xwayland`, `cursor`, `decoration`, `clipboard`, `accelerators`, `session`, `auth`, `capture`/`computer_control`, `media`, `ipc`, `backend`). Vague groups are renamed after their contents: `core` holds the composition root `CompositorShell`, the main loop, options and preferences, and `embedded` holds the shell surface host. `CompositorShell` keeps only compositor wiring. Shell construction and accelerator targets move to `Shells/Composition`.

**Frameworks corrections**

- Foundation: `BlockDeviceLock.h` keeps `lockDisk()`/`DiskAccess`. `reserveLiveSession()` moves to `LiveSessionReservation.h` and reuses the same locking primitive. All four consumers migrate.
- TilanuxUI `src/ui` is grouped as `application`, `windows`, `controls`, `layout`, `containers`, `navigation`, `menus`, `presentation` (dialogs, sheets, toasts), `text`, `input`, `appearance`, `drawing`, `animation`, `accessibility` and `platform`. The groups apply where files exist, and empty groups are not created. `src/wayland` becomes `platform/wayland`. The header map (D2) preserves `ui/*.h` and the installed paths.
- SystemServices: `SystemConfiguration` subdirectories are named by domain (`Accounts`, `Network`, `Bluetooth`, `Audio`, `Appearance`, `Displays`, `DateTime`, `Power`, `Fingerprint`, `Packages`, `Storage`). Exported targets and installed include paths stay the same. `CoreServices` is renamed for its contents (system information readers) and its notifications client joins the notifications domain. Shared account validation moves from installer `common/Installer.cpp` into `Accounts`. Shared storage identity, description and capacity code moves from Disk Utility `udisks/{Identity,Describe,Parse}` into `Storage`, limited to what the installer, Disk Utility and Files actually share.

**Applications.** Files separates `desktop` (desktop surface ownership and LiveShell request following) from browsing. Disk Utility separates discovery (`udisks` model, tree, properties), planning (`ErasePlan`, `PartitionPlan`), execution (`Operations`, `PlanRunner`, guards) and presentation (`views`, `dialogs`). System Settings consumes `Accounts`, `Network`, `Displays` and the other domain clients instead of private copies. Terminal keeps its engine, subprocess management and rendering. Other applications are reviewed and changed only where responsibility mixing or defects justify it.

**`Distribution/Installer`**

| Directory | Contents |
|---|---|
| `application/` | `Main.cpp` (startup, single instance, activation convergence), `InstallerWindow`, `InstallerMenuCommands`, `InstallationWorkflow` (step logic, restore), `InstallationClient` (renamed `Backend`), `DestinationDiscovery`, `LanguageConfiguration`, `RegionalConfiguration`, `pages/`, `views/` |
| `contracts/` | `InstallationRequest` (`Options`, map encoding, validation entry points) and `DiskLayout`/`PartitionPlan` encoding (from `common/`) |
| `service/` | `Main`, `InstallationRequestHandler` (from `InstallerService`), `InstallationExecution` (orchestration from `InstallJob`), `TargetPreparation`, `PartitionCreation`, `TargetMounts`, `SystemImageExtraction`, `TargetConfiguration`, `AccountCreation`, `LivePackageRemoval`, `BootloaderInstallation`, `InitramfsGeneration`, `StorageDeviceDiscovery` (`Disks`), `DiskLayoutReading` (`Layout`), `PartitionPlanning` (`Plan`), `PowerInhibition` (`KeepAwake`), D-Bus/systemd/polkit data |
| `data/`, `po/`, `tests/` (+ `tests/fuzz/`) | Resources, translations, tests |

### Runtime architecture

```mermaid
flowchart LR
  subgraph Compositor["tilanux-compositor (one process)"]
    WM["Window_Manager\n(presentation scope, utility stack)"]
    subgraph Shells["System/Shells"]
      SC["ShellComposition\n(shared: wallpaper, menu bar, indicators,\nnotifications service, clipboard history, OSD,\nprompts, capture)"]
      ST["ShellTransition\n(PresentationTransition model)"]
      IP["InstallationPresentation"]
      DP["DesktopPresentation"]
    end
  end
  INS["tilanux-installer\n(one process, one window)"]
  SVC["org.tilanux.Installer\n(privileged service)"]
  FILES["Files\n(desktop surface)"]
  APPS["Ordinary applications"]
  SC --> ST
  ST -->|prepare/commit/retire| IP
  ST -->|prepare/commit/retire| DP
  IP <-->|org.tilanux.LiveShell| INS
  ST -->|Running / State| SVC
  INS -->|install requests| SVC
  DP -->|DesktopRequested| FILES
  ST -->|setActivePresentationScope| WM
  APPS --- WM
```

### Transition sequence (desktop to installation)

```mermaid
sequenceDiagram
  participant L as Desktop launcher
  participant I2 as tilanux-installer (new)
  participant I as tilanux-installer (existing)
  participant T as ShellTransition
  participant W as Window_Manager
  L->>I2: launch
  I2->>I: activateWindow (org.tilanux.InstallerWindow)
  I2-->>L: exit 0
  I->>T: showInstallation()
  T->>T: validate caller + state, generation g
  T->>I: InstallationRequested(g)
  I->>I: restore workflow (chooser/result), refresh disks
  I->>T: installationPrepared(g) after frame commit
  T->>W: setActivePresentationScope(Installation) + menus, wallpaper, focus (one scene update)
  T->>T: retire DesktopPresentation, DesktopRequested(false)
  T-->>I: reply true, PresentationChanged(installation, g)
```

When no installer process exists, the launched process acquires `org.tilanux.InstallerWindow`, reads `presentation()`, and calls `showInstallation()` itself. Its window starts in the Installation scope, which stays hidden until commit.

## Components and Interfaces

### PresentationTransition (pure model, `Shells/Composition`)

```cpp
enum class PresentationState { Starting, InstallationActive, PreparingDesktop, DesktopActive,
                               PreparingInstallation, TransitionFailed };
enum class Destination { Installation, Desktop };
enum class JobState { Idle, Active, Uncertain };   // derived from Installation_Service only
struct TransitionDecision { enum Kind { Begin, Join, Reject, Commit, Abort, Ignore } kind; uint32_t generation; };

class PresentationTransition {
public:
    TransitionDecision request(Destination, JobState, bool securePresentation);
    TransitionDecision ready(uint32_t generation);      // destination readiness
    TransitionDecision failed(uint32_t generation);     // preparation failure or deadline
    PresentationState state() const;
    Destination committed() const;                      // last committed presentation
    std::optional<uint32_t> pending() const;
};
```

Rules:
- `request` returns `Begin` (new generation) only from a committed state with no pending transition, a destination different from the committed one, a non-secure session and, for Desktop, `JobState::Idle`.
- `request` returns `Join` for the same destination while pending, and `Reject` for the opposite destination.
- `ready` and `failed` with a non-pending generation return `Ignore`.
- `failed` restores the committed state (the source), passing through `TransitionFailed`.
- `Starting` accepts only `request(Installation)` on live boot, or commits `DesktopActive` directly on an installed system.

### ShellTransition (`Shells/Composition`)

- Owns the `PresentationTransition` model, the pending D-Bus replies for joined requests, a failure deadline timer (failure detection only, never synchronization) and a `base::WeakPtrFactory`.
- Owns `std::unique_ptr<InstallationPresentation>` and `std::unique_ptr<DesktopPresentation>`. At most one is committed. The destination exists only between `Begin` and commit or abort.
- Commit order: (1) `WindowManager::setActivePresentationScope`; (2) menu command set; (3) work-area reservations; (4) wallpaper policy and banner suppression; (5) focus. All happen inside one scene change callback. After that: (6) emit `PresentationChanged`, reply to waiters; (7) post the retirement of the outgoing presentation to the main loop after the frame. Retirement disconnects subscriptions before destruction.
- Observes the Installation_Service `Running` property, which the existing code already watches. If the service cannot report authorization in progress, a read-only `State` property (`idle|authorizing|running|succeeded|failed`) is added to the existing service. A missing owner during a known job, or an unanswered query, maps to `JobState::Uncertain`.

### InstallationPresentation (`Shells/Installation`)

- Composition: static wallpaper policy, installation menu commands, installer association, utility stack policy, recovery surface.
- Installer association: D-Bus owner of `org.tilanux.InstallerWindow` → `GetConnectionUnixProcessID`, then `/proc/<pid>/exe` equivalence and the process start time to guard against PID reuse. Windows whose Wayland client credentials match are assigned the `Installation` scope.
- Readiness: installer window mapped and an `installationPrepared(g)` with the matching generation, followed by one committed frame.
- Utility launch: `launchUtility(id)` creates a shell activation token, records `token → UtilityStack`, and launches `tilanux-terminal` or `tilanux-disk-utility` through `ApplicationLauncher::launchSystem(id, {}, done, token)`. Disk Utility is launched at the installer's request through `LiveShell.launchUtility("tilanux-disk-utility")` from the verified installer connection. Terminal is launched from the menu bar. A launch failure reports through the installer alert (Disk Utility) or a shell alert (Terminal).
- Recovery surface: the existing alert is unchanged (Retry, Try Tilanux).

### DesktopPresentation (`Shells/Desktop`)

- Owns Dock, Launchpad, clipboard picker, notification UI, desktop menu commands and desktop shortcut targets. Registers and unregisters the Dock and Launchpad D-Bus services with its own lifetime.
- Readiness: the Dock window is mapped, every output's Files desktop surface is mapped (Desktop-role windows from the trusted Files connection), and the wallpaper is ready. The desktop windows are prepared in the `Desktop` scope, which stays hidden while installation is active.
- Destruction: unregister services, remove panels from the menu bar, clear callbacks, then destroy members in reverse order.

### Window_Manager presentation scope (`System/Graphics/Compositor/src/wm`)

```cpp
enum class PresentationScope { Desktop, Installation, System };
void Window::setPresentationScope(PresentationScope);             // default Desktop
void WindowManager::setActivePresentationScope(PresentationScope);
bool WindowManager::inActivePresentation(const Window&) const;    // System || scope == active
```

- An out-of-scope window is excluded from scene visibility (a separate flag that does not alter user hide or minimize state), hit testing, keyboard focus, activation, MRU, switcher, overview, task lists and window menus. Its geometry, stacking position and client state are untouched. Frame callbacks are throttled as for other invisible windows.
- Activation requests from out-of-scope windows are refused and leave the active window unchanged.
- On scope change, focus goes to the most recent focusable window in the new scope.
- System scope is assigned to System_Surfaces by their existing trusted roles (authorization agent, secret prompts, OSD, notifications, privacy indicators, secure presentation).
- Child windows inherit their parent's scope.

### Utility stack (`Shells/Installation` policy, `wm` mechanics)

- Windows activated with a recorded installation token join the stack, and their children inherit membership. Stack windows are placed by `placeUtility(workArea, installerRect, size, depth)`: centered over the installer, cascaded by depth, clamped into the work area. They stack above the installer and below System_Surfaces. Interactive move and minimize are disabled. Resize and maximize stay within the work area.
- When a stack window closes, focus moves to the topmost remaining stack window, or to the installer when the stack is empty.
- On Desktop commit, stack windows switch to `Desktop` scope and lose their constraints.

### Menu commands

- `Menus` renders the bar. `AppMenusModel` receives a contextual command set from the active presentation instead of `setInstallation(std::function)`.
- Installation command set: the Tilanux menu (About Tilanux, Try Tilanux, Restart…, Shut Down…), the active application's native menus (the installer exports About Tilanux Installer and Return to Utilities, without Quit Installer), Edit, a direct `Terminal` heading that launches on activation, `Window` (installation windows only), and on the right input source, Wi-Fi, battery and clock. Try Tilanux, Restart and Shut Down are disabled while `JobState != Idle`.
- `MenuBarWindow::activateDesktop()` and `m_installation` are replaced by `setConfiguration(Installation|Desktop)`, which works in both directions and is applied at commit. Bar height and item sets follow the existing values of each configuration.

### LiveShell D-Bus interface (live only, `/LiveShell`, `org.tilanux.LiveShell`)

| Member | Caller | Semantics |
|---|---|---|
| `presentation() → s` | any | Current Presentation_State name |
| `tryDesktop() → b` | verified installer | Request Desktop. Replies after commit or failure. Joins a pending request. |
| `showInstallation() → b` | verified installer | Request Installation. Same reply semantics. |
| `installationPrepared(u)` | verified installer | Readiness for generation `u` |
| `launchUtility(s) → b` | verified installer | Launch `tilanux-disk-utility` into the utility stack |
| `desktopRequested() → b` | Files | Existing |
| signal `PresentationChanged(s, u)` | — | After commit or abort |
| signal `InstallationRequested(u)` | — | Installer must restore its workflow and report readiness |
| signal `DesktopRequested(b)` | — | Existing Files contract |
| signal `TryRequested()` | — | Shell menu Try Tilanux, which the installer confirms |

`desktopActive` is removed. The object is not published when `/run/live/medium` is absent.

### Installer application (`Distribution/Installer/application`)

- `Main.cpp`: on a live system, every start path converges on `InstallerActivation::requestInstallation()`, either directly or through `activateWindow` on the existing instance. On a non-live system, the installer exits with an explanatory message, because it is purged from the installed system and the desktop-window mode is removed. `openLive` is removed.
- `InstallationWorkflow::restore(const WorkflowState&, bool succeeded) → WorkflowState`: keeps the language and non-sensitive preferences; clears passwords, plan, selected device and snapshot; sets the step to `Utilities`, or to `Result` when succeeded.
- `tryDesktop`: confirms when the workflow holds configured choices, disables the content while pending, and keeps the process and window alive on success.
- `requestQuit` and close: ignored while a job is active or a transition is pending; confirm return to the chooser from configured steps; from the chooser or language step, offer Try Tilanux.
- `InstallationClient` (renamed `Backend`): unchanged D-Bus contract, plus the `State` read if it is added.

## Data Models

- `PresentationState`, `Destination`, `JobState`, `TransitionDecision`: see above. The generation is `uint32_t`; on wrap-around it skips 0, and 0 means none.
- `WorkflowState`: `{ Step step; std::string language; std::string timeZone; AccountDraft account /*passwords as secure strings*/; std::optional<DestinationChoice> destination; std::optional<PartitionPlanDraft> plan; bool manual; }`.
- `UtilityStackEntry`: `{ uint64_t windowId; uint32_t depth; std::optional<uint64_t> parent; }`.
- Installation request and partition contracts: the existing `installer::Options`, `DiskLayout` and `PartitionPlan` with their `toMap`/`fromMap` encodings, relocated unchanged.
- Component manifest line: `project version dir[,dir…]`. `-` means no directory.

## Error Handling

| Condition | Handling |
|---|---|
| Desktop preparation fails or its deadline expires | Abort generation. Destroy the partial `DesktopPresentation` (services unregistered, `DesktopRequested(false)`). Keep installation committed. The installer shows "The live desktop could not start." with Retry. |
| Installation preparation fails (installer absent, no readiness) | Abort. Desktop stays. A notification explains the failure, and the next launcher activation retries. |
| Installer exits during the installation presentation | Show the existing recovery surface (Retry / Try Tilanux). |
| Installer exits during the desktop presentation | No visible change. The next activation launches a new installer in the same session. |
| Installer exits during a pending transition | Abort the generation and reply false to waiters. |
| Conflicting request | `Reject` with a false reply. The pending transition continues. |
| Installation_Service lost or uncertain | `JobState::Uncertain`: reject Desktop, disable Try, Restart and Shut Down, and do not offer a new installation until reconciled. |
| Utility launch failure | Alert in the owning surface. The installer keeps focus. |
| Files desktop surface crash while the desktop is active | The existing Files restart re-maps it. Readiness is not re-entered. |
| Output hotplug during a transition | Readiness counts the outputs present at commit. Work areas are recomputed by existing output handling. |
| Subprocess failure in the Installation_Service | The stage stops, mounts and inhibitors are released through RAII, and `Finished(false, reason)` reports which target regions may have been modified. No rollback is claimed. |
| Stale storage plan or changed identity | The service rejects before writes. The installer routes to destination selection with fresh review. |

## Testing Strategy

The suites use GoogleTest and the existing fixtures (headless compositor, GPU shell tests, private D-Bus fixtures, fake UDisks), RapidCheck for properties, libFuzzer for decoders, and QEMU/KVM through `boot.py`.

- **Property tests (RapidCheck, ≥100 iterations each, tag `Feature: installer-shell-integration, Property N: …`)**: one test per property below. They cover the transition model, scope filtering (WindowManager fixture without GPU), utility stack trust, placement and focus, workflow restore, request and layout codecs, plan safety, live-package selection and account suggestion validity.
- **Example tests**: menu command sets per presentation and job state; quit and close behavior per installer state; lock and reservation separation; LiveShell absence on non-live systems; utility constraints; launch failure; updated handoff expectation; Result page after success.
- **Integration (GPU shell tests, extended `ShellGPUPixelTest`)**: every lifecycle case in Requirement 23.2 with post-transition assertions; a 20-cycle bidirectional stress test that samples RSS, FD count, thread count, Wayland surfaces, embedded surfaces, subscriptions, timers, shortcuts, D-Bus names, work areas and GPU texture counts after a warm-up cycle and fails on monotonic growth; runs under ASan+UBSan. Captures cover first frame, both presentations and mid-transition frames, compared for blank or flash frames.
- **Fault injection**: the installation service orchestration runs behind its existing command-runner seam with failing stages, verifying cleanup, truthful partial-state reporting and no premature success.
- **Static analysis**: a new dispatch-only `diagnostics.yml` builds compile databases through `Developer/Tools/build.sh` and runs `clang-tidy` (`clang-analyzer-*`, `bugprone-*`, `cert-err33-c`, selected `cppcoreguidelines` lifetime, `performance-*` correctness subsets), `cppcheck --enable=warning,performance,portability` and GCC `-fanalyzer` on installer, shells and storage code. It records the `e8783bbd` baseline and reports the difference.
- **Sanitizers**: `build.sh --sanitize address,undefined` (LSan via ASan) and a separate `--sanitize thread` job for compositor, shells, installer, Session and storage tests. The `lsan-suppressions` entries are reviewed so each stays narrowly scoped to a verified external library.
- **Fuzzing**: libFuzzer targets under each owning component's `tests/fuzz` for `optionsFromMap`, `layoutFromMap`/plan validation, `parseSfdisk`/lsblk JSON, D-Bus variant conversion, `base::Settings`/PropertyList parsing and desktop entry parsing, plus the existing `ProtocolFuzzer`. Corpora and reproducers are committed as fixtures.
- **VM (`boot.py`, `candidate-vm.yml`)**: separate `firmware` and `partitioning` dimensions; scenarios `installation`, `reversible` and `failures`; disposable qcow2 disks with protected-partition fixtures and hashed contents; guest-side evidence of PIDs, start times, `XDG_SESSION_ID`, compositor instance ID and Wayland socket inode collected over the existing serial channel; installed-target inspection before boot; media-free boot, login and functional checks.
- **Not property-tested**: source layout, packaging, UI rendering, IaC/workflow changes and side-effect-only service stages, which are covered by smoke checks, examples, integration and VM tests.


## Correctness Properties

Each property maps to exactly one RapidCheck test that runs at least 100 iterations.

### Property 1: Transition model safety

*For any* sequence of requests, job states, secure-presentation flags, readiness reports and failures applied to `PresentationTransition`: at most one transition is pending; a request for the pending destination returns `Join` with the pending generation; a request for the opposite destination returns `Reject` without changing the pending generation; the committed presentation changes only on `ready(g)` where `g` is the pending generation; reports carrying any other generation return `Ignore` and change nothing; `failed(g)` for the pending generation restores the committed presentation that existed before the transition began; and `request(Desktop)` never returns `Begin` while the job state is `Active` or `Uncertain`, and no request returns `Begin` during secure presentation.

**Validates: Requirements 5.5, 8.1, 8.3, 8.4, 8.5, 8.6, 8.7, 9.2, 9.7, 18.5**

### Property 2: Workflow restore discards sensitive state

*For any* `WorkflowState`, `restore(state, succeeded)` yields the same language and time zone, empty passwords, no destination, no plan, and step `Utilities` when `succeeded` is false or `Result` when it is true; the restored step is never a destination, partition, account, summary or progress step.

**Validates: Requirements 10.5, 10.7**

### Property 3: Presentation scope invariant and round trip

*For any* set of windows with generated scopes, geometry, stacking order and focus, and any sequence of active-scope changes and activation requests: a window is visible, hit-testable, activatable and listed in task tracking if and only if its scope is `System` or equals the active scope; activation requests from out-of-scope windows leave the active window unchanged; and switching from `Desktop` to `Installation` and back restores identical geometry, stacking order, user hide and minimize state and focused window for every desktop window.

**Validates: Requirements 11.2, 12.1, 12.2, 12.3, 12.4**

### Property 4: Utility stack membership requires trusted activation

*For any* window with a generated application identifier, title and process, the window joins the utility stack only if it presented an activation token recorded by the Installation_Presentation or is a child of a stack member.

**Validates: Requirements 12.5**

### Property 5: Utility stack placement and focus

*For any* work area, installer geometry, requested utility sizes and sequence of utility openings and closings: every placed utility rectangle lies inside the work area and is no larger than its requested size or the work area; and after each closing the focused window is the topmost remaining stack window, or the installer window when the stack is empty.

**Validates: Requirements 15.1, 15.3**

### Property 6: Request and layout encoding round trip

*For any* valid `installer::Options` and `DiskLayout`, decoding the encoded map yields an equal value; *for any* generated variant map with missing, mistyped or out-of-range fields, decoding returns `std::nullopt` without undefined behavior.

**Validates: Requirements 16.1, 22.1**

### Property 7: Partition plan safety

*For any* generated disk layout, including extreme sizes and offsets, and any generated partition plan: a plan accepted by validation has non-overlapping partitions inside the disk's usable bounds with no arithmetic overflow, and leaves every protected or unselected existing partition unchanged; and *for any* generated change to the destination's identity, snapshot or partition layout after acceptance, revalidation rejects the plan.

**Validates: Requirements 16.2, 16.3, 16.5**

### Property 8: Live package selection is exact

*For any* generated `dpkg-query` output that mixes installed, deinstalled, unknown and malformed lines, `installedPackages` returns exactly the live-package names whose status is installed, with no duplicates and no names outside `livePackages()`.

**Validates: Requirements 17.2**

### Property 9: Account suggestions are valid

*For any* generated Unicode full name, `suggestedUserName` returns an empty string or a name that `isValidUserName` accepts and that is not a system account, and `suggestedHostName` of that name returns an empty string or a name that `isValidHostName` accepts. The shared validation returns identical results to installer and System Settings callers.

**Validates: Requirements 4.5**
