# Building Tilanux from Source

How to build the Tilanux desktop from source and install it on an existing
Linux distribution.

Tilanux is developed and tested on Debian 13 (trixie). Other distributions
work if they ship the library versions listed under
[Requirements](#requirements); the package names below are Debian's, and
[Other distributions](#other-distributions) explains how to find the
equivalents.

## Components

One repository holds everything: clone
[Tilanux/tilanux](https://github.com/Tilanux/tilanux) once and every
component is a directory of it. The same manifest the packaging uses
(`Distribution/Debian/versions`) maps every component to its directory
and its build dependencies.

| Directory | Need | What it is |
|---|---|---|
| `System/Library/Protocols` | Required | Wayland protocol XML |
| `System/Library/Frameworks/Foundation` | Required | Native event loop, IPC and LaunchServices |
| `System/Library/Frameworks/TilanuxUI` | Required | Native UI and graphics |
| `System/Library/CoreServices/FileServices` | Required | Volume and file operation services |
| `System/Applications/SystemInformation` | Required | System information utility |
| `System/Library/Frameworks/SystemServices` | Required | Service clients, system information, resource sampling, file operations and PDF documents |
| `System/Library/Services/Session` | Required | Session, system services, polkit agent, screen recorder |
| `System/Library/CoreServices/WindowServer` | Required | Wayland compositor, window manager, menu bar, dock, launcher, lock screen |
| `System/Applications/Files` | Required | File manager; also draws the desktop and its icons |
| `System/Library/Resources/Icons` | Required | Default icon theme |
| `System/Library/Resources/Wallpapers` | Required | Default wallpaper |
| `System/Applications/SystemSettings` | Recommended | System Settings |
| `System/Applications/Terminal` | Recommended | Terminal |
| `System/Library/CoreServices/DesktopPortals` | Recommended | File chooser, screen sharing and settings for sandboxed and browser apps |
| `System/Library/CoreServices/LoginWindow` | Optional | Login screen; skip it if you keep SDDM, GDM or LightDM |
| `System/Library/Compatibility/Qt` | Optional | Qt 6 apps follow dark mode, system fonts and icons, open the Tilanux file chooser, and scroll like Tilanux apps |
| `System/Applications/TextEditor` | Optional | Text editor |
| `System/Applications/VideoPlayer` | Optional | Video player |
| `System/Applications/Calendar` | Optional | Calendar |
| `System/Applications/Calculator` | Optional | Calculator |
| `System/Applications/Clock` | Optional | World clock, alarms, stopwatch and timers |
| `System/Applications/DiskUtility` | Optional | Disks, partitions, volumes and disk images |
| `System/Applications/Preview` | Optional | Image and PDF viewer |
| `System/Applications/ActivityMonitor` | Optional | Activity Monitor |
| `System/Library/Services/ComputerUse` | Optional | MCP server that lets agents such as Claude Code and Codex see and use the desktop, with your permission |

Without the recommended components the desktop runs, but the Settings and
Terminal icons pinned to the dock open nothing.

## Requirements

- A GPU with an EGL and OpenGL ES 2 driver and kernel modesetting. Virtual
  machines need a 3D-capable display device, such as virtio-gpu with
  virgl.
- systemd and systemd-logind.
- Wayland 1.23 or newer, wayland-protocols 1.39 or newer, PipeWire 0.3.65 or
  newer, CMake 3.22 or newer.
- A C++20 compiler (GCC or Clang) and Clang, which builds Skia.
- Network access before building, to download Skia for tilanux-toolkit,
  PDFium for tilanux-framework, and libghostty-vt with the Zig compiler
  that builds it for terminal.
- Optional components: Qt 6 for qt-plugins, libmpv 0.35 or newer for
  video-player, Rust and Cargo for tilanux-computer-use.
- gettext's `msgfmt` for the translations. Without it everything still
  builds, in English only.

Everything installs into `/usr`. Use `-DCMAKE_INSTALL_PREFIX=/usr` as shown;
other prefixes do not work, because the session and the compositor start
and trust their programs by their `/usr/bin` paths.

## 1. Install the build dependencies

On Debian 13, for the required and recommended components:

```shell
sudo apt update
sudo apt install git cmake ninja-build pkg-config clang python3 gettext curl minisign \
    libwayland-dev libwayland-bin wayland-protocols \
    libegl-dev libgles-dev libgbm-dev libdrm-dev \
    libxkbcommon-dev libinput-dev libseat-dev libudev-dev libsystemd-dev libpam0g-dev \
    libfontconfig-dev libfreetype-dev libharfbuzz-dev libicu-dev libexpat1-dev \
    libpng-dev libjpeg-dev zlib1g-dev libwebp-dev libtiff-dev libheif-dev libjxl-dev \
    liblcms2-dev libopenjp2-7-dev libhwy-dev libabsl-dev \
    libpipewire-0.3-dev libspa-0.2-dev \
    libavcodec-dev libavformat-dev libavutil-dev libswscale-dev libva-dev \
    libxcb1-dev libxcb-composite0-dev libxcb-xfixes0-dev libxcb-shape0-dev libxcb-sync-dev \
    liblzfse-dev libbz2-dev liblzma-dev libarchive-dev libfuse3-dev libmtp-dev libsmbclient-dev libssh-dev libzip-dev \
    libcrypt-dev libxcursor-dev libpcre2-dev gtk-update-icon-cache
```

Add these for the optional components you want:

| Component | Packages |
|---|---|
| tilanux-dm | none beyond the list above |
| qt-plugins | `qt6-base-dev qt6-base-private-dev qt6-declarative-dev qt6-declarative-private-dev librsvg2-dev` |
| text-editor | none beyond the list above |
| video-player | `libmpv-dev` |
| calendar | `libcurl4-openssl-dev libical-dev` |
| calculator | none beyond the list above |
| clock | none beyond the list above |
| disk-utility | none beyond the list above |
| preview | none beyond the list above |
| system-monitor | none beyond the list above |
| tilanux-computer-use | `rustc cargo librust-wayland-client-dev librust-wayland-scanner-dev librust-wayland-protocols-dev librust-wayland-backend-dev librust-serde-json-dev librust-png-dev librust-jpeg-encoder-dev librust-base64-dev librust-bitflags-dev librust-libc-dev librust-memmap2-dev` |

To build the tests as well, add `libgtest-dev` and configure with
`-DBUILD_TESTING=ON` instead of `OFF` in step 3.

## 2. Get the sources

```shell
git clone https://github.com/Tilanux/tilanux.git ~/tilanux
cd ~/tilanux
```

`System/Library/Frameworks/TilanuxUI` builds a pinned revision of Skia and `System/Library/Frameworks/SystemServices`
a pinned revision of PDFium, which have to be fetched first:

```shell
System/Library/Frameworks/TilanuxUI/scripts/fetch-skia.sh
System/Library/Frameworks/SystemServices/scripts/fetch-pdfium.sh
```

## 3. Build and install

terminal links [libghostty-vt](https://github.com/ghostty-org/ghostty)
1.0 statically, found as the pkg-config module `tilanux-ghostty-vt`. Build
it first, with the Zig 0.17 release it needs; both downloads are checked
against their publishers' minisign keys. Skip this if you leave out
terminal.

```shell
mkdir -p ~/tilanux/ghostty-vt && cd ~/tilanux/ghostty-vt
zig=zig-$(uname -m)-linux-0.17.1
curl -fsSLO https://ziglang.org/download/0.17.1/$zig.tar.xz
curl -fsSLO https://ziglang.org/download/0.17.1/$zig.tar.xz.minisig
minisign -Vm $zig.tar.xz -P RWSGOq2NVecA2UPNdBUZykf1CCb147pkmdtYxgb3Ti+JO/wCYvhbAb/U
tar -xJf $zig.tar.xz
base=https://release.files.ghostty.org/libghostty-vt/1.0.1
for f in libghostty-vt-1.0.1.tar.gz libghostty-vt-1.0.1-deps.tar.gz; do
    curl -fsSLO $base/$f
    curl -fsSLO $base/$f.minisig
    minisign -Vm $f -P RWQlAjJC23149WL2sEpT/l0QKy7hMIFhYdQOFy0Z7z7PbneUgvlsnYcV
    tar -xzf $f
done
cd libghostty-vt-1.0.1
DESTDIR=~/tilanux/ghostty-vt/stage ../$zig/zig build --prefix /usr \
    --prefix-lib-dir lib/tilanux-ghostty-vt --prefix-include-dir include/tilanux-ghostty-vt \
    --system ../libghostty-vt-1.0.1-deps -Doptimize=ReleaseFast
```

Install only the static library, the headers and a pkg-config file of
Tilanux's own, so nothing of it is needed at run time and a distribution's
libghostty-vt can sit beside it:

```shell
cd ~/tilanux/ghostty-vt/stage/usr
sudo install -Dm644 -t /usr/lib/tilanux-ghostty-vt lib/tilanux-ghostty-vt/libghostty-vt.a
sudo cp -r include/tilanux-ghostty-vt /usr/include/
sudo install -d /usr/share/pkgconfig
sudo tee /usr/share/pkgconfig/tilanux-ghostty-vt.pc > /dev/null << 'EOF'
libdir=/usr/lib/tilanux-ghostty-vt
includedir=/usr/include/tilanux-ghostty-vt

Name: tilanux-ghostty-vt
Description: libghostty-vt, static, for building Tilanux
Version: 1.0.1
Cflags: -I${includedir} -DGHOSTTY_STATIC
Libs: -L${libdir} -lghostty-vt -lm
EOF
pkg-config --modversion tilanux-ghostty-vt
```

The last command prints `1.0.1`.

Then build the projects in this order. Each project is installed before the next is
configured, because later projects find earlier ones through their
installed CMake packages.

```shell
cd ~/tilanux
for dir in System/Library/Protocols System/Library/Frameworks/Foundation System/Library/Frameworks/TilanuxUI System/Library/Frameworks/SystemServices System/Library/Compatibility/Qt System/Library/Resources/Icons System/Library/Services/Session \
    System/Library/CoreServices/LoginWindow System/Library/CoreServices/FileServices System/Applications/Files System/Applications/Terminal System/Library/CoreServices/DesktopPortals System/Applications/SystemSettings \
    System/Applications/SystemInformation System/Applications/ActivityMonitor System/Applications/TextEditor System/Applications/VideoPlayer System/Applications/Calendar System/Applications/Calculator \
    System/Applications/Clock System/Applications/DiskUtility System/Applications/Preview System/Library/CoreServices/WindowServer System/Library/Resources/Wallpapers; do
    name="$(basename "$dir")"
    cmake -S "$dir" -B "build/$name" -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release \
        -DBUILD_TESTING=OFF || break
    cmake --build "build/$name" --parallel "$(nproc)" || break
    sudo cmake --install "build/$name" || break
done
```

The loop stops at the first failure; fix it, usually a missing package, and
run it again. The toolkit takes the longest, since it builds Skia.

tilanux-computer-use is built with Cargo instead:

```shell
cd ~/tilanux/System/Library/Services/ComputerUse
ln -sfn /usr/share/tilanux/protocols protocols
cargo build --release
sudo install target/release/tilanux-computer-use /usr/bin/
```

To let an agent use it, see
[Letting agents use the desktop](https://tilanux.github.io/blog/letting-agents-use-the-desktop).

To build the compositor without X11 application support, which also drops
the `libxcb-*` build dependencies, configure it with
`-DTILANUX_ENABLE_XWAYLAND=OFF`.

## 4. Install the runtime dependencies

```shell
sudo apt install accountsservice polkitd gsettings-desktop-schemas xdg-user-dirs locales \
    network-manager bluez upower power-profiles-daemon udisks2 fuse3 \
    pipewire pipewire-pulse wireplumber gnome-keyring libpam-gnome-keyring \
    xdg-desktop-portal xwayland adwaita-icon-theme
```

`xwayland` runs X11 applications; `adwaita-icon-theme` provides the fallback
cursors; `locales` lets Tilanux generate the locale of a language picked in
Settings, so its dates and numbers follow it too. Disk Utility formats with
`e2fsprogs`, `exfatprogs`, `dosfstools`, `ntfs-3g`, `btrfs-progs` and
`xfsprogs`; a format whose tools are missing is offered disabled. `systemd-coredump` is recommended, so the crash dialog can show
what crashed.

## 5. Log in

### With your existing display manager

Log out, choose **Tilanux (Wayland)** in the session menu of SDDM, GDM or
LightDM, and log in. Nothing else is needed; tilanux-dm can stay
uninstalled.

### With tilanux-dm (optional)

tilanux-dm runs its login screen as a system user, which a source install
has to create once:

```shell
sudo useradd --system --user-group --home-dir /var/lib/tilanux-greeter \
    --create-home tilanux-greeter
```

Then replace the current display manager. This takes effect at the next
boot; replace `sddm` with `gdm3` or `lightdm` as appropriate.

```shell
sudo systemctl disable sddm
sudo systemctl enable tilanux-dm
```

To go back, run the same commands with the names swapped.

## Updating

Pull every repository, fetch Skia and PDFium again in case their pinned
revisions changed, and run the loop in step 3 again, along with the Cargo build of
tilanux-computer-use if you have it:

```shell
cd ~/tilanux
for repo in */; do [ -d "$repo/.git" ] && git -C "$repo" pull --ff-only; done
System/Library/Frameworks/TilanuxUI/scripts/fetch-skia.sh
System/Library/Frameworks/SystemServices/scripts/fetch-pdfium.sh
```

libghostty-vt needs rebuilding only when terminal's README asks for a newer
version.

Log out and back in afterwards. The file manager also draws the desktop, so
a new filemanager build takes effect at the next login.

## Uninstalling

Each build directory records what it installed:

```shell
cd ~/tilanux
for manifest in build/*/install_manifest.txt; do
    xargs -d '\n' sudo rm -f -- < "$manifest"
done
sudo rm -f /usr/bin/tilanux-computer-use
sudo rm -rf /usr/lib/tilanux-ghostty-vt /usr/include/tilanux-ghostty-vt \
    /usr/share/pkgconfig/tilanux-ghostty-vt.pc
```

Switch back to your previous display manager first if you enabled
tilanux-dm.

## Other distributions

Build dependencies are looked up through pkg-config, apart from a few
libraries found by name, noted in the table. Install the package that
provides each module below; on Fedora, `sudo dnf install
'pkgconfig(<module>)'` does this directly, and on Arch Linux,
`pacman -F <module>.pc` names the package.

| Components | pkg-config modules |
|---|---|
| All | `wayland-client` (>= 1.23), `wayland-server`, `wayland-egl`, `wayland-scanner`, `wayland-protocols` (>= 1.39), `egl`, `glesv2`, `xkbcommon`, `libsystemd`, `fontconfig`, `freetype2`, `harfbuzz`, `icu-uc`, `icu-i18n`, `expat`, `libpng`, `libjpeg`, `zlib`, `libwebp`, `libtiff-4`, `libheif`, `libjxl`, `libjxl_threads` |
| tilanux-framework | `libpipewire-0.3` (>= 0.3.65), `libspa-0.2`, `harfbuzz-subset`, `lcms2`, `libopenjp2`, `libhwy`, `absl_flat_hash_set`, `absl_inlined_vector`, `absl_cleanup` |
| tilanux-core | `gbm`, `libdrm`, `libavcodec`, `libavformat`, `libavutil`, `libswscale`, `libva` |
| tilanux-compositor | `gbm`, `libdrm`, `libinput`, `libseat`, `libudev`, `xcb`, `xcb-composite`, `xcb-xfixes`, `xcb-shape`, `xcb-sync`; the PAM library |
| tilanux-dm | the PAM library |
| filemanager | `libarchive`, `fuse3`, `libmtp`, `smbclient`, `libssh`, `libudev`, and the libzip headers and library |
| settings | `xcursor`; the libcrypt library |
| terminal | `libpcre2-8`; `tilanux-ghostty-vt`, built in step 3 |
| text-editor | `libpcre2-8` |
| video-player | `mpv` (>= 2.0, from libmpv 0.35) |
| calendar | `libcurl`, `libical` |
| qt-plugins | Qt 6 Core, Gui, Widgets, DBus, Quick and their private headers; `librsvg-2.0` |

tilanux-computer-use's `.cargo/config.toml` builds offline against Debian's
packaged crates in `/usr/share/cargo/registry`. Elsewhere, delete that file
and Cargo fetches the same crates from crates.io.

Besides libraries, the build needs `git`, `cmake`, `ninja`, `pkg-config`,
`clang`, `python3`, gettext (for translations), `gtk-update-icon-cache`
(for icons), and `curl` and `minisign` (for libghostty-vt). Use the Zig
release step 3 downloads rather than a distribution's Zig, since
libghostty-vt 1.0 needs Zig 0.17. The runtime services in step 4 go by the same names on most
distributions:
NetworkManager, BlueZ, UPower, power-profiles-daemon, UDisks2, PipeWire with
WirePlumber, AccountsService, polkit, GNOME Keyring, xdg-desktop-portal and
Xwayland.

## Managed system construction on the reconstruction branch

The component installation above is for development. The managed candidate
uses GitHub Actions on trixie amd64. It is a pair of construction roots.
Neither is installation media or an authorized OS update.

- **Approved kernel** consumes `Distribution/Kernel` and the frozen Debian
  inputs in `Distribution/Images/snapshot.sh`. APT checks the Debian archive
  signatures and the pinned InRelease hashes. The kernel job also checks
  the maintainer's signed source description, both source archives and
  the reference Debian amd64 config. It applies Debian's quilt series,
  then the reviewed Tilanux series and config fragment. Preserve the
  resulting config diff, source, public module certificate and builder
  inventory with the image and header packages.
- **Deployment packages** rebuilds the Debian OSTree packages with
  composefs and libsodium support, alongside libcomposefs built from its
  signed Debian source. Preserve the upstream notices, source, packaging
  changes and build records. Flatpak uses the same system library.
- **Construction archive** verifies the exact historical package snapshot,
  resolves `Distribution/Debian/versions`, reuses unchanged projects and
  signs a private candidate suite with an ephemeral test key. Clean install,
  removal, reinstatement, upgrade and standalone SDK checks use disposable
  containers. The legacy installer remains outside this suite.
- **System roots** takes reviewed run, artifact, revision and SHA-256
  pins from `Distribution/Images/versions`. Review and update the affected
  rows after successful prerequisite jobs. Git tree identities must still
  match. Kernel changes alone leave the desktop fingerprints unchanged.
  Resolve the two package sets against an empty dpkg database. Run
  mmdebstrap independently with no network or recommends, using only the
  signed local closure. Keep the build inventories, Debian source checksums,
  package copyright records and root manifests. Treat generated module
  certificates, service state and build timestamps as possible sources of
  byte differences. Reproduction requires the exact archived inputs.

### Kernel maintenance

Follow [Debian security announcements](https://www.debian.org/security/)
and the [Linux package tracker](https://tracker.debian.org/pkg/linux).
Review new stable and security uploads and their changelogs before
advancing the snapshot. For an urgent advisory, prioritize a dedicated
candidate through the same signing, compatibility and regression gates.
Review the affected drivers and required firmware, config diff, Debian
patch changes, exported ABI and header consumer. For any extra patch
record origin, upstream status, rationale, test and removal condition.
Drop it when upstream covers it. Update the ABI suffix and package
revision together. Reject unexpected module loss or signature failures.

The trixie 6.12.121-1 integration uses the Debian driver selection. No
additional kernel source patch is required. The separate release suffix,
build salt and mandatory module signatures keep this ABI distinct.
Kbuild generates a one-build signing key, discarded with the container.
There is no supported out-of-tree module or DKMS installation path.
Keep headers in development environments. Release authentication and
firmware trust require their own keys.

For a historical rebuild after mirror rotation, restore the same signed
indexes and files from [Debian Snapshot](https://snapshot.debian.org/)
at the recorded timestamp. Check the committed InRelease digests before
use. Only frozen, digest-pinned historical indexes can use the APT
snapshot expiry exception. Refresh the builder digest and signed input
pins together on a suite update. Recheck the exact closure at composition.

Firefox ESR and ComputerUse are explicit release-owned selections in the
installed composition. Both need the coordinated system integration,
including the browser menu policies and the compositor's trusted server
path. They are absent in recovery. The former ability to remove individual
Debian packages applies to legacy and development systems only.
Keep the b43 and IPW kernel modules. External Broadcom firmware downloads
and Intel IPW2x00 and IVTV firmware that requires individual license acceptance
are outside the approved redistributable firmware set. Wireless operation
on devices requiring those files remains unverified and unsupported.

### Deployment and firmware verification

The **Verified deployment** job uses the approved system roots and engine
packages. Keep the run, revision, artifact IDs and SHA-256 digests in
`.github/boot/inputs.sh` and the expected construction identity in
`.github/boot/run.sh` synchronized. Confirm the signed inventory against
the entire input set before composing. The release signer, OSTree signer
and EFI signer are separate per-job test identities. Private material
stays in the disposable builder. Never enroll these test keys on a PC.

`Distribution/Boot/UEFI` produces signed normal and recovery UKIs and
separate OSTree commits from the two roots. The full transport is a
compressed EROFS image of a single commit's object repository. An
incremental transport uses OSTree's static delta from a particular base.
Both routes must end at the signed commit. The external release record
binds the two commits, boot files, construction inputs and transports.
The installed machine never signs a kernel or regenerates its initramfs.

The candidate targets amd64 UEFI with 64-bit firmware, a FAT32 ESP and
two distinct ext4 filesystems with verity enabled on the same GPT disk.
The pool type is `9274d304-d613-471b-a95d-2f3f2573cc85`. The independent
recovery type is `e7d586d4-e82c-4e29-a8d7-a5262d3f19b0`. This profile
does not provide disk encryption. No BIOS, CSM or IA32 entry is produced.
Production Secure Boot would require separately authorized signing and
enrollment alongside existing firmware trust. An unenrolled machine lacks
the firmware authenticity guarantee. Do not replace existing keys.

`Distribution/Deployment` verifies the selected commit object before
upstream signed composefs preparation. The ESP UUID locates the disk.
The authenticated UKI fixes the command line, role, release and commit.
A second matching ESP or ambiguous role is an error. The boot menu
uses systemd-boot type 1 entries and two counted attempts. Hold Space
at systemd-boot for the menu on firmware supporting keyboard input.
A saved default overrides normal ordering. Restore automatic selection
before staging. Inspect the serial record, actual guest identity, OSTree
status, read-only mounts, trial count and login screen together when
diagnosing a failed candidate. A registered BootOrder entry alone cannot
show firmware reachability.

The current compatibility profile permits schema 1 with identical system
account defaults. Use OSTree's deployment-specific configuration merge
and initial shared state population. The last booted instance remains
the source of machine and credential changes until the next instance has
copied and flushed those paths in early boot. User files, application
bundles, Flatpak state and service data remain in the shared stateroot.
The package database and generated distribution defaults belong to the
selected deployment. A release changing system identities or requiring
an irreversible state conversion needs separate migration validation.
