# The Tilanux packaging

Centralized Debian packaging for Tilanux, one directory of
the monorepo ([Tilanux/tilanux](https://github.com/Tilanux/tilanux));
the components carry no packaging of their own.

- `versions` is the component manifest: each project's upstream version
  and the monorepo directories its source builds from (`dir[,dir...]`,
  the first being the CMake source root).
- `debian/<project>/debian/` is the `debian/` directory of that
  project's Debian source package.
- `debian/build.sh` builds every package, in dependency order, from the
  one monorepo checkout.
- `debian/publish.sh` lays the built packages out as a suite of an APT
  repository and writes its indexes.
- `debian/libversion.sh` derives each package's snapshot version and
  build fingerprint; `debian/fingerprint.sh` is its CI entry point, and
  `debian/build-env.txt` pins the build container.

The installation ISO is assembled and released from the same repository
(`Distribution/ImageConstruction`), consuming the archive this packaging builds.

Distribution runs entirely on GitHub infrastructure: Actions build the
packages, the archive host's Pages serves the public APT repository,
Releases keep the versioned package snapshots, and the secrets sign
everything into place. Nothing external is involved.

## System installation and upgrades

`tilanux-system` installs the operating system. It depends only on the
essential system: the compositor, session services, display manager,
frameworks, file services, `tilanux-file-presentation`, the desktop
portal, System Settings, `tilanux-setup-assistant`, `tilanux-recovery`,
the release identity, the archive keyring, the boot, icon and wallpaper
resources, the Qt integration and zram swap (`systemd-zram-generator`,
configured by the package). The applications, Firefox ESR and Computer Use
are recommended, so each can be removed without removing the system.
Existing installations receive it through `tilanux-desktop`.

An upgrade keeps the applications it had: APT removes no package because
a Depends became a Recommends, and autoremove keeps recommended packages
(`APT::AutoRemove::RecommendsImportant` is true by default).

`tilanux-installation-environment` composes the installation medium: the
installer and the installation service, the compositor, session services
and display manager, Disk Utility and Terminal. It creates the
password-less `tilanux-installation` account, logs it in automatically to
the installation session, and ships its passwordless sudo rule and its
scoped Polkit rule. It conflicts with `tilanux-system`, so it never
becomes part of an installed system.

The transitional `tilanux-toolkit` package pulls in `tilanux-ui1`, which
depends on Foundation. The mount and operation daemons move from
`tilanux-filemanager` to `tilanux-file-services`, and the system file
chooser, previews and desktop file surface to `tilanux-file-presentation`;
both declare versioned `Breaks` and `Replaces` on the older
`tilanux-filemanager`. Their D-Bus identities, configuration paths and
executable locations stay unchanged.

Allow new dependencies during upgrades with `apt-get --with-new-pkgs upgrade`.
After an interrupted upgrade, check `dpkg --audit`, finish pending package
configuration and resolve dependencies with APT before starting a new
session. Restart the session to load the new libraries. Developer packages
are separate from the live system. The [SDK guide](../../Documentation/SDK.md)
lists runtime and development interfaces.

## Building

One checkout is the source of everything. From the repository root:

```shell
sudo apt install devscripts equivs --no-install-recommends
Distribution/Debian/debian/build.sh --install               # every package
Distribution/Debian/debian/build.sh tilanux-core settings   # just these
```

The build finds the monorepo as the packaging's grandparent
(`Distribution/Debian` sits two levels below the root), or through
`LV_MONOREPO`.

Packages are built in the order of the Build-Depends and Depends in
their control files. With `--install`, each package's build dependencies
are installed first and the package itself afterwards, so the next one
can build against it; without it, those must already be installed.

Each package is built from its component's tracked source directory, as
a `3.0 (quilt)` source package with a `.orig.tar.xz` exported by
`git archive` of that directory. A `debian/<project>/vendor` file names
untracked trees of the component that go into that tarball as well, such
as the Skia sources `System/Frameworks/TilanuxUI`'s `scripts/fetch-skia.sh` fetches;
a line starting with `!` leaves a path out. Source and binary packages
land in `out/debian/`.

A package whose CMake project compiles sources from several directories
lists them all in `versions`, comma-separated, the CMake source root
first. Its tarball then keeps the directories' repository-relative paths,
the vendor trees land under the root's path, its `debian/rules` passes
`--sourcedirectory=<root>` to debhelper (the preflight checks it), and
its fingerprint and stamp cover every listed directory.

tilanux-ghostty-vt, libghostty-vt as a static library that only the
terminal's build uses, has no source directory: it is built from the
release tarballs that `debian/tilanux-ghostty-vt/upstream` pins by
SHA-256, their signatures checked with minisign. Its names and paths are
its own, so a distribution's libghostty-vt can be installed beside it.
The build needs `curl`, `minisign` and Zig 0.17 on `PATH`;
`debian/tilanux-ghostty-vt/fetch-zig.sh` downloads the pinned Zig and
checks it.

grub-btrfs is built the same way from the upstream release tarball that
`debian/grub-btrfs/upstream` pins by SHA-256. Upstream publishes no
signatures, so its pins say `unsigned` instead of naming a key, and the
checksum is the whole check; a pins file that names neither a key nor
`unsigned` is refused.

`debian/publish.sh trixie-nightly repo/` lays those packages out as the
`trixie-nightly` suite of an APT repository under `repo/`; `--key FPR`
signs it with that key (signing is the only way the script produces
`InRelease` and `Release.gpg`), `--manifest F` places the build
manifest in the signed suite. The manifest names the source revision and
package snapshot. Before public installation the workflow requires the
deployed `InRelease` digest and its SHA-256 entries for the manifest and
AMD64 index. It compares APT's own signed metadata with that deployment
and checks the installed system version.

## Snapshot versions, fingerprints and reuse

A snapshot version names the exact inputs that produced the package:
`1.0~tree<stamp>.<source8>-1+t<pkg8>` for a component built from the
monorepo (the stamp is the date of the last commit that touched its
build inputs, `<source8>` the hash of the tracked source directory
itself), `1.0.1-1.<stamp>+t<pkg8>` for one built from pinned release tarballs,
and `1.0.<stamp>+t<pkg8>` for a native package. The `<pkg8>` suffix covers the
project's packaging tree, its pins, the toolchain (the pinned container
of `debian/build-env.txt`, the build script, the environment) and the
exact versions of the Tilanux packages it builds against — so an
ABI-relevant dependency change produces a new version, and a package is
never overwritten with different content under the same version.

Each project also has a build fingerprint over the same inputs plus the
content hash of its source directory and its dependencies'
fingerprints. The monorepo's commit a component happens to sit under is
not an input: a change to unrelated files — the documentation, another
component, the website — rebuilds nothing. CI computes the manifest of
the current inputs (`debian/fingerprint.sh`), compares it with the
published one, and restores every package whose fingerprint matches from
the last published snapshot, installing it instead of compiling it again
(`debian/build.sh --resume`). A change to Calculator rebuilds Calculator
and the metapackage that names it; a change to the toolkit rebuilds the
toolkit and everything that links it. When no input changed, nothing
builds at all.

## The APT repository

The workflow in the repository's `.github/workflows/build.yml` builds
and publishes, in this order: it computes the content fingerprints and
the reuse plan, builds or restores every package for amd64, assembles
the repository, signs it, verifies the signature against the committed
public keyring and the expected fingerprint, verifies the package set
resolves, installs the desktop in a clean system — proving the
os-release diversion's removal and reinstatement sequences along the
way — publishes the signed repository to the archive host, publishes the
versioned package snapshot to GitHub Releases, and verifies the deployed
archive through normal APT. An unsigned repository fails the run; it is
never published or consumed.

- Address: `https://tilanux.github.io/apt` (GitHub Pages of
  [Tilanux/apt](https://github.com/Tilanux/apt), the archive's
  deployment host — an artifact with one writer, this pipeline).
  Consumers reference it through the `tilanux-system` metapackage's
  `debian/tilanux.sources`, which `Signed-By` pins to the keyring
  package.
- Suite: `trixie-nightly` (Debian 13 trixie base), `main` component,
  `amd64` binaries plus the sources.
- Retention: the Pages archive holds the currently supported package
  set — one version per package, no debug symbols, no build logs. Each
  publish also creates a `packages-<build>` release with the full pool
  and metadata of that build, which later builds restore reusable
  packages from.

### The signing key

The archive is signed by `Tilanux Archive <archive@tilanux.invalid>`,
ed25519, fingerprint `8CFB 37F5 8317 8D82 9B90 7EEA C26D A370 6BB7
88F1`. The public key is committed in
`debian/tilanux-archive-keyring/keys/` and distributed by the
`tilanux-archive-keyring` package; every reference to the archive uses
`Signed-By` with it. The private key exists only as the `APT_SIGNING_KEY`
secret of the monorepo — GitHub Actions holds the only copy, and the CI
refuses to sign, and therefore to publish, without it. It imports the
key into an ephemeral home, asserts its fingerprint is exactly the
committed public key's, signs with that key, and verifies the result
against the committed keyring.

Rotation policy: this key was generated fresh for Tilanux — the
predecessor distribution's key was never available to reuse, by design.
Should the key ever need rotating — compromise, or the owner deciding to
— the procedure is: generate a fresh ed25519 key in an isolated
temporary GnuPG home, pipe the armored private key directly into `gh
secret set APT_SIGNING_KEY --repo Tilanux/tilanux` without storing it
anywhere else, replace the committed public key and every fingerprint
reference (the keyring package, the website, the documentation), bump
`tilanux-archive-keyring`, and republish. **No offline backup of the
private key exists**; if the secret is lost, rotation with a full
archive republication is the recovery path. There is no revocation
certificate on file — generating one alongside the next rotation is
recommended.

## Required secrets

`APT_SIGNING_KEY` — the ASCII-armored secret key of the archive signing
key above. Without it the publication pipeline fails by design.

`APT_REPO_TOKEN` — a token with write access to
[Tilanux/apt](https://github.com/Tilanux/apt), used only to push each
publication to the archive host.

## Releasing a version

Change the project's line in `versions` and add a matching entry to its
`debian/changelog` with `dch`.

A distribution release — the number the ISO and its release carry — has
one source: the `VERSION`, `VERSION_ID` and `PRETTY_NAME` of the release
package's `os-release` payload, which the `tilanux-release` package
installs as the system's os-release (and whose `VERSION_CODENAME=trixie`
keeps the Debian package suites and the installer's medium selection
working). To cut a release, set that file to the release's number,
publish the archive, and dispatch the ISO release of the same number:
the release workflow verifies the archive's `tilanux-release` agrees
with the release it is asked to cut, and refuses otherwise. Debian's own
identity stays where the diversion put it, `/usr/lib/os-release.debian`,
and is what the Settings page shows as the base system.

## License

Each package's licence is in its `debian/copyright`; the licensing of
the whole distribution is documented in the repository's
`docs/LICENSING.md`.
