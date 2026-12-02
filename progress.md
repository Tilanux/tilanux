# Tilanux development record

The authoritative state of the Tilanux implementation: what exists, what
works, what is blocked and what is outstanding. The Git history, the CI
runs and the published artifacts are the primary record; this file is
the index. A fresh session should be able to resume from here alone.

Status model: **[V]** complete and verified; **[I]** implemented but not
verified; **[P]** in progress; **[B]** blocked; **[N]** not started.

Session: the engineering recovery, migration correction and release
completion (2026-12-02, resumed) — continuing the Tilanux migration after
an interrupted session, per the recovery mandate. The predecessor
record, through the identity migration and the archive infrastructure,
is preserved below under "The prior session's record".

## Repository state

- Canonical repository: https://github.com/Tilanux/tilanux
- HEAD at this session's start: `11bdf3e6` (verified against the remote).
- The workspace was lost to a sandbox reset and recovered by cloning the
  canonical repository; no work was lost — every prior commit was pushed
  before the interruption, and the recovered tree is clean.
- Deployment hosts: `Tilanux/apt` (the archive,
  https://tilanux.github.io/apt — empty until the first signed
  publication) and `Tilanux/tilanux.github.io` (the website,
  https://tilanux.github.io — live, deployed from `website/`).

## The verified CI failures, and their corrections

Both long runs the interrupted session left running have since
completed, both failed, and both failures are now corrected:

1. **Component CI** (run 46843919178, at `11bdf3e6`): configuring the
   framework's audio-client tests failed — `find_program` could not
   find `pipewire`. The tests spawn their own private PipeWire and
   WirePlumber daemons with test-local configurations; the component
   build environment resolved only Debian `Build-Depends`, which carry
   the libraries but not the executables. **Corrected**: a test
   dependency convention — `debian/<project>/test-dependencies` lists
   what an enabled test suite runs beyond its build dependencies, and
   `tools/build-deps.sh --tests` resolves it for the component CI. The
   framework's file names the real packages, verified against Debian
   trixie's contents: `pipewire-bin` (carries `/usr/bin/pipewire` and
   `/usr/bin/pw-cli`), `wireplumber` (carries `/usr/bin/wireplumber`),
   and `libspa-0.2-modules` (carries the SPA plugins the tests'
   pipewire.conf names: audioconvert, support, audiotestsrc). The audio
   tests are enabled, not disabled; the dependencies are the framework's
   own, not added to every package.

2. **Package CI** (run 46843893994, at `11bdf3e6`): `mk-build-deps`
   rejected the framework's control file — a duplicate `Replaces` field
   in one stanza. The stanza carried two relationships from two eras:
   the migration's `Conflicts/Replaces: titanium-framework` (correct —
   that package really existed in the Titanium archive) and a stale
   `Breaks/Replaces: libtilanux` inherited from the cutefish era's
   `libcutefish` transitional pair through two blind renames — a
   package that never existed in any archive. **Corrected**: the stale
   pair is removed; the valid migration relationship stands alone.

3. **The portal self-conflict** (found by the audit, not by CI):
   `xdg-desktop-portal-tilanux` declared `Conflicts/Replaces` against
   itself — the one case where the migration's old-name computation
   produced the new name. **Corrected**: the relationships name the
   real historical package, `xdg-desktop-portal-titanium`.

## The Debian metadata preflight [V, this session]

A reusable validator, `distribution/packaging/debian/preflight.sh`,
now guards every path that reads the packaging — the package pipeline's
plan job runs it before computing the manifest (a broken control file
fails in seconds, before any package compiles), the component
workflow's resolve job runs it on every push (packaging metadata
changes receive validation even when no C++ source path moved), and
both `build.sh` entry points run it locally. It checks, per project:
no duplicate field in any stanza (the class that killed the package
build); no self-referential Conflicts/Breaks/Replaces/Provides (the
portal class); every relationship target real — a first-party package
of the manifest, a documented historical name
(`debian/historical-packages`, the Titanium archive's actual binary
list) or a package Debian provides, virtual packages included (the
stale-libtilanux class); Depends and Build-Depends naming only real
packages; valid package names, a maintainer, an https homepage; the
changelog parsing, matching the control's Source and the manifest's
version; the manifest's source directory existing; and the dependency
graph resolving with no cycles. It found all four genuine defects in
the tree before this session's fixes and passes on the corrected tree.

## The metadata corrections [V, this session]

- The framework control: the stale pair removed (above).
- The portal control: the self-conflict corrected to the historical
  name (above).
- Maintainers: every Tilanux-maintained package now carries
  `Maintainer: Asaad Khan <developer.asaad@gmail.com>`. Maintainership
  is a packaging fact, distinct from copyright; the upstream authors'
  copyright notices in the sources and `debian/copyright` are untouched.
- Homepages: the invented per-component repositories
  (`github.com/Tilanux/<component>`) are gone; every first-party
  package points at the one monorepo. Ghostty's genuine upstream
  homepage and the project website (for the release and keyring
  packages) are preserved as they were.

## The plan job's git trust, corrected [V, proven in CI]

One more CI-only defect, found and fixed after the publication: the
plan container runs as root against the runner-owned checkout, and git
refused it as dubious ownership — silently, because the content
fingerprints read git's answer through command substitution. Every
tree-kind project then answered an empty version in the plan's
manifest, so no plan ever matched the published one and every push
planned a full rebuild — the publication run built 24 packages whose
inputs had not changed, and the no-change push after it began doing
the same before it was cancelled. The build job was never affected
(its container has always configured safe.directory), which is why the
published archive's manifest is correct.

Corrected: the plan job configures safe.directory as the build job
always did, and the plan's entry point (fingerprint.sh — not a
toolchain input, so no package is invalidated) fails loudly on any
empty version instead of planning a phantom rebuild. **Proven in CI**:
the next no-change push answered "Reusable from the archive: [all 28];
to build: 0" and skipped every job after the plan — the full-reuse
path (Case D) working in CI for the first time, alongside the
interrupted-build recovery the publication run itself exercised.

## The package recovery mechanism, corrected [I → V, proven in the publication run]

The interrupted session's recovery log — "error extracting
manifest.tsv: openat manifest.tsv: file exists; Run X's packages are
gone" — was misleading: every `packages-amd64` artifact carries a
manifest.tsv at its root, and extracting several runs' artifacts into
one shared directory collides on it; a collision was then reported as
the packages being unavailable. **Corrected**: each recovered run's
artifact is now extracted into its own directory keyed by the run id;
records are located per run; and acceptance verifies content, not
filenames — every file a record's Checksums-Sha256 section names is
checked against the sha256 recorded when the package was built, and a
project is recovered only from a run that has it complete and
checksum-verified. Reuse across several interrupted runs is preserved:
the first run holding a project complete wins it, and genuinely
missing sets are still rebuilt. **Not yet verified**: the mechanism
proves itself on the next interrupted-build recovery or a deliberate
exercise; it is implemented, exercised in review, but unproven in CI.

## The public record, corrected [V, this session]

The README claimed "The first Tilanux prerelease is published for
evaluation" — false; no release exists. It now states the five
distinctions plainly (source migration complete; build validation in
progress; signed package publication pending; ISO release pending;
graphical testing pending) and says no release exists yet. The
Releases section no longer promises published artifacts. The website's
download page already said "when no release is listed yet, the image is
not out — do not trust any mirror that claims to have it"; it stands.

## Component verification [V — run 46869829167, at c1ff8d6]

The comprehensive dispatch (toolkit, framework, core, compositor,
settings, store, terminal — the dependency chain the Store needs)
completed green: every component group built from the one checkout,
including the pinned ghostty-vt from its verified tarballs and the icon
theme as the toolkit's own test dependency, and every suite passed —

- toolkit: 721/721 (the re-measured line-break references, the
  recomputed thumbnail cache keys, the window-restore prefix fix, the
  menu glass over the icon theme);
- framework: 192/192 (the audio-client tests with their private
  PipeWire and WirePlumber);
- compositor: 166/166 (drag-and-drop through GTK, the X11 suite with a
  real Xwayland, the screenshots with the freedesktop sound theme);
- settings: 167/167; store: 16/16; terminal: 104/104 (bash, zsh, fish).

Zero failures. The path here, stated plainly: three runs failed on the
way — the audio tests' missing executables (the test-dependency
convention), the terminal's pinned dependency (built from its pin in
the closure), and one initializer brace my own re-measurement dropped
(fixed; the initializer now compiles and its values match the measured
behavior exactly, proven by a standalone probe before the push). A
"successful" empty-selection run in between proved nothing and was not
counted; the mandate's warning about those stands.

## Package publication [V — run 46869431321, all seven jobs green]

The signed archive is published at **https://tilanux.github.io/apt**
(snapshot `packages-20261202115238`), verified publicly:

- `InRelease` answers and its signature verifies against the committed
  keyring by exact fingerprint `8CFB 37F5 8317 8D82 9B90 7EEA C26D
  A370 6BB7 88F1` — the GitHub secret's key works, and the private
  half now exists nowhere else; the owner-backup caveat below stands.
- 28 binary packages, every one `tilanux-*` or
  `xdg-desktop-portal-tilanux`; zero titanium-era names.
- `tilanux-release` at `0.1.0+t7d2e1d54` — the release identity is
  Tilanux 0.1.0.
- The DEP-11 catalog serves 54 components, the store's entry carrying
  its `LicenseRef-Tilanux-Proprietary` license.
- The pipeline's verify job installed `tilanux-desktop` in a clean
  Debian 13 system from the public archive; the install job proved the
  os-release diversion's removal and reinstatement sequences against
  the 0.1.0 payload.
- The versioned snapshot release's manifest is byte-identical to the
  published archive's.

**The two Install failures before this one, and their actual cause.**
Both earlier runs installed the whole desktop cleanly and then failed
at the identity check. The first ran the unquoted pattern against the
payload's quoted `VERSION_CODENAME="trixie"`. The second — after the
pattern was "fixed" to the quoted form — failed identically, because
the quoted grep placed single quotes inside the workflow's outer
single-quoted `bash -c` string: the outer shell consumed them, and the
pattern reached grep unquoted again. The correction reads os-release
the way the system does — sourcing it — and compares the semantic
values, which no quoting form can defeat.

**The recovery mechanism, proven in CI.** This run's plan recovered
`tilanux-ghostty-vt`, `tilanux-release` and `tilanux-archive-keyring`
from the interrupted run's artifact — the per-run isolated extraction
working, the version and fingerprint matching, nothing rebuilt that
need not be — and built the 24 packages whose inputs the corrections
had changed.

## The signing key [V, with a standing caveat]

The archive key: `Tilanux Archive <archive@tilanux.invalid>`, ed25519,
fingerprint `8CFB 37F5 8317 8D82 9B90 7EEA C26D A370 6BB7 88F1`. The
public half is committed (the keyring package, the ISO's keyring); the
private half exists only as the `APT_SIGNING_KEY` secret of
`Tilanux/tilanux` — the session that generated it lost its local GnuPG
home to the sandbox reset, so the secret is the only copy. **The owner
must maintain an independently recoverable, securely stored backup of
the private key**, or deliberately accept that a lost secret means
rotating to a fresh key with a full archive republication. No private
key exists in any repository, and none ever enters `repo.tar`. The
secret's usability is proven the moment the first publication signs;
the signature is then verified against the committed keyring by exact
fingerprint in the pipeline itself.

## Branding [B]

The official master, `Tilanux_Logo.webp`, is not present in this
sandbox (checked again this session; the upload directory has no such
file). The mandate forbids substituting a generated approximation, so
the wordmark integration waits for the asset. The infrastructure is
ready: the master-asset policy, the reproducible derivative script
(`assets/branding/make-derivatives.sh`), the shared resource path
(`/usr/share/tilanux/wordmark.png`) and its consumers. The wordmark
files currently in the tree are the predecessor's placeholder and must
not ship in a release; the ISO must not be cut with a falsely
relabeled placeholder. The text-based `tilanux-text` Plymouth theme is
the restrained identity for constrained displays until then.

## Licensing [V]

`LICENSES/`, `docs/UPSTREAM.md`, `docs/COPYRIGHT.md`,
`docs/LICENSING.md`, `docs/PROVENANCE.md`, and every
`debian/copyright` — validated this session by the same preflight that
validates the rest of the metadata, and by review: the original work's
notices name Asaad Khan under `LicenseRef-Tilanux-Proprietary`; the
inherited code keeps its upstream notices (BSD-3-Clause, MIT,
GPL-3.0-only for the icon theme, GPL-2.0-or-later for the Plymouth
scripts, APSL-2.0 and the Chromium notices in the compositor);
the AppStream metainfo stays CC0; no inherited file is marked
exclusively proprietary. Uncertainty is recorded where it exists
(docs/COPYRIGHT.md's note on the wrong authorship metadata of the
predecessor's history).

## ISO and runtime testing [blocked on the official wordmark]

The release workflow stands; it consumes only published packages,
verifies the archive's release identity against the version being cut,
and refuses otherwise. The first release is **v0.1.0**, a prerelease.
No ISO exists.

**The blocker, stated precisely**: the wordmark files in the tree are
the predecessor's placeholder — inspection of the boot theme's logo
reads the lettering "Titanium" — and the official `Tilanux_Logo.webp`
master is not available to this sandbox (the upload directory carries
no such file). The mandate forbids publishing the placeholder as
Tilanux branding and forbids approximating the master, so the ISO
waits for the asset. Everything else the release needs is ready: the
signed archive above, the verified release identity, the consumers of
the shared wordmark path.

For when the ISO exists: a bounded, one-shot QEMU-TCG smoke test is
prepared (`.github/workflows/smoke-test.yml`) — boots the released
ISO's own kernel and live filesystem with the serial console added,
waits adaptively for the display manager, screenshots the framebuffer
and checks a rendered session is not a uniform screen, powers down
through ACPI, and keeps the serial log and screenshots as evidence. It
claims boot, a rendered session and clean shutdown — never application
functionality. Compilation and publication prove nothing graphical;
that standard stands.

## The in-place Titanium upgrade [unsupported, deliberately]

Not supported by this prerelease. The packages conflict with and
replace their titanium-* predecessors, which is correctness for a
fresh install; no upgrade path is promised, and none should be claimed
until a transition is actually tested.

## Infrastructure notes

- The session PATs are supplied in-conversation and used through a
  temporary credential helper only; no credentials exist in any
  repository or the workspace snapshot.
- Secrets on `Tilanux/tilanux`: `APT_SIGNING_KEY` (the archive key's
  private half — see the standing caveat above), `APT_REPO_TOKEN`
  (push access to the archive host), `WEBSITE_DEPLOY_TOKEN` (push
  access to the site repository).
- `repo.tar` is refreshed at session boundaries; it carries the outer
  workspace record, never credentials or the component checkouts (the
  canonical remote is the persistence).

---

## The prior session's record (preserved)

Session: the Tilanux migration (2026-12-02, interrupted) — the complete
engineering migration of the released TitaniumOS implementation
(current release 0.2.1, its store corrected twice, last as 0.1.2) into
one canonical monorepo under a new identity.

**Phase 0 — the App Store crash (corrected in TitaniumOS, first).** The
real 0.2.1 desktop still aborted `/usr/bin/titanium-store` at launch:
`SIGSEGV (signal 11)` on a Titanium Toolkit ThreadPool worker, two
crashes repeating the offsets `0x8d58a` and `0x8f39d`. Symbolized
against the exact shipped binary: both in the description markup
conversion — the replacement table's empty values were
brace-initialized null `const char*`s, so the first catalog description
carrying `<em>` or `<code>` died inside `strlen(nullptr)` under
`std::string::replace` on the catalog's worker thread. The original
function, verbatim from the shipped source, reproduces the exact SEGV
under AddressSanitizer. Corrected in `TitaniumOS/store` (`bad64ba` +
`ed63eda`), published through the Titanium archive as titanium-store
`0.1.2~git20261202072526.bad64ba-1+teb48bb5c` (snapshot
`packages-20261202072546`, all seven pipeline jobs green; no ISO
rebuilt for the correction). The APT upgrade path is verified against
the 0.2.0 ISO's own dpkg status: APT orders 0.1.2 over both 0.2.0's
and 0.2.1's store packages. The corrected application has still not
run on the affected machine; the physical launch check remains the
owner's.

**Phase 1 — the monorepo** (`e408d31`): the complete maintained source
of the 28-project distribution imported from its TitaniumOS
repositories' HEADs as plain trees, no Git history, exact revisions in
`docs/PROVENANCE.md`. `titanium-webkit` deliberately not imported (the
distribution does not build or ship it, audited during Titanium 0.2.0).
No tracked file of any source repository is ignored by its own rules.

**Phase 2 — the packaging toolchain** (`9806444`): content
fingerprints from the tracked source directories, not repository
commits; all five cache cases proven on this checkout (documentation
changes rebuild nothing; a store change rebuilds the store and the
metapackage; a toolkit change rebuilds exactly its 21 dependants; an
identical rerun reuses everything; an interrupted run's manifest
restores its finished packages).

**Phase 3 — copyright, licensing, provenance** (`c7febc5`): determined
from the import boundaries of the source repositories, not commit
metadata; the store's 44 source files and the framework's PackageKit
client — original work carrying copied upstream headers — now carry
their actual holder's notice under `LicenseRef-Tilanux-Proprietary`.

**Phase 4 — the identity migration** (`d66e983`): everything
first-party renamed together, producer with consumer; the packages
conflict with and replace their titanium-* predecessors; the
os-release diversion is registered under the package's own name;
Debian's own identifiers unchanged. The migration engine's first run
had a rename-safety defect that duplicated five packaging directories;
the damaged trees were restored from the commit and re-migrated, and a
full-structure verification passed before the commit.

**Phases 5–6 — branding and the archive** (`57760de`): the master-asset
policy and derivative script; a new ed25519 archive key
(`8CFB 37F5 8317 8D82 9B90 7EEA C26D A370 6BB7 88F1`), its public half
committed, its private half only as the `APT_SIGNING_KEY` secret; the
archive host `Tilanux/apt` and the website host
`Tilanux/tilanux.github.io`, one writer each.

**Phases 7–8 — the release workflow and the record** (`65e541e`,
`89698fe`, `11bdf3e6`): the ISO release workflow consuming only
published packages; the documentation, the website and their
deployment migrated, the forbidden built-from-scratch claim removed,
the new archive's address and fingerprint on the download page; the
component CI's bash correction.
