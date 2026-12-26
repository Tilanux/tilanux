# Image construction
`build.sh` assembles the Tilanux installation ISO, as root, on a Debian 13
machine or inside its container, with `live-build`, `debootstrap`,
`squashfs-tools` and `apt-utils` installed:
```shell
TILANUX_REVISION=$(git rev-parse HEAD) ./build.sh [NAME]   # NAME defaults to tilanux-<arch>
```
`TILANUX_REVISION` is the source commit the image is built from; the payload
manifest records it.

## What the medium carries
One hybrid ISO (BIOS and UEFI on amd64) with two SquashFS images built from
separate package selections of the same signed archives:

| Path on the medium | What it is |
|---|---|
| `live/filesystem.squashfs`, `live/vmlinuz`, `live/initrd.img` | The installation environment, which the medium boots with live-boot |
| `system/filesystem.squashfs` | The system payload: the operating system the installer deploys |
| `system/payload.manifest` | The payload's SHA-256, size, kernel package and version, and source revision |
| `system/offline-pool` | An APT repository with the boot loader packages the installer adds |

The system payload lies outside `/live`, so live-boot never mounts it. The
installation service verifies it against the manifest before it writes to a
disk and deploys it with `unsquashfs`; the format and paths are defined in
`Distribution/Installer/service/PayloadVerification.h` and
`BootloaderInstallation.h`.

## The system payload
`build.sh` bootstraps Debian 13 trixie with `debootstrap` and installs, with
APT and without Recommends:

- `system/packages.list`: `tilanux-system`, the default applications,
  fonts, Firefox ESR and Computer Use it recommends (selected explicitly
  because the build installs without Recommends; each stays removable), the
  Debian kernel, and the boot loader programs;
- the hardware lists shared with the installation environment,
  `config/package-lists/firmware.list.chroot` and `hardware.list.chroot`.

Nothing of the installation environment is installed into it, so nothing is
removed from it. It runs `config/hooks/normal/0100-tilanux-dm` (the display
manager starts), `0150-offered-locales` and `system/hooks/*`, and copies
`system/includes`. It is left without the build's archive source, APT lists
and caches, a machine identity, or build logs, and it has exactly one
kernel package. Before it is compressed, `check-system-payload.py` fails the
build when the payload contains an installer or live package (in any dpkg
state), the installation user, a passwordless or installation sudo rule, an
installation Polkit rule, a display-manager automatic login, an installation
session entry, `/usr/lib/live` or an installer file; when its package
database is not exactly the installed packages (every package fully
installed, `dpkg --audit` silent, one file list per installed package,
`dpkg --verify` silent); when it carries APT lists, an APT source other than
Debian's mirrors and the published Tilanux archive, the build-time archive
address or keyring, or a machine identity; when `tilanux-system` does not
depend on every essential capability, depends on an optional application or
does not recommend it; and when the file chooser, preview and desktop surface
files are not owned by `tilanux-file-presentation` alone. The ISO workflow
runs the same check on the payload the medium carries. Its Debian sources are written to `/etc/apt/sources.list.d/debian.sources`;
its Tilanux source is the deb822 file `tilanux-system` ships.

The offline pool holds the packages of `system/offline-pool.list` (`grub-pc`
and `grub-efi-amd64` on amd64) and every dependency the payload lacks,
downloaded by the payload's own APT, with an unsigned `Release` for the
payload's release codename. The installer reads it as its only source,
by file path (`TargetPackages.cpp`). The build fails unless APT, with the
pool as its only source, can install each of these packages into the
finished payload (a simulated install, the installer's own command).

## One kernel
The system payload's kernel decides the kernel of the medium. The build
fails unless the payload installs exactly one Debian kernel image package,
owned through `linux-image-<arch>` so that APT upgrades it, whose release
names its only `/boot/vmlinuz-<release>` and its only
`/usr/lib/modules/<release>`. The manifest's `kernel_package` and
`kernel_version` are that package and version.

The installation environment installs the same package: live-build is
configured with the architecture's flavour and
`--linux-packages linux-image-<release without the flavour>`, and the
chroot-only APT preference `config/archives/tilanux-kernel.pref.chroot`,
written by `build.sh`, pins it to the payload's version. The medium boots
the environment's kernel from `/live`, as live-build copies it. After
live-build, the build fails unless the environment image installs its whole
package selection and exactly the payload's kernel package and version, has
the same single module directory, and its `/boot/vmlinuz-<release>` and every
`live/vmlinuz*` of the medium are byte for byte the payload's kernel binary.

## Locales
`config/hooks/normal/0150-offered-locales.hook.chroot` generates, in both
images, exactly the locales of the languages the Setup Assistant offers.
`tilanux-setup-languages locale-gen` (from `tilanux-setup-assistant`) derives
them from the installed offered-language catalog,
`/usr/share/tilanux-setup-assistant/offered-languages`; the hook feeds them
to the `locales` package's debconf selection, makes `en_US.UTF-8` the default
until Setup chooses the system language, and fails unless what was generated
is exactly that list.

## The installation environment
live-build installs `config/package-lists`: `tilanux-installation-environment`
(the installer, the installation session, Disk Utility, Terminal, the
installation user with its automatic login, sudo and scoped Polkit rules),
`live-boot` (`live.list.chroot`, which replaces live-build's default of
live-boot with live-config), the shared hardware lists and a few
diagnostics. live-config is not installed: nothing is configured at boot, and
the environment's authentication rules are the package's. The environment
never becomes an installed system: its package conflicts with
`tilanux-system`.

## Boot presentation of the medium
Unchanged: the Tilanux Plymouth theme, the GRUB theme copied from
`tilanux-plymouth-theme` by `0200-grub-theme.hook.binary`, the hidden
one-second GRUB menu (`config/bootloaders/grub-pc/config.cfg`) and isolinux
menu, and the quiet kernel command line. The installed system's boot
defaults come from the same package's `/etc/default/grub.d` fragment in the
system payload, which the installer's `update-grub` reads.

## Signed archives
Both images install from the Tilanux archive named in
`config/archives/tilanux.list.chroot`, the public archive at
https://tilanux.github.io/apt, and from Debian's archive and security archive.
debootstrap verifies Debian with `debian-archive-keyring`. The Tilanux
archive's keyring package is fetched from the archive itself, verified by apt
against the keyring committed beside the list, and placed in
`config/archives/`, where live-build installs it into the environment before
its first apt update; the system payload's build source is Signed-By the
committed keyring. Neither build source stays in an image.

`TILANUX_ARCHIVE_URL` rewrites the archive list for the build alone, so the
ISO can be assembled against any signed APT repository, such as a candidate
served over loopback:
```shell
TILANUX_ARCHIVE_URL=https://example.org/tilanux-archive TILANUX_REVISION=... ./build.sh
```

## Outputs
`NAME.iso` and a copy of its payload manifest, `NAME.payload.manifest`.
The release workflow (`.github/workflows/release.yml`, on `main` only)
builds `Tilanux-<version>-amd64.iso` this way and publishes it with its
`SHA256SUMS`.

## Test artifacts
Run **Live ISO (test)** (`.github/workflows/live-iso.yml`) with the ID of a
successful **Build packages** run while its signed `repository` artifact is
available. The ISO checkout and the package source revision must match. The
workflow checks both images against the candidate manifest and uploads the
ISO, its SHA-256 checksum, the package lists and provenance as Actions
artifacts. It does not publish an OS release. `tests/boot.py` boots a
candidate ISO in a disposable virtual machine (**Candidate VM**).
