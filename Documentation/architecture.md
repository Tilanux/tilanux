# Architecture

How the Tilanux desktop is put together: the processes that run, the
libraries they share, the Wayland protocols between them, and the path a
frame and an input event take through the system. It is written for people
who want to read or change the code, and assumes some familiarity with Linux
and Wayland.

![The Tilanux system in tiers: kernel, system services, desktop processes, libraries and applications](images/architecture/overview.svg)

## Principles

A few decisions shape everything below:

- **One compositor.** Tilanux runs only on its own Wayland compositor,
  `tilanux-compositor`. Window management, rendering, input, the lock and
  login screens and the whole desktop shell live in that one process. There
  is no X11 session and no support for other compositors.
- **Native presentation.** TilanuxUI owns application, window, view,
  control, text, animation and command dispatch. The embedded shell uses
  the same framework as Wayland clients.
- **Shared protocols.** The `tilanux-protocols` package installs the XML
  in `System/Protocols`. Both sides use those definitions.
- **No desktop frameworks underneath.** Tilanux uses no KDE Frameworks,
  Plasma, KWin, GNOME or GIO components. It talks to the standard system
  services (systemd, D-Bus, NetworkManager, BlueZ, UPower, PipeWire, polkit,
  PackageKit) directly, through its own clients.
- **Third-party applications fit in.** GTK, Qt, Chromium and Electron
  applications run as ordinary Wayland clients, X11 applications through
  Xwayland, and sandboxed applications through `xdg-desktop-portal`.

Much of the compositor and the toolkit follows the structure of Chromium's
Exo, Ash, Ozone, Viz and `views` code, reimplemented for this desktop.

## Repository layout

The [component manifest](../Distribution/Debian/versions) associates each source
package with its directory. A package built from several directories lists
them comma-separated; the first is the CMake source root, which compiles the
others into the same build. `tilanux-toolkit` compiles
`System/Graphics/CoreGraphics` with TilanuxUI, so both share the private Skia
link, and `tilanux-compositor` compiles `System/Shells` with the compositor.
Debian control files supply the dependency graph. The
[build guide](building.md) covers component selection and installation.

The source tree is grouped by responsibility. Package names, executables,
application and desktop IDs, D-Bus names, Wayland protocol IDs, installed
headers, CMake exports and SONAMEs do not depend on it.

| Directory | Owns |
|---|---|
| `System/Frameworks/Foundation` | Event loop, D-Bus, processes, preferences, disk locking and live-session reservation, LaunchServices |
| `System/Frameworks/TilanuxUI` | The UI toolkit, grouped as `application`, `windows`, `controls`, `layout`, `containers`, `navigation`, `menus`, `presentation`, `text`, `input`, `appearance`, `drawing`, `animation` and `platform` |
| `System/Frameworks/SystemServices` | `SystemConfiguration` clients by domain (`Accounts`, `Appearance`, `Audio`, `Bluetooth`, `DateTime`, `Displays`, `Fingerprint`, `Network`, `Packages`, `Power`), `SystemInformation`, `DocumentServices`, `Localization` |
| `System/Graphics/Compositor` | Compositor mechanisms: Wayland, outputs, rendering, scene, window management, input, Xwayland, session, lock and login screen, screen capture. It holds no installation or desktop policy |
| `System/Graphics/CoreGraphics` | Geometry, images, drawing and GPU objects |
| `System/Shells` | The shells compiled into the compositor, one directory per component (see below) |
| `System/Services` | `Session`, `DisplayManager`, `FileServices`, `DesktopPortals`, `ComputerUse` |
| `System/Protocols`, `System/Compatibility/Qt`, `System/Resources` | Wayland XML, the Qt platform theme, icons, wallpapers and branding |
| `Distribution/Installer` | `application` (the installer UI), `contracts` (request and partition plan encoding shared with the service), `service` (the privileged installation engine) |

The source packages built from the tree:

| Component | What it is |
|---|---|
| `tilanux-foundation` | Event dispatch, D-Bus, processes, preferences and application registration |
| `tilanux-ui1` | TilanuxUI and CoreGraphics |
| `tilanux-framework` | Service clients, system information, resource sampling, files and PDF documents |
| `tilanux-compositor` | Wayland compositor, window manager, renderer, lock and login screen, and the shells from `System/Shells` |
| `tilanux-core` | The session, the app runtime, the services daemon, polkit agent, privacy service, screen recorder |
| `tilanux-dm` | Display manager |
| `tilanux-file-services` | Mounts and persistent file operations |
| `tilanux-system-information` | Hardware and operating system summary |
| `filemanager` | File manager; its daemon also draws the desktop icons and the file dialogs |
| `xdg-desktop-portal-tilanux` | Portal backend: settings, file chooser, idle inhibition, screen cast |
| `qt-plugins` | Platform theme and image formats for third-party Qt 6 applications |
| `tilanux-computer-use` | MCP server that lets agents see and use the desktop, with the user's consent |
| `tilanux-installer` | Installs the live system onto a disk |
| Applications | `settings`, `terminal`, `text-editor`, `preview`, `video-player`, `calendar`, `calculator`, `clock`, `disk-utility`, `system-monitor` |
| Data | `icons`, `wallpapers`, `plymouth-theme` |
| `packaging` | Debian packaging, the APT repository workflow and the live ISO |
| `tilanux` | Project overview and this documentation |

The binary package `tilanux-system` installs the system product. The old
`tilanux-desktop` package depends on it for upgrades.

## From power on to the desktop

![tilanux-dm starts the login screen and, after login, tilanux-session, which starts the rest in order](images/architecture/session.svg)

### Login

`tilanux-dm` is a root daemon on the system bus
(`org.tilanux.DisplayManager`). It starts the login screen, which is the
compositor itself started as `tilanux-compositor --login` on VT1, and talks
to it over greetd's protocol. When the user logs in, the daemon starts
`tilanux-dm-helper`, which runs PAM and then the session the user picked: a
Tilanux session, or any other `wayland-sessions` entry.

The session runs on VT2. Only one VT at a time owns the display, so a
handover is a VT switch. Before it, the display manager puts the target VT in
graphics mode: the screen keeps the last frame instead of showing the text
console, until the next compositor takes the display and commits its first
frame. Before logging out, the session asks the display manager to switch back
to the login screen, so the login screen is up before the session ends.

The login screen shows the chosen account's wallpaper. The user's home may be
closed or encrypted, so the display manager keeps a world-readable copy of it
under `/var/lib/tilanux-dm/`.

### The session

`tilanux-session` starts the desktop in a fixed order:

1. **The compositor.** It gets the Wayland socket name, a pipe it writes to
   once it is ready (`--ready-fd`), and a control socket for the desktop's
   trusted connection (`--shell-control-socket`). The shell starts inside it.
2. **The session daemons**, once the compositor is ready:
   `tilanux-appruntime` first, because it owns every application start, then
   `tilanux-services`.
3. **The desktop**, once `org.tilanux.Services` is on the bus:
   `tilanux-filemanager --daemon --desktop-socket <fd>`, which draws the
   desktop icons, and `tilanux-polkit-agent`, which asks for administrator
   passwords.
4. **Autostart entries**, through the app runtime.

The session restarts the processes it started when they exit, one second
after the first exit and two seconds more for each restart after it, at most
five times; a process that stayed up for 30 seconds starts a fresh count. The
compositor is the exception: when it exits, the session ends, since there is
no display left to run on.

### Applications

The dock, the launchpad,
the file manager, notifications and agents all ask `tilanux-appruntime`
(`org.tilanux.AppRuntime`), which starts each application as its own child
in a systemd scope of its own. The runtime tracks its launches independently of the windows that appear.
A process handle keeps termination tied to the same kernel process across
PID reuse. Third-party launches may occur outside the runtime.

## Native graphics

CoreGraphics builds geometry and image metadata into `libtilanux-graphics`.
It compiles raster drawing, paths, decoding, blur, GPU contexts and buffer
imports as a separate object target without TilanuxUI headers. The UI
library links those objects with its private Skia build. This keeps Skia
symbols local and gives controls and custom drawing the same caches.
The bitmap test executable links the rendering objects without TilanuxUI.

TilanuxUI resolves theme and icon choices and shapes text. The compositor
retains scene composition, scanout and output scheduling. Embedded shell
windows use the host's current GL context. Texture storage is retired on
the drawing context that created it, including when a client handle
outlives that context.

## tilanux-compositor

The compositor is one process: Wayland server, window manager, renderer,
DRM/KMS output, input, server-side decoration, the lock and login screen, the
application switcher, the overview and desks, rootless Xwayland, and the
desktop shell with the wallpaper. Every source directory builds a static
library (`tilanux-wayland`, `tilanux-wm`, `tilanux-render`, …) linked into
the executable, so each test links only what it exercises.

![Window state, frames and input inside the compositor](images/architecture/compositor.svg)

### Window state

State moves through a fixed chain of layers:

```text
wl_resource  ->  Surface  ->  role (xdg toplevel, subsurface, X11)  ->  wm::Window  ->  scene::Node
 wayland/        compositor/       wm/, xwayland/                         wm/            scene/
```

- **Protocol adapters** (`wayland/`, one per protocol) translate requests and
  hold no window state. The window manager never sees a `wl_resource`.
- **Surfaces** (`compositor/`) keep pending, cached and current state, so a
  subsurface in synchronized mode applies together with its parent.
- **Roles** turn a surface into an xdg toplevel or popup, a subsurface, or an
  X11 window from the built-in window manager for Xwayland.
- **Windows** (`wm/`) are where activation, stacking, placement, modality,
  snapping, maximizing, desks and the overview happen, the same for Wayland
  and X11 windows.
- **The scene** (`scene/`) is one logical tree for all outputs; each output
  renders its own viewport of it.

Shell windows enter the same chain without a client: they are surfaces whose
contents the shell commits from inside the process.

### Frames

Rendering is EGL and OpenGL ES on GBM, with one render target per output.

- **Damage.** Each output repaints only what changed since its buffer was last
  shown, and each buffer is repaired with the damage it missed.
- **Planes.** Before composing, each frame decides which client DMA-BUFs go
  straight onto KMS planes, where the scene and the hardware allow it; only
  the rest is composed with GLES, so a full-screen video or game is not
  composed at all. Imports use explicit synchronization where the client offers it, and
  the cursor is a hardware cursor plane.
- **Effects.** Background blur follows the backdrop-filter model: the scene
  behind a surface is sampled and blurred, clipped to a rounded shape, and the
  client's translucent buffer is drawn over it, so text and icons stay sharp.
  The client owns the tint and the compositor owns the blur; the glass of the
  dock and of popup menus is drawn the same way. The renderer also draws
  window shadows and animates windows opening, closing, minimizing and
  changing size, without ever sending clients intermediate sizes.
- **Scheduling.** An output scheduler decides when each frame begins, on the
  display's own vblank, taken from each flip's timestamp. Demand that arrives
  early in a refresh waits for a draw point at least a third of a refresh
  before the next vblank, and earlier while recent frames took longer to
  draw, so what clients commit in the meantime makes the same frame; later
  demand, such as a key press, is drawn at once. Up to two frames may be in
  flight, so a frame that overruns its refresh costs that one refresh and not
  the next.

Outputs have fractional scales. The compositor always renders at the native
resolution; clients learn their scale through `wp_fractional_scale_v1` and
present buffers of exactly the output's device size through
`wp_viewporter`, which are mapped one to one.

### Input

`libinput` on a `libseat` session feeds the `InputManager`, and one `Seat`
with its pointer, keyboard and touch objects decides where every event goes:
to a shortcut, to the focused client, or to the shell. Keymaps come from
`xkbcommon`. The seat implements pointer constraints and relative motion,
touchpad gestures, touchscreens, drag and drop,
the clipboard and primary selection, and text input, which it relays to the
input method the user picked in Settings. Three-finger swipes switch desks and
open the overview.

### Lock and login screen

The lock screen and the login screen are drawn by the compositor itself;
external lockers are not supported. A password is checked by
`tilanux-auth-helper`, a separate PAM process started for each attempt, so
PAM modules never run inside the compositor.

### Xwayland

X11 applications run in a rootless Xwayland that starts on demand when the
first X11 client connects. The compositor's own window manager for X11
integrates them into the same windows, scene, decorations, animations and
task list as Wayland windows, and bridges the clipboard and drag and drop
between the two.

### Services on D-Bus

The compositor owns `org.tilanux.DisplayConfig` (interface
`org.tilanux.DisplayConfig1`: outputs, arrangement, night light),
`org.tilanux.Mouse1`, `Touchpad1`, `Touchscreen1`, `Keyboard1`,
`InputMethod1`, `Shortcuts1`, `HotCorners1`, `Applications1` and
`ComputerControl1`, and `org.freedesktop.ScreenSaver`, and follows logind for
sleep and session state. Settings changes the compositor's preferences only through these
interfaces.

## The shell inside the compositor

The menu bar with the application menus, the dock, the launchpad, Control
Center and its status panels, notifications, the on-screen display, the
clipboard picker, the screenshot interface, password prompts for networks and
Bluetooth, not-responding sheets and the wallpaper are all part of the
compositor, built from `System/Shells/`. There is no shell process.

| `System/Shells` component | Owns |
|---|---|
| `Hosting` | The embedded shell host, shell windows, input, drag and text input, window rendering, the shell's file thread |
| `Composition` | `ShellComposition` (the components both presentations share), `ShellTransition`, the `PresentationTransition` model, accelerator routing, the installation job watch |
| `Desktop` | `DesktopPresentation`: Dock, Launchpad, clipboard picker, desktop commands, the Files desktop surface request |
| `Installation` | `InstallationPresentation`: the installer connection and its verification, the installation commands, utility launches, the recovery surface |
| `Menus` | The menu bar, application menus and the imported D-Bus and GTK menus |
| `SystemIndicators` | Control Center, status panels, battery, brightness, Wi-Fi, input source, device usage, tray items, media controls |
| `Wallpaper` | Wallpaper rendering, cache, motion playback, the bar backdrop |
| `Notifications` | Notification server, settings, models, cards, banners and centre |
| `Clipboard` | Clipboard history storage, monitor and its D-Bus service |
| `ApplicationTracking` | Applications, running applications, task windows and badges |
| `ScreenCapture`, `AuthorizationPrompts`, `OnScreenDisplay`, `NotResponding`, `SecurePresentation` | Screenshots and recording, network and Bluetooth secret prompts, the OSD, not-responding sheets, the lock and login views |

A shell component never includes another presentation's private code.
Shared logic lives in the component that owns it.

The system menu activates `tilanux-system-information` for **About Tilanux**.
The utility shares hardware discovery with the detailed Settings page.
**More Info…** opens that page with `tilanux-settings -m about`.

Banners appear without taking keyboard focus. **Meta+Alt+N** focuses a
visible banner and pauses its expiration. Use **Tab** to reach its actions,
**Enter** to activate the focused item, **Delete** on the card to dismiss
it and **Escape** to return focus to the application. Banners and history
groups use the same card layout.

This costs something: a crash in the shell ends the session. In return the
shell has no IPC round trips, it animates on the exact frame the compositor
draws, it calls the window manager directly instead of through a
window-management protocol, and it uses less memory than a separate process
would.

How it works:

- Each shell window is a toolkit `EmbeddedWindow` whose frames become the
  contents of a client-less compositor surface. Stacking, the work area,
  focus, desks, the overview and dock auto-hide treat it like any window of
  its role.
- At the start of each output frame, every shell window that asked for a
  frame is rendered by Skia straight into a texture of the compositor's own
  EGL context, in one batch, then committed with its damage like a client's
  buffer.
- Input reaches the shell as one more client of the seat, so grabs, popups,
  the cursor and the lock screen's gate apply to it as to anyone.
- Menus and popups are the toolkit's; the compositor places them against the
  work area as it places xdg popups.

Each part of the shell is a component with its own static library, and each
owns its D-Bus name: `org.tilanux.MenuBar`, `Dock`, `Launchpad`, `Osd`,
`Screenshot`, `Notification`, `ClipboardHistory` and `SecretAgent`, plus the
standard `org.freedesktop.Notifications`, the status notifier watcher and the
application menu registrar that third-party applications use. Nothing in the
shell blocks the compositor's thread: D-Bus calls are asynchronous, files are
read and written on one serial file thread, and pictures decode on the
toolkit's thread pool.

### The wallpaper

`shell::Wallpaper` owns the background: it follows the appearance service
(`org.tilanux.Services.Appearance`, which owns the selection and the
preferences), decodes pictures through `WallpaperCache`, keeps one
`scene::WallpaperNode` per output and judges the primary output's picture
for the menu bar's foreground. The launcher's blur, the lock screen and the
menu bar read it through it; none decodes the selection on its own.

A motion wallpaper is a video (one AV1 MP4 profile, `src/media/MotionProfile.h`)
and a poster of its first frame. The poster is the wallpaper for every
reader of still pictures, the greeter included, so a static wallpaper and
the menu bar's judgement never involve video, and a frame is never read
back to the CPU. The video plays through one `MotionWallpaper` for every
output and the lock screen:

- `decideMotion()` plays it on the lock screen while a display is on, and
  on the desktop once the user is idle (the configured delay), the
  wallpaper is not covered by a fullscreen or maximized window and no idle
  inhibitor is held. Input, a covering window, an inhibitor, the
  preference or the power-saver profile settle it; display off, sleep,
  another session on the seat or a decoder failure halt it.
- `PlaybackClock` advances the timeline at a rate eased between 0 and 1,
  so playback gathers pace and comes to rest on a frame; after some seconds
  at rest the decoder is let go and only the frame on show is kept.
- `MotionDecoder` starts `tilanux-motion-decoder`, a separate unprivileged
  process that decodes with the system's GStreamer VA-API AV1 decoder only,
  and imports the NV12 DMA-BUFs it sends on the compositor's render device.
  A `render::VideoFrame` owns each frame's descriptors and texture; a node
  that drew it fences its last read before the surface returns to the
  decoder. At most four frames are in flight. The helper's frame sink
  answers the decoder's allocation query with GstVideoMeta support and the
  number of frames it holds; the VA decoder refuses DMA_DRM output to a
  sink without the meta, and adds the count to its own reference frames.
- A failure keeps the poster or the last frame. The compositor logs it once
  under the render category (`Motion wallpaper failed: ...`, or the layout
  EGL refused); the helper's stderr, in the same journal, carries the
  GStreamer error with its source and debug detail. When decoding works,
  the compositor logs the first frame's size and DRM layout.

The lock screen draws the desktop node's current frame, so locking and
unlocking continue one timeline.

The desktop icons are not the shell's. The file manager's daemon draws them
in a window with the desktop role, below every application and over the
wallpaper the compositor draws.

## The live session: installation and desktop

The live medium runs one temporary session with one `tilanux-compositor`
process. The installation presentation and the desktop presentation are two
compositions inside it. Switching between them starts no second session,
compositor or login, and asks for no password. On an installed system the
desktop is committed at start and there is no live interface.

### Presentation state

`ShellTransition` (`System/Shells/Composition`) owns the presentation state:
`Starting`, `InstallationActive`, `PreparingDesktop`, `DesktopActive`,
`PreparingInstallation` and `TransitionFailed`. Its rules are kept in
`PresentationTransition`, a value model without side effects.

- Each transition has a generation. A request for the destination already
  pending joins it, a request for the other destination is refused, and a
  readiness report for any other generation is ignored.
- The destination composition is made and prepared while the source stays
  usable. The desktop is ready when the Dock and a Files desktop surface are
  mapped and the wallpaper is ready. Installation is ready when the
  installer's window is mapped, the installer has answered for the
  generation (at the live boot no answer is awaited) and the softened
  wallpaper is prepared.
- The commit happens in one turn: the window manager's active scope, the
  bar configuration and command set, the wallpaper policy and banner
  suppression, then focus. The outgoing composition is destroyed on a later
  turn, after its subscriptions are disconnected.
- A deadline only detects a destination that never became ready. The
  transition is then aborted and the source stays committed.
- No transition starts during the lock or login screen. The desktop cannot
  be requested while the installation job is active or its state is
  uncertain.

The installation job state comes only from `org.tilanux.Installer`: its
`Running` property, which covers authorization and the run. A service that
disappears during a job, or a query left unanswered, makes the state
uncertain. Try Tilanux, Restart and Shut Down stay unavailable until the
service answers again.

`ShellComposition` keeps what both presentations share: the wallpaper, the
menu bar and its indicators, the notification service, clipboard history,
the OSD, the prompts, screen capture and the not-responding sheets.
Accelerators are routed through it and look up the committed presentation
when they run. None of them holds a presentation pointer.

### Presentation scope

Every `wm::Window` has a `PresentationScope` (`Desktop`, `Installation` or
`System`), and the window manager has an active scope. A window outside the
active scope stays mapped and keeps its geometry, stacking position, client
state and the user's hide and minimize state. It is left out of the scene,
hit testing, keyboard focus, activation, the MRU order, the switcher, the
overview, task lists and window menus. Its activation requests are refused.
Transient children take their parent's scope. Shell windows have the
`System` scope unless a presentation claims them, and so do the windows of
the trusted system dialog clients, which the compositor recognizes from the
kernel's view of the client. The menu bar, authorization and secret prompts,
the OSD and notifications therefore appear in both presentations. When the
scope changes, focus goes to the most recent focusable window in scope.

The compositor provides the scope mechanism. The shells decide which window
belongs where.

### The installer

The installer keeps one process and one window for the whole live session.
Its windows join the `Installation` scope from the client's kernel
credentials. `InstallerConnection` verifies the owner of
`org.tilanux.InstallerWindow`: the process the kernel reports for it must run
`/usr/bin/tilanux-installer`, and its start time guards against PID reuse.
Only that connection may change the presentation.

While the desktop is shown, the installer's window is suspended by the scope.
Starting the installer again reaches the running process through
`org.tilanux.InstallerWindow`, and every start path ends in
`requestInstallation()`. The shell emits `InstallationRequested(generation)`.
The installer drops passwords, the partition plan and the disks it read, so
storage is read again, and shows its chooser (or its result page after a
successful installation). It answers `installationPrepared(generation)` once
the restored page has been rendered, and the commit follows. Try Tilanux
keeps the installer running. The installer application menu has no quit
command.

### Utility stack

Terminal, from the installation bar's Terminal heading, and Disk Utility,
requested by the installer through `launchUtility`, start with an activation
token that the compositor issues and records for the utility stack. A window
joins the stack only by presenting such a token, or as a child of a member.
App IDs, titles and PIDs are never trusted for this. Members open centered
over the installer, cascaded and inside the work area. They stack above the
installer and below system surfaces, and they cannot be moved interactively
or minimized. When a member closes, focus goes to the topmost remaining
member, or to the installer. On the desktop commit, members become ordinary
desktop windows.

The installation bar shows the Tilanux menu (About Tilanux, Try Tilanux,
Restart…, Shut Down…), the active application's menus, the Terminal heading,
a Window menu limited to installation windows, and the input source, Wi-Fi,
battery and clock.

### org.tilanux.LiveShell

The shell publishes `org.tilanux.LiveShell` at `/LiveShell` only while
`/run/live/medium` exists.

| Member | Caller | Meaning |
|---|---|---|
| `presentation() → s` | any | The presentation state name |
| `desktopRequested() → b` | Files | Whether the desktop surface is wanted |
| `tryDesktop() → b` | verified installer | Request the desktop; the reply follows the commit or abort |
| `showInstallation() → b` | verified installer | Request installation; same reply semantics |
| `installationPrepared(u)` | verified installer | The workflow is restored for that generation |
| `launchUtility(s) → b` | verified installer | Open Disk Utility in the utility stack |
| `DesktopRequested(b)` | signal | Files shows or drops its desktop surface |
| `TryRequested()` | signal | The shell's Try Tilanux, which the installer confirms |
| `PresentationChanged(s, u)` | signal | After a commit or an abort |
| `InstallationRequested(u)` | signal | The installer restores its workflow and answers |

## Connections and privilege

Privilege belongs to a Wayland connection, never to a user id alone: every
client of a session runs as the same user, so the user id by itself says
nothing.

![What each kind of connection may use](images/architecture/trust.svg)

- **Applications** connect to the public socket and see the public protocols:
  the core and xdg protocols, viewporter, fractional scale, presentation time,
  linux-dmabuf with explicit sync, text input, cursor shape, xdg-activation
  and xdg-foreign, pointer constraints and gestures, idle inhibition, and the
  Tilanux protocols meant for every application, such as
  `tilanux_surface_blur_v1` (blur and glass behind a window) and
  `tilanux_window_hints_v1`.
- **The desktop window** gets a trusted connection. For every start of the
  file manager's daemon, the session makes a socket pair, passes one end to
  the compositor over its control socket and the other to the daemon. Only on
  that connection is `tilanux_shell_v1` visible, which gives a surface the
  desktop role and sends it the work area.
- **Allowlisted programs** are recognized by the user id and the executable
  the kernel reports for the connecting process (`/proc/<pid>/exe`). Screen
  capture (`ext-image-copy-capture`), clipboard data control and computer
  control are offered to them and to no other public client.
- **Private connections** are ones the compositor makes itself: for
  Xwayland, for the input method, and for the screen recorder, which
  captures on a connection the shell hands it.

The session bus carries user preferences. A process resolves the saved
snapshot while the service starts and refreshes it asynchronously on
ownership and preference changes. The compositor adapts the resulting
theme to its decoration renderer. The shells use the same theme.
The appearance service supplies its own in-process snapshot directly.

## Native frameworks

- `Tilanux::Foundation` provides epoll, timers, worker jobs, signals, sd-bus,
  XDG paths, file monitoring, preferences, JSON, process handles and locale data.
- `Tilanux::LaunchServices` provides desktop entries, bundle discovery, MIME
  associations and application launch requests. System menu targets resolve
  from root-owned metadata in `/usr/share/applications`. A desktop entry or
  window identifier never authorizes a protected operation.
- `Tilanux::CoreGraphics` provides geometry, color and image format support.
  The Skia-dependent drawing and GPU objects share one link unit with
  `Tilanux::UI`. A private version script limits dynamic exports to the
  Tilanux namespace.
- `Tilanux::UI` hosts Wayland applications, embedded surfaces and headless
  rendering. See the [SDK contract](SDK.md).

### Layers

![Native user interface layers and platform hosts](images/architecture/native-ui.svg)

1. **Base**: the library above.
2. **Platform**: `Wayland` for applications, `Embedded` for the compositor,
   `Headless` for tests and captures. One view tree runs on all three.
3. **GPU**: Skia's Ganesh backend on EGL and GLES; Skia's CPU raster backend
   when headless.
4. **Views**: a retained tree in logical units. Views keep their state in
   plain members and ask for work with `requestLayout()` and `requestPaint()`.
   Layout is incremental: only views that asked, their ancestors, and views
   whose size changed lay out again.
5. **Text**: SkParagraph on HarfBuzz, ICU, FreeType and fontconfig, with
   editing, bidirectional text and input methods through text-input-v3.
6. **Controls**: buttons, switches, sliders, segmented controls, tab bars, text
   fields, scroll views with shared touchpad physics, list views, menus,
   dialogs, the window header with its buttons, and the file chooser, all
   following the [Design Rules](design-rules.md).

Views can carry a name (`View::name()`), which layout dumps and tests use to
find them; it is not shown.

UI is plain C++. There is no markup language, script engine or binding
system; colors are named by purpose and mixed from recipes per theme, so light
and dark mode come from one table.

### Pixels

- Layout is in logical units and the painter maps to device pixels.
  Rectangles put each edge on its own device pixel; rounded shapes and icons
  snap their first edge and keep their size; hairlines are one device pixel.
- At a whole scale, text follows fontconfig's hinting. At a fractional scale,
  glyphs are drawn unhinted at quarter-pixel positions with each baseline on a
  device row.
- The buffer is `round(logical size × scale)`, and the viewport destination is
  the logical size.

### Frames

Rendering runs on the UI thread, paced by `wl_surface.frame`, with a swap
interval of 0 so EGL never blocks. A configure is laid out and rendered before
control returns to the loop, and `ack_configure`, the buffer at the new size,
the viewport and the next frame request go out in one commit. Animations step
on the window's frame time.

![One frame from an application's input to the display](images/architecture/frame.svg)

### Start-up

An application's first frame does not wait for work that can run alongside
it: the EGL driver loads and Skia's GL context is made on a thread, the fonts
load on a thread of their own, the keymap compiles on the thread pool, the
appearance settings arrive with the session bus connection, and Skia's compiled GL programs are kept on disk between runs.

### Inside the compositor

On the embedded platform there is no Wayland connection, no EGL setup and no
D-Bus connection of the toolkit's own. The compositor's loop drives the
toolkit's, feeds it input from the seat, and asks each `EmbeddedWindow` to
render at the output's frame time. Skia draws into a texture of the
compositor's EGL context under a fixed contract for the GL state it leaves
behind; without a usable GL context the window renders on the CPU and only
its damage is uploaded.

## Session services: tilanux-core

| Program | Bus | What it does |
|---|---|---|
| `tilanux-session` | session | Starts and restarts the desktop's processes and autostart entries; log out, restart, power off and suspend (`org.tilanux.Session`) |
| `tilanux-appruntime` | session | Starts every application in a scope of its own, quits and reopens them (`org.tilanux.AppRuntime`) |
| `tilanux-services` | session | Appearance and fonts, language and region, battery, brightness, night light and dark-mode schedules, power and sleep policy, permission prompts, software updates, crash dialogs, the network proxy, and a clipboard that outlives the application that copied |
| `tilanux-polkit-agent` | session | Administrator password dialogs |
| `tilanux-privacy` | system | Camera and microphone switches that hold for every user and process |
| `tilanux-screenrecorder` | | Screen recording, encoded on the GPU through VA-API, or with x264 without it |

`tilanux-services` publishes its parts under `org.tilanux.Services`
(`Appearance`, `Battery`, `Brightness`, `Language`, `NightLight`,
`Permissions`, `Power`, `SoftwareUpdate`). It writes the session's fontconfig
file and mirrors the font settings into GTK's settings, so third-party
applications render text the way Tilanux does.

## System integration

### tilanux-framework

SystemConfiguration, DocumentServices and SystemInformation build on Foundation.
The installed interfaces are grouped into four CMake packages.

- `TilanuxClients`: one small library per system service, asked for by name:
  accounts, appearance, audio (native PipeWire with WirePlumber), BlueZ,
  display, fingerprint, NetworkManager, PackageKit, power profiles, time and
  date, UPower.
- `TilanuxFiles`: directory listing and models, MIME types, file operations
  as tasks, trash, volumes and thumbnails.
- `TilanuxPdf`: PDF pages, text, search, links and outlines, read with
  PDFium.
- `TilanuxSystem` exports `Tilanux::System` for system information, DRM
  device identity and process identification. The shell can resolve a
  window's program and parent process without starting a resource sampler.
  `Tilanux::Resources` supplies CPU, memory, process, disk, network, battery
  and GPU snapshots. Activity Monitor owns the sampling schedule, history,
  application grouping and table state. It checks the process start time
  and sends termination signals through a PID file descriptor.

The compositor's shell, Settings, tilanux-core, the file manager and Preview
use these instead of each talking to the services in its own way.

### Third-party applications

- **Qt** applications load the `tilanux` platform theme from `qt-plugins`:
  they follow dark mode, the system fonts, icons and cursors, open the
  Tilanux file chooser, and scroll with the same touchpad physics as
  Tilanux's own applications.
- **Sandboxed and browser** applications reach the desktop through
  `xdg-desktop-portal-tilanux`: the color scheme setting, the file chooser
  (whose dialog runs in the file manager's daemon, with its folders and
  favorites), idle inhibition and screen casting through PipeWire.
- **Chromium-based** applications started through the app runtime get a
  command-line switch that makes them follow fontconfig's hinting.
- **Notifications** from any toolkit reach the shell's
  `org.freedesktop.Notifications`.

### The file manager's daemon

One resident process serves every file manager window and dialog of the
session: the desktop icons, folders opened from the dock or the desktop,
`org.freedesktop.FileManager1` requests, space-bar file previews, and the
portal's file dialogs. Opening a window costs no process start, and the file
chooser shows folders exactly as the file manager does.

## Applications

The twelve native applications use TilanuxUI windows and views.
LaunchServices resolves desktop entries and asks ApplicationRuntime to
start processes. Applications can also start from a shell or a document
handler. Single-instance applications export their own D-Bus service and
the native application interface for activation and Quit. Terminal and
Calculator support independent invocations.

- **Files** shares its browser with the portal chooser. FileServices owns
  mount requests and file operations that can outlive a browser window.
- **System Information** reads hardware through SystemInformation and opens
  the About page of System Settings through its installed desktop identity.
- **Activity Monitor** uses the resource readers, per-process start times
  and timestamped graph samples. Invalid counter intervals have no rate.
- **Disk Utility** uses device identity checks and operation-specific
  confirmation before requesting storage changes.
- **Calendar** and **Clock** keep reminders and alarms in separate services.
- **Text Editor** routes normal termination through its unsaved-document
  checks. Its search cards share controls with Preview.
- **Calculator** owns arithmetic and keypad layout. TilanuxUI handles
  pointer and keyboard activation.

- **Terminal** keeps its terminal state, parsing, scrollback, selection and
  input encoding in [libghostty-vt](https://github.com/ghostty-org/ghostty);
  the pty, the drawing and the windows are its own.
- **Video Player** draws libmpv into a TilanuxUI subsurface with its own GL
  context, synchronized with the window only while it resizes.
- **Preview** shows images through CoreGraphics and PDFs through
  `TilanuxPdf`.
- **Settings** is a client of nearly every service: the compositor's
  interfaces, `tilanux-services` and the framework's clients.

## Agents: computer use

`tilanux-computer-use` is an MCP server, written in Rust, that lets agent
applications such as Claude Code and Codex see the screen and use the pointer
and keyboard. It is the only client of the compositor's
`tilanux_computer_control_v1`, and captures through
`ext-image-copy-capture`.

The compositor enforces the boundary, not the server:

- Control starts only after the user agrees in a dialog that the compositor
  asked for and the agent cannot click, type into or fake.
- While an agent is in control, the menu bar shows a Stop button.
- Real input always wins: touching the pointer or keyboard pauses the agent.

## Configuration

User preferences live flat in `~/.config/tilanux/`, in files named after the
process that writes them, without the `tilanux-` prefix; most processes
write one. Each file has one
writer; any other process changes a value through the writer's D-Bus
interface.

| File | Written by | Holds |
|---|---|---|
| `compositor.conf` | compositor | keyboard, mouse, touchpad, touchscreen, input method, shortcuts, desks, hot corners |
| `display.json` | compositor | output arrangements |
| `shell.conf` | compositor's shell | dock, launchpad, notifications, screenshots, menu bar |
| `services.conf` | `tilanux-services` | appearance, language, region, power, battery, night light, software updates |
| `filemanager.conf` | file manager | folder views, places, the desktop's icons |
| `<application>.conf` | each application | its own settings and window size |

Standard files stay standard: default applications are in
`~/.config/mimeapps.list` and the default terminal in
`~/.config/xdg-terminals.list`.

## Translations

User-visible text is translated with gettext catalogs in each repository's
`po/` directory; [Adding a Language](translating.md) explains how to add or
correct one.

## Building and shipping

Native components build with CMake. Computer Use uses Cargo. TilanuxUI builds
its pinned Skia with GN and Ninja.

Packages are built by public GitHub Actions workflows from `Distribution/Debian`, on fresh Debian 13 machines, for `amd64` — the initial target
architecture. Each package carries a fingerprint of its exact inputs
(source revision, packaging, toolchain, dependency versions), so a build
reuses the previously published packages whose inputs did not change and
rebuilds only what a change reaches, dependents included. The signed APT
repository is published to
[tilanux.github.io/apt](https://tilanux.github.io/apt),
with versioned package snapshots on GitHub Releases and signed build
provenance for each snapshot. The live ISO is built with live-build from the
same repository, and `tilanux-installer` installs it: a toolkit application
with a D-Bus activated root service, which runs only from a live medium,
that erases the chosen disk, copies the image onto it, creates the first
user and installs the boot loader. The installer package is purged from the
installed system, with its launchers, autostart entry, D-Bus activation,
systemd unit and polkit policy.

## Testing

Native components use GoogleTest suites, and the architecture is shaped to make
them meaningful:

- **Headless rendering.** Any view tree renders to PNG through Skia's CPU
  backend, with the same output on every machine.
- **Layout dumps.** Every view's logical and device rectangle is listed, so
  alignment and centering are read off rather than measured from pixels.
- **Scripted input.** The toolkit's test driver works a headless window as its
  user would, finding views by name and by the text they show, and feeding
  input through the toolkit's test input instead of screen coordinates.
- **A headless compositor.** `tilanux-compositor --no-drm` runs with virtual
  outputs and a 60 Hz clock; window-manager, protocol and shell tests run
  against it, and pixel tests run on a software GL driver.
- **Fake services.** Session and service tests run on a private D-Bus with
  fake logind, UPower and other services.
