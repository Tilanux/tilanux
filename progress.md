# Tilanux development record

The authoritative state of the Tilanux implementation: what exists, what
works, what is blocked and what is outstanding. The Git history, the CI
runs and the published artifacts are the primary record; this file is
the index. A fresh session should be able to resume from here alone.

Status model: **[V]** complete and verified; **[I]** implemented but not
verified; **[P]** in progress; **[B]** blocked; **[N]** not started.

Session: macOS Sequoia desktop visual redesign, WhiteSur icon theme, and
App Store removal (2026-12-13) — comprehensive native UI/shell visual
redesign across Toolkit, Compositor, Core, Portals, Qt platform theme,
and Settings; pinned pre-Tahoe WhiteSur icon theme (`v2025-02-10`); and
removal of `tilanux-store` from active desktop and packaging scope.

## macOS Sequoia visual redesign, WhiteSur icons, and App Store removal (2026-12-13)

- **[V] Shared visual system & Toolkit (`desktop/toolkit`)**: Adopted
  Sequoia light/dark surfaces, typography hierarchy, default macOS blue
  accent (`#007AFF` / `#0A84FF`), 28px controls, capsule switches and
  sliders, Sequoia traffic-light window controls, frosted popup glass
  without refractive distortion (`displacement = 0`, `chroma = 0`), and
  compact alert dialog styling. Aligned `qt-plugins` and
  `xdg-desktop-portal-tilanux` with the updated palette and default blue
  accent.
- **[V] Desktop shell, lock screen, polkit & Settings
  (`desktop/compositor`, `desktop/core`, `apps/settings`)**: Redesigned
  the Menu Bar (26px, crisp typography, Sequoia Control Center and Wi-Fi
  popovers with only real Tilanux controls), Dock (48px base icons,
  55px pitch, 7px rest gap, 64px thickness, refined magnification,
  fixed `DockPresentation` default pitch and bounce/badge geometry),
  Launchpad (Sequoia translucent search pill, 7x5 desktop grid, 4x4
  folders, page dots), Shutdown/Session/Not-Responding dialogs, Sonoma-
  composition Lock/Login Screen (fixed user-picker vertical alignment
  and 28px password pill), Polkit dialog, and Settings sidebar/groups.
- **[V] Icon theme (`assets/icons`, `distribution/packaging/debian/icons`)**:
  Replaced Colloid upstream assets with pinned pre-Tahoe
  `vinceliuice/WhiteSur-icon-theme` tag `v2025-02-10` (commit
  `2c89011b43443adf512c4a59037f0513c784c422`, GPLv3), preserving the
  `Tilanux` theme name, `@2x`/`@3x` scaled directories, and all 8 custom
  `tilanux-*` icons/links; updated CMake install categories, `LICENSE`,
  `AUTHORS`, `debian/copyright`, `debian/control`, and `docs/UPSTREAM.md`.
- **[V] App Store removal from active scope**: Removed `apps/store/`,
  `distribution/packaging/debian/store/`,
  `.github/workflows/store-integration.yml`, and active `tilanux-store`
  references across `versions`, `tilanux-desktop`, `release.yml`,
  `components.yml`, `README.md`, `docs/UPSTREAM.md`, and `website/`.
  Moved `flathub.flatpakrepo` into `tilanux-desktop` with
  `Depends: appstream, flatpak, packagekit` and
  `Replaces: titanium-desktop, tilanux-store` (without `Conflicts` or
  `Breaks`) so existing installations upgrade cleanly without forcing
  removal of `tilanux-store`, and recorded `tilanux-store` in
  `distribution/packaging/debian/historical-packages`.
- **[V] Component CI verification**: GitHub Actions `components.yml`
  run `49113680008` on `b4e09a4f` passed package metadata preflight and
  all 8 modified components with 1,253/1,253 tests green
  (`tilanux-toolkit` 721/721, `tilanux-framework` 195/195,
  `tilanux-core` 3/3, `xdg-desktop-portal-tilanux` 1/1, `settings`
  167/167, `tilanux-compositor` 166/166, plus `qt-plugins` and `icons`).
- **[I] Live hardware visual inspection**: Headless Wayland/Skia render
  and pixel tests passed in CI, but full interactive live-session visual
  inspection on target hardware/Wayland display remains to be confirmed
  post-merge.
- **Release status**: Existing `v0.1.1` prerelease left untouched;
  post-merge packaging verification runs through `.github/workflows/build.yml`
  on `main` without dispatching `smoke-test.yml` or `release.yml`.


Session: the production-grade App Store (2026-12-03, in progress) — the
store's stability, layout and functional completion, the real-backend
verification, Flathub preconfigured, and the release that carries it all.
The predecessor record (the branding and the 0.1.0 prerelease) is
preserved below; the migration-era records under it.


## The second continuation's record (2026-12-03, in progress)

Recovered from a lost workspace: the remote was verified at `4b1e62c`
(nothing newer), repo.tar was one era behind and was fast-forwarded,
and the interrupted session's uncommitted integration-test correction
did not survive the sandbox reset -- re-created from the runs' own
evidence instead. The state it left: components failing
`MenuTest.GlyphsOverGlassKeepTheirColour` (47143849002), the
integration run's real-backend job failing two tests (47141161473),
the package pipeline's upgrade job failing on conflicting Signed-By
(47143849027) after it had already deployed, and the published archive
serving that deployed snapshot (packages-20261203155520) -- live,
signed, and the correct baseline for the next upgrade validation.

Four failures, four causes, each read from its own log before anything
was changed (`ad969e2`):

1. **The toolkit's icon-theme fixture never built.** The
   test-dependencies files name Debian packages (the namespace
   build-deps.sh reads and excludes from apt), but build.sh looked the
   names up as versions-manifest project keys -- `tilanux-icon-theme`
   never resolved to `icons`, and the silent `|| continue` dropped it.
   The resolution now maps each name through the same package-to-project
   mapping the dependency closure uses; a project's own name resolves
   directly, anything else stays a Debian package. **Verified**: the
   toolkit components run (47170800015) builds and installs the theme
   before the suites, `GlyphsOverGlassKeepTheirColour` passes, the two
   icon tests that used to skip run and pass, 721/721 green.
2. **The local .deb test handed the daemon a relative filename.** The
   download resolves to its absolute path now. **Verified**: the full
   real sequence (inspect, simulate, install, confirm, remove) passes
   in both runs since (47170807951, 47172939867).
3. **The Flatpak latest-commit lookup answered from the wrong
   installation and hid its failure.** `flatpak remote-info` without a
   scope reads the system installation only (reproduced on the
   sandbox's own flatpak 1.16.6), and the test discarded its stderr.
   The lookup is libflatpak's own `fetch_remote_ref_sync` in the named
   installation with the API's own words on refusal; the history lookup
   names its scope and keeps the CLI's output as its diagnosis; the
   launch check moved before the user installation and names `--system`,
   so it launches the deployment the test made. Two further defects in
   the app test's never-executed paths surfaced as it advanced: install
   has no `--commit` option (the deploy is `update --commit`'s,
   `1cdd1a6` -- rehearsed end to end on the sandbox against the real
   flathub first), and the runtime read asked for `[Application]
   Runtime` where the metadata writes `runtime=` (`b85e5df` -- read
   from the real deployed metadata locally). The store's own metadata
   reading is unaffected: the permission listing enumerates keys, the
   .flatpakref keys are that format's capitalized ones.
4. **The upgrade test declared the archive source twice over.** The
   baseline install brings the production `tilanux.sources` (the
   desktop ships it: public archive, production keyring); the job then
   wrote a second declaration of the same source with the mounted
   keyring -- conflicting Signed-By, an error APT refuses outright. The
   temporary line goes away and the production declaration itself
   answers, its URI exchanged for the candidate repository (the deploy
   publishes that exact tree to that address), re-exchanged after the
   upgrade in case the upgraded desktop reinstated the file; the
   signature requirement stays exactly what an installed system
   carries. **The release gate is re-sequenced with it**: the upgrade
   job now runs before the deploy (needs plan and repository, parallel
   with the clean install), and the deploy needs both -- a candidate
   that fails an existing installation is no longer published first
   and failed after.

A fifth fixture defect the advancing test exposed: the launch check
died before the application started (exit 3, xauth command not found)
-- xvfb only recommends xauth and the container installs without
recommendations; xauth and hicolor-icon-theme (whose index.theme
flatpak's own gtk-icon-cache trigger copies into every deployment)
join the container's install list (`665edb1`).

The runs on the corrections: 47170800015 (toolkit) green, 721/721;
47170807951, 47172939867 and 47175093651 each green on sanitizers and
3/4 integration, each advancing past the previous failure (the .deb
sequence, the runtime and the Flathub lookups all verified green along
the way); two superseded package runs cancelled with nothing lost
(their stores were being built from source the next commit replaced).
The packages pipeline on `b85e5df` (47175075882) is green end to end
-- all eight jobs, the upgrade gate first in its new position: the
baseline (packages-20261203155520, what the failed run had deployed)
proposes exactly 4 upgraded and nothing removed, completes, leaves
nothing held back, and the deploy published only after it passed; the
public archive now serves packages-20261203183337. The website's store
copy is already live (features and index pages carry it).

The 665edb1 runs closed the verification: the integration run
(47177593814) is green whole -- all four real-backend tests, the
application path end to end (discovery through the Flathub metadata,
the older-commit deploy, the store's own update to the remote's
latest, the resolved runtime, the installed list, the update check,
the Xvfb launch of the system copy, the user installation, the
removals) beside the sanitizer suites (195/195 and 23/23); and the
packages run (47177579751) resolved that its workflow-only change
touched no package and skipped everything after the plan -- the
published archive stands as b85e5df built it: tilanux-store 0.2.0,
tilanux-release 0.1.1, snapshot packages-20261203183337.

The release is out. The ISO workflow (47179572036) cut Tilanux 0.1.1
from the published archive -- the release log itself records the store
it embeds, tilanux-store 0.2.0~tree20261203183304.f3ba2ca7, the exact
tested package -- and published it as the v0.1.1 prerelease:
Tilanux-0.1.1-amd64.iso, 1,640,955,904 bytes, SHA-256
98ca46fe4e4833411c7fd9a7cdcf3674a215cf5b66d2fecdee6fdf005e7209e7,
beside its SHA256SUMS; v0.1.0 and every package snapshot stand
untouched below it. The bounded smoke test against the released image
(47181484457) is green: the boot reaches its targets, the framebuffer
carries a rendered session (1280x800, 8002 distinct sampled colours,
no pure black), the squashfs's own os-release answers Tilanux 0.1.1 on
Debian trixie, and the live user's serial-console poweroff is observed
on the serial line -- the evidence in the run's artifact. The
website's download page now features 0.1.1 with its checksum and the
upgrade note for installed 0.1.0 systems.

What genuinely remains, beyond this record's scope: the owner's
physical verification -- booting on real hardware, installing to a
real disk, the store's windows on the real compositor, the Polkit
authentication prompt in a real session -- and the interactive QEMU
pass; no claim of those is made anywhere in this record.

## The continuation session's record (2026-12-03, in progress)

Resumed at `46043ff` (remote verified, workspace recovered from repo.tar
and fast-forwarded). The four confirmed blockers and their state:

1. **The PackageKit protocol and transaction-safety corrections [V]** —
   committed as `46043ff`: GetDetailsLocal and InstallFiles take the
   files' paths ("as"/"tas", the daemon's own interface definition,
   verified against packagekit 1.3.1-1+deb13u1's introspection XML and
   its sources), the SIMULATE and ONLY_TRUSTED wire bits are 1<<2 and
   1<<1 (pk_bitfield_value: 1 << enum), the filters NEWEST/ARCH are
   1<<16/1<<18, WAITING_FOR_AUTH is 31. Regression tests pin the wire
   values against a fake daemon whose handlers are typed to the
   daemon's signatures; simulations assert the plan answers and nothing
   reaches the committed-change lists. Component CI green
   (47118936692 on `46043ff`, 47134357504 on `4128b90`). The real-daemon
   integration run is in flight (below).
2. **The Flatpak application/runtime verification [I]** — the
   integration tests now verify through libflatpak's own queries (exact
   ref, scope, origin, commit), a maintained runtime branch (26.08), a
   real desktop application end to end (discovery through Flathub's
   AppStream metadata, system and user installs, runtime resolution,
   older-commit update, Xvfb launch, removals). In flight in the same
   integration run.
3. **The SVG heap-buffer-overflow [I]** — one 1-byte read past an
   840-byte SkSVGSVG allocation in the sanitizer job's layout tests.
   The sanitizer configuration now carries `-g` (`4128b90`): the report
   names exact source lines instead of nearest-symbol guesses. The
   symbolized report is the next evidence; structure-layout
   speculation is closed (both compilers measure 840; the public
   define set is layout-neutral — verified against the pinned revision
   ea1e651d's headers and BUILD.gn).
4. **The Flathub preconfiguration in the installed package [P]** — the
   store .deb provably carries the file (both runs' artifacts
   inspected: `dpkg-deb --contents`, extraction, md5 against the
   package's own md5sums), dpkg 1.22.22 provably places it (a
   single-package `dpkg --instdir --unpack` of the production artifact
   records and extracts the path), the pinned Debian image carries no
   dpkg path-excludes (layer inspected), and flatpak's Debian build
   (1.16.6-1~deb13u4 source, scan/apply functions byte-identical to
   upstream) only ever reads remotes.d. The historical green 0.1.0
   Install job in the same image proves Tilanux files extract there
   (os-release checks passed), with the same absent file-path trigger
   processing — that absence is a constant of the container and a red
   herring. The Install job's check now gathers its own evidence when
   it fails (`4128b90`): filesystem, dpkg's list, dpkg -V, a store-only
   reinstall (the file returning names another package's configure
   step as the deleter), and a flatpak reinstall on top. Run 47134358082
   (all 28 packages reused/recovered, none rebuilt) carries it.

Continuation point: the forensics run's Install answer, the integration
run's real-backend and symbolized-sanitizer answers; then the smallest
correct fixes, the package publication, the 0.1.1 ISO through the
existing release workflow, and the website's store copy.

## The prior session sections

Session: the production-grade App Store (2026-12-03, in progress) — the
store's stability, layout and functional completion, the real-backend
verification, Flathub preconfigured, and the release that carries it all.
The predecessor record (the branding and the 0.1.0 prerelease) is
preserved below; the migration-era records under it.


## Repository state

- Canonical repository: https://github.com/Tilanux/tilanux
- This session began at `53aedba` (verified against the remote, clean
  tree) and worked on the `store-production` branch; that branch merged
  to `main` at `f42b0e0` (both tips identical, verified against the
  remote after a fetch) and the temporary branch is deleted, locally
  and remotely -- `main` is the only branch, and every Store commit is
  reachable from it. All subsequent work continues directly on `main`.
- The engineering skills the session follows are installed and pinned
  (ECC at revision `db7f2a6f`, reviewed): `cpp-coding-standards`,
  `cpp-testing`. The discipline is written into `docs/engineering.md`.

## The store's confirmed defects, and their corrections [P]

Found by reading the actual implementation, each corrected on the
`store-production` branch:

1. **Unstable vector-position operation identities.** The pages cancelled
   by index into `OperationManager::tasks()`, and the manager's own
   compaction (whose keep-count arithmetic was also wrong) shifted the
   indices under live callbacks -- a cancel could land on the wrong task.
   Every task now carries a stable id for its whole life; the pages
   cancel, retry and follow by it; the pruning keeps the newest 24
   finished tasks and never a queued or running one.
2. **Unguarded asynchronous answers.** The Flatpak worker's answers are
   posted to the loop and can dispatch after the window, a page or the
   manager that asked is destroyed; the sources page's rows held `this`
   across rebuilds; the sideload page's inspection answered into
   whichever file was shown last. Every answer now checks a guard that
   expires with its owner; the worker's own alive flag drops anything
   dispatched after its teardown; the sideload page carries a generation
   token.
3. **The removal dialog race.** A dialog the user dismissed (or accepted)
   before the removal simulation answered was touched by that answer --
   a use-after-free in normal use. The check now survives its dialog,
   records an early acceptance, and runs the removal when the answer
   permits it; the window owns the checks and dies with them.
4. **The toolbar overflow.** The header row's search field had a fixed
   260 logical pixels and no shrink; at the smallest window (700) with
   the widest sidebar (320) the row overflowed the window edge -- worse
   with longer translated titles; this is the "misplaced buttons and
   toolbar failures" class the owner reported. The search field is now
   the row's one filling item. A layout regression test configures the
   window through six sizes, renders frames, asserts the field's
   geometry, and keeps the frames as the CI's evidence artifact.
5. **The Flatpak toggle never worked.** The sources page passed the
   catalog's prefixed remote id where libflatpak wants the remote's own
   name. Fixed, with a reload of the sources after a successful change.
6. **The static search timer.** A function-local static Timer shared by
   every window, its callback capturing `this` -- dangling after the
   first window's destruction. A member now.
7. **Local files read by their names alone.** The sideload page
   dispatched by file extension. Content decides now: the ar archive of
   a .deb, the gzip of a bundle, the group header of the two INI forms,
   the name only a hint.
8. **The authentication agent's two flickers.** A queued request's
   dialog was shown while the dying one's window still stood (one frame
   of two always-on-top dialogs, then a vanish), and the notice row
   collapsed and expanded the window on every failed password attempt.
   The next dialog now waits the one turn the old window needs to go;
   the notice row keeps its height. The audit found the agent otherwise
   sound: one window per request, reused across attempts, mapped once
   at its final fitted size -- and nothing in it can touch another
   process's window.

## The store's completion [P]

- **The source choice**: the details page offers it where several sources
  can install one application (the native repository or any Flatpak
  remote that carries it), the choice governing the install and, where
  both variants are installed, the removal; a queued task keeps the ids
  it was given whatever the choice changes to. The installed Flatpak's
  permissions, from its own metadata, join the page's facts.
- **The state the pages show**: Discover says it is reading and names the
  error when the sources answered with nothing; the updates page says it
  is checking and disables the button while it does; the downloads page
  retries what failed or was cancelled.
- **The restart recommendation**: the framework's PackageKit client reads
  RequireRestart (the restart values verified against PackageKit's own
  `pk-enum.h`), and a finished native update suggests the restart its
  packages asked for.
- **The Flatpak catalogs fetched**: the store fetches the remotes'
  application catalogs in the background of every start where a system
  remote exists -- a fresh system had none of that data cached, and
  nothing else was fetching it. The AppStream reader re-reads what the
  system acquired when the fetch lands.
- **Bundles and references inspected**: a .flatpakref's ref, repository
  and runtime flag read from the file; a bundle's own ref read from the
  transaction that would install it, resolved but never run.

## The distribution changes [P]

- **Flathub preconfigured**: the store's package installs the official
  Flathub repository file (byte-identical to Flathub's own, SHA-256
  `3371dd25...ea03a`) at `/usr/share/flatpak/remotes.d/` -- the
  mechanism verified in flatpak 1.16.6's own sources: applied once to
  the default system installation, recorded, and never re-added after a
  user deliberately removed the remote; user installations untouched.
- **Dependencies**: `apt-config-icons` (the Debian catalog's icons) and
  `desktop-file-utils` join the store's Depends; the rest of the
  ecosystem chain was already complete (packagekit and polkitd through
  tilanux-core, the portal through the portal package, appstream, flatpak
  and shared-mime-info through the store itself).
- **Version**: the store says **0.2.0** -- a completion, not a
  correction. The changelog and the metainfo (which also loses the
  invented per-component repository the packaging corrections removed
  everywhere else) carry it.

## The verification [P]

- **Component CI** on the branch: framework + store + core (the agent),
  through the same `tools/build.sh` path as ever; the store's suites are
  the existing description/recordbuilder/window tests plus the new
  operations tests (stable ids, queued cancel, retry, replacement,
  shutdown with answers in flight -- the sanitizer-visible one) and the
  layout tests with their rendered evidence.
- **The integration workflow** (`.github/workflows/store-integration.yml`):
  a disposable Debian 13 system with the real system bus and the real
  PackageKit daemon, where a real signed Debian package is inspected,
  simulated, installed, verified by the package system itself and
  removed; and with the network's Flathub, the preconfigured remote
  answers and a real runtime installs system-wide, is verified from
  Flatpak itself, and removes. A second job builds the store's suites
  under AddressSanitizer and UndefinedBehaviorSanitizer
  (`tools/build.sh --sanitize`, first-party code only, Skia and PDFium
  keeping their own configurations). The integration-labelled tests are
  excluded from the component runs and skip themselves honestly where a
  service is not there.
- **What remains manual**: the physical verification -- booting on real
  hardware, the installer to a real disk, the store's windows on the
  real compositor, the authentication prompt in a real session -- and
  the interactive QEMU pass. No claim of those is made anywhere.

## The first integration run, and its corrections

The merge to `main` (fast-forward, `f42b0e0`) passed component CI
(run 47088523956 on the branch, 47090384761 on `main`) and dispatched
the package pipeline and the integration workflow together. The
package plan rebuilt exactly the changed closure -- tilanux-framework
(the RequireRestart reading), tilanux-core (the agent) and their
dependants -- reusing the other 19 published packages. The integration
run (47090568312) failed both jobs, and both failures were diagnosed
from the logs, not guessed at:

1. **The sanitizer build instrumented the vendored PDFium.** The
   pdfium-objects target compiled the fetched third-party sources with
   the run's `-fsanitize=address -fsanitize=undefined`, and Debian's
   patched abseil (the system headers the pdfium shim redirects to)
   does not survive constant evaluation under `-fsanitize=undefined`
   -- reproduced exactly on the sandbox's own g++ 14.2 and trixie
   abseil before the fix was written. The design was already stated in
   build.sh's own header -- the fetched third-party builds keep their
   configurations -- but nothing implemented it for PDFium, which
   compiles in-tree. `desktop/framework/pdf/CMakeLists.txt` now negates
   every `-fsanitize=` the configuration carries, per sanitizer, for
   the vendored objects; an ordinary build carries none and compiles
   byte-for-byte as before (verified in both configurations).
2. **The Flathub step called `flatpak remotes` with an argument it
   does not take** ("Too many arguments"). It now asserts the remote
   is configured (`flatpak remotes --system | grep -qx flathub`) and
   prints the details of what is there.
3. **The daemon path and flag were wrong, and the bus hid it.**
   Debian 13's daemon is `/usr/libexec/packagekitd` (verified from the
   trixie package's own file list), and its idle-timer switch is
   `--disable-timer`, singular -- but the wrong invocation was masked
   because the system bus D-Bus-activates the daemon on demand. The
   step now checks the daemon's presence and starts it explicitly.
4. **The sanitizer job ran the suites twice.** build.sh already runs
   the store's and the framework's suites under the sanitizers, in the
   session-bus environment the component CI proved; the job's second
   ctest pass would have rerun them as root without that session bus,
   verifying nothing twice. The redundant step is removed.

The superseded package run this correction replaced (47090384843,
building the pre-correction framework) was cancelled rather than
published: every package it was building -- the framework and its
whole dependant closure -- would have been rebuilt from the corrected
source anyway, and its publication would have been replaced within
hours. The correction rides one push; the pipeline that push triggers
is the single publication of the completed milestone.

## The second integration run, and what it added

The corrected integration run (47094925428, on `f92f9af`) taught three
things, each verified before it was fixed:

1. **The PDFium sanitizer exclusion works.** The build sailed past the
   vendored sources that died before -- the negation compiled them as
   upstream builds them -- and died later, at the test discovery:
   LeakSanitizer runs with AddressSanitizer at every process exit, and
   the test binary the discovery executes constructs the headless
   Application, whose font configuration leaves Debian fontconfig's
   own process-global caches allocated at exit. The CI leak and its
   suppression were both reproduced and proven on the sandbox's own
   trixie (same bytes, same offsets, same build id): a suppression
   naming `libfontconfig` silences exactly those caches, while a
   first-party allocation beside them is still reported and still
   fails the run. `tools/lsan-suppressions` carries it; build.sh
   exports it through LSAN_OPTIONS for every sanitizer configuration
   and passes it through to the test run explicitly.
2. **gitiles answers transient 503s.** The real-backend job's build
   died fetching PDFium's pinned dependencies (curl exit 22, one 503).
   fetch-pdfium.sh now retries every gitiles answer -- bounded, with
   growing waits, each attempt in a file of its own so a half-delivered
   answer can never mix into a retried one -- and both the packages
   pipeline and the integration workflow cache the fetched PDFium
   exactly as they always cached Skia, so a warm run does not even ask.
3. **The release needs its identity in the archive.** The release
   workflow cuts an ISO only against an archive whose tilanux-release
   names the same version, so the 0.1.1 ISO requires tilanux-release
   0.1.1: the os-release, the changelog and the manifest now say 0.1.1,
   and the package pipeline's install job no longer asserts a hardcoded
   version -- it reads the identity from the packaging's own os-release
   source and compares the installed system against it.

The pipeline also gained the upgrade verification the milestone
required and nothing had covered: a new job installs the desktop from
the snapshot the public archive served before the deploy -- what every
existing Tilanux installation, the v0.1.0 ISO's included, actually
carries -- and upgrades it through the newly deployed public archive
with the same command the release notes give. It must propose removing
nothing, complete, leave dpkg's audit empty, hold nothing back in
either upgrade mode, carry the store, the framework and the release
package at exactly the new manifest's versions, and keep the os-release
diversion whole across the tilanux-release upgrade.

The superseded second package run (47094844803, building toward a
0.1.0-identity publication the release would immediately replace) was
cancelled for the same reason as the first. The components run
(47094844798) completed green on `f92f9af` before any of this, so
nothing in flight was lost to it.

## The third integration run: the findings the sanitizers were for

The run on `f3927fd` (47097566192) got through everything the earlier
corrections built, and what failed then were findings, not
infrastructure -- each diagnosed from its own report before anything
was changed:

1. **The integration step called a ctest option that does not exist.**
   `--label-filter` is not ctest's; the label regex is `-L`, and a
   not-taken Flathub path now excludes its test by name with `-E`
   instead of setting a gtest filter ctest never receives. The job's
   own evidence before this: the store's whole suite passed 23/23 in
   the disposable system, unsanitized, through build.sh's run.
2. **A first-party leak, found and fixed.** The fprint client's device
   release kept its own pending EnrollStop call alive for a reply whose
   content it ignored: a cycle of the slot holding the callback that
   held the slot, and a non-floating sd-bus slot pins its bus, so the
   connection's end left the bus, the slot and the closure allocated --
   LeakSanitizer saw it in four fprint tests, all functionally green.
   The fix is in the finding: the bus delivers a connection's calls in
   order, and Release is sent either way, so the release is two
   fire-and-forget sends -- EnrollStop, then Release -- with nothing
   kept alive for an answer that no longer exists. The sd-bus
   floating-slot semantics the analysis rested on are the library's own
   documented ones, read from the trixie package's man pages.
3. **A Skia-internal mismatch, scoped out honestly.** The one
   thumbnailer test that loads a font file walks Skia's FreeType
   typeface machinery, whose own configuration this project does not
   instrument; that code pairs one allocation's new with a
   differently-sized delete of its own, and AddressSanitizer's global
   operators see it. The finding is Skia's -- both stacks are inside
   the toolkit's Skia-adjacent code -- and the exception is scoped to
   that one suite in its own CMake file, with the reasoning; every
   other test of every suite keeps the check.
4. **GLib's process globals, suppressed with the cost named.** The
   store's suites link appstream, flatpak and ostree, and GLib's own
   type-and-quark allocations (two-frame g_malloc stacks, no
   first-party frame) leak at every process exit. The suppression
   names g_malloc and g_realloc, verified against the CI's exact glib
   build on the sandbox; its documented cost is that a GObject library
   object first-party code fails to unref is invisible to
   LeakSanitizer, while every first-party C++ allocation stays fully
   checked -- a strictly stronger verification than turning leak
   checking off.

5. **The store package's Flathub file was packaged twice over, and the
   second packaging broke the build.** The package pipeline's build of
   the store aborted in dh_install: the CMake install already places
   flathub.flatpakrepo under usr/share/flatpak/remotes.d in the
   single-binary package's own staging -- as it does everything the
   package ships -- and the additionally added .install file, the only
   one of any app package, told dh_install to look for the same file
   where it never was, in debian/tmp. The entry is gone; the CMake
   install is the one packaging of the file, exactly as every other
   first-party payload is packaged. The install and upgrade jobs now
   assert the file's presence in the installed system -- a clean
   install must carry it, and an upgrade from the 0.1.0-era archive
   must gain it -- so this path is verified, not assumed, from here on.

The packages run's own build failed at the store after every package
before it had built, and its artifact holds those finished packages:
the pipeline's recovery restores them wherever their fingerprints
still match, and the framework closure rebuilds from the source that
now carries the fprint fix. Nothing was cancelled this time -- the run
failed as it should have, on a real defect, before publishing
anything.

## The plan from here

1. The integration workflow green on the final source: the real
   backends (PackageKit install/remove, the Flathub runtime) and the
   suites under the sanitizers.
2. The package pipeline on the same: the framework closure and the
   natives rebuilt, published through the signed archive; the clean
   install, the public verification and the existing-installation
   upgrade all green on it.
3. The ISO through the established release workflow, the v0.1.1
   prerelease, the bounded smoke test against the published image.
4. The website's store copy and this record closed.

---

Session: the official branding and the 0.1.0 prerelease (2026-12-02,
continued) — the owner-supplied `Tilanux_Logo.webp` integrated through
every packaged consumer, the minimally changed packages published, the
first ISO released as v0.1.0, the smoke test run against it and the
record closed. The predecessor record, through the identity migration
and the archive infrastructure, is preserved below under "The prior
session's record"; the intermediate recovery record is preserved in
place below.

## Repository state

- Canonical repository: https://github.com/Tilanux/tilanux
- This session began at `b47aa11` (verified against the remote, clean
  tree) and advanced through the branding integration (`5a69d6d`), the
  verification corrections (`186d157`), the website's official wordmark
  and the component-preflight repair (`66dd74e`), the release
  verification's two focused corrections (`db2647a`, `5dba034`) and the
  smoke test's boot-command-line correction (`e52812e`).
- Deployment hosts: `Tilanux/apt` (the archive,
  https://tilanux.github.io/apt — live, published by this session's
  branding run) and `Tilanux/tilanux.github.io` (the website,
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

## The public record, corrected [V — then; updated this session]

The README claimed "The first Tilanux prerelease is published for
evaluation" — false; no release existed then. It was corrected to state
the five distinctions plainly and to say no release existed yet; the
website's download page said "when no release is listed yet, the image
is not out — do not trust any mirror that claims to have it".

[Updated this session: with v0.1.0 genuinely published, the README's
status block and Releases section carry the real release, its size, its
SHA-256 and its links; the website's download page links the actual ISO
and checksum, calls it a prerelease, and distinguishes the automated
QEMU boot test from the pending physical verification. No page anywhere
promises an in-place Titanium-to-Tilanux upgrade.]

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

## Branding [V — the official wordmark, integrated and verified]

The owner supplied the master, `Tilanux_Logo.webp` (2048×333 WebP with
alpha and an ICC profile, content bounds 2021×316, SHA-256
`c67db01b9480b170b430e75486fb7c2831c802663b02d94a38205e98d6200233`);
it is committed unmodified at `assets/branding/Tilanux_Logo.webp` and
is the only source of every wordmark the system presents.

`make-derivatives.sh` was the missing link's fix: it now installs its
lossless derivatives into the trees that actually package them — the
shared system wordmark (the master's own 2021×316 crop, ICC carried) at
`debian/tilanux-release/branding.d/usr/share/tilanux/wordmark.png`, the
path `debian/install` ships and both the installer and Settings draw;
the boot logo (845×132 — the largest the Plymouth script ever draws,
22% of the 1920×1080 design at a 4K framebuffer) at
`assets/plymouth/tilanux-logo/logo.png`, which the plymouth-theme
package builds from; and the website's copies. The predecessor's
placeholder files — lettering reading "Titanium" — are retired, and
the retired placeholder bytes can never ship again: a new branding
consistency check (`assets/branding/check-branding.sh`) verifies the
pinned master by checksum, every derivative file against the
`derivatives.sha256` manifest, the installed copies' byte-identity, the
consumer wiring (the release package's install file, the installer's
and Settings' shared path, the Plymouth theme's own references), PNG
header geometry, and that no tracked image matches the known
placeholder checksums. It runs in the package pipeline's plan job, the
component resolve job and every ISO release build — no OCR, no visual
guesses, checksums and structure only. It failed its own negative test
(a corrupted derivative) before being trusted.

The visual pass, for the record: an offline vision-model inspection of
the master and both derivatives on dark and light surfaces — all read
"Tilanux", identical letterforms and metallic material, smooth edges,
no borders or added backgrounds, no clipping. The boot theme's script,
progress bar and black background are unchanged; the GRUB theme and
the isolinux splash (plain black) carry no predecessor lettering.

## The branding publication [V — run 46897794033, all seven jobs green]

The push of the branding integration planned exactly the right closure
— rebuilt: `tilanux-release` (its packaging tree carries the wordmark),
`plymouth-theme` (its source tree carries the boot logo), and their
genuine runtime dependants `settings`, `store`, `tilanux-installer`,
`tilanux-desktop` — six builds, twenty-two reuses, nothing else
invalidated; the plan job's own log is the evidence. The publication
(snapshot `packages-20261202140120`) is verified: `InRelease`'s
signature checks against the committed keyring by exact fingerprint
`8CFB 37F5 8317 8D82 9B90 7EEA C26D A370 6BB7 88F1`; all 28 packages
serve from the public archive; the published `tilanux-release` is
`0.1.0+ta11b8ac1` and its installed `/usr/share/tilanux/wordmark.png`
is byte-identical to the official derivative (SHA-256
`79e5ec187bd2172ed43d94648961fff15e768b391779e3560e81fb9a0defdc09`),
and the published `tilanux-plymouth-theme`
`1.1~tree20261202140052.96055956-1+td0e84560` carries the official
boot logo (`1b1fa12a5cadfd5a45236df9cda7e64848be45adc16987905dfae5aa50d80b33`)
— both verified by downloading the archive's own packages and hashing
their payloads. Two no-change runs after it (46902255697, 46910093509)
reused all 28 packages and built nothing, again.

One CI defect surfaced and was corrected on the way: the component
resolve job's container command carried a shell-quoting defect (an
apostrophe escape that consumed the rest of the script) — run 46897794046
failed on it, and the corrected run 46902255676 passed the same checks.
The component build tool also learned that an asset-only component
(the Plymouth theme) carries no CMake build; the first selection of it
would have failed configuring a nonexistent build system.

## The ISO release [V — run 46910090194; **v0.1.0** published]

`Tilanux-0.1.0-amd64.iso` — 1,619,443,712 bytes, SHA-256
`65650cebd40bf13d5121f1f8c083de8954d8a24760e1125e2462f24f496460a7` —
is published as the **v0.1.0 prerelease** with `SHA256SUMS`:
https://github.com/Tilanux/tilanux/releases/tag/v0.1.0. The assets
were downloaded from the release page and the checksum verified
against `SHA256SUMS` and recomputed independently; the live
filesystem's own os-release answers `ID=tilanux`, `ID_LIKE=debian`,
`VERSION_ID=0.1.0`, `VERSION_CODENAME=trixie`, `PRETTY_NAME="Tilanux
0.1.0"`, and its `usr/share/tilanux/wordmark.png` and Plymouth logo
hash-match the official derivatives — verified locally from the
downloaded image with the workspace's own ISO/squashfs readers, and
independently by the release workflow's content verification.

The release workflow now verifies the finished image before
publishing: the hybrid boot record, the kernel and initramfs under
`/live`, the boot menu's Tilanux config byte-for-byte, the os-release
payload semantically, the official wordmark and boot logo
byte-for-byte, the installed desktop, installer, store and Firefox
ESR, `tilanux-release 0.1.0`, and the signed archive's APT source and
keyring. Two runs refused to publish before the third succeeded —
both were verification defects, not image defects, and both
corrections were focused: the theme lives in the customized
`config.cfg` that grub.cfg sources (not in grub.cfg itself), and the
dpkg version field sits deeper in the stanza than a fixed -A3 grep
reaches. The images were never wrong; the checks were, twice, and the
published image is the one all the checks passed on.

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

## ISO and runtime testing [V — the QEMU smoke test, green against v0.1.0]

The bounded, one-shot QEMU-TCG smoke test booted the published ISO's
own kernel and live filesystem — **run 46926548732, green**, its
evidence kept as the run's artifact:

- **boot**: the serial log carries `Started tilanux-dm.service - Tilanux
  Display Manager` — the display manager started.
- **desktop**: the framebuffer screenshots (1280×800) show a fully
  rendered session — 4742 distinct sampled colours, zero pure black;
  the run's screenshot shows the top bar ("Install Tilanux", the
  clock), the dock with its application icons, the coastline wallpaper
  and the installer's language wizard over the desktop.
- **identity**: the live system's own `/usr/lib/os-release`, read out
  of the ISO's own squashfs, answers `ID=tilanux`, `ID_LIKE=debian`,
  `VERSION_ID=0.1.0`, `VERSION_CODENAME=trixie`,
  `PRETTY_NAME="Tilanux 0.1.0"` (checked semantically, quoted or not).
- **shutdown**: the live user logged in on the serial console — the
  image's own live configuration: live-config's user-setup creates the
  account with Debian live's documented default password `live` and
  NOPASSWD sudo, both verified in the image's own squashfs — and ran
  `sudo systemctl poweroff`; the serial log carries the whole sequence:
  the stopping of the session's services, `Reached target
  poweroff.target`, and the kernel's `reboot: Power down`.

What it does NOT verify, and no page claims it does: application
functionality, input, Store behavior, the installer's completion on a
real disk, device drivers, physical hardware. Those remain the owner's
physical pass.

The path to green, stated plainly — three corrections, each made from
the previous run's own evidence, none by weakening a condition:

1. Run 46916165174 failed before systemd ran: `Unable to find a medium
   containing a live file system` — the command line was taken
   textually from grub.cfg, so live-build's `findiso=${iso_path}`
   reached the kernel with the GRUB variable unexpanded (GRUB expands
   it to an empty string on a real medium). The extraction now expands
   it exactly as GRUB does, and drops `quiet` — the second,
   explicitly observational change — so systemd's unit status reaches
   the serial evidence channel.
2. Run 46921273547 booted and rendered (4743 distinct colours) but the
   ACPI powerdown observed nothing: the power button is not this
   system's power-off path — the session takes logind's
   handle-power-key over (the button locks the screen on an installed
   system; the live medium declines the lock), so the press is held by
   design. Ctrl+Alt+Del (run 46923554346) was held the same way.
3. Run 46926548732 shut down through the one path a user of this
   system actually takes: the serial login and `systemctl poweroff`
   above — every step of it observed on the serial line.

## The in-place Titanium upgrade [unsupported, deliberately]

Not supported by this prerelease. The packages conflict with and
replace their titanium-* predecessors, which is correctness for a
fresh install; no upgrade path is promised, and none should be claimed
until a transition is actually tested.

## The session's closing status [2026-12-02]

Everything the release mandate asked for is done and evidenced above:

- **Official logo**: the owner-supplied master, committed unmodified
  (SHA-256 `c67db01b…d6200233`), derived reproducibly into every
  packaged and published consumer, verified by checksum at every layer
  and guarded against regression by a CI check.
- **Packages**: run 46897794033 — six rebuilt for the branding, 22
  reused, all seven jobs green; the published archive re-verified by
  signature, fingerprint, manifest and payload hashes; the no-change
  runs after it reused all 28 again.
- **Release**: **v0.1.0** published as a prerelease —
  `Tilanux-0.1.0-amd64.iso`, 1,619,443,712 bytes, SHA-256
  `65650cebd40bf13d5121f1f8c083de8954d8a24760e1125e2462f24f496460a7`,
  downloaded and checksum-verified from the release page, its live
  filesystem's identity and official branding verified both by the
  release workflow and independently from the downloaded image.
- **Smoke test**: run 46926548732 green — boot, rendered desktop,
  identity and a clean serial-console poweroff, all evidenced above.
- **Website and README**: the official wordmark in every header and
  the hero, the real download links and checksum, prerelease wording,
  the automated-boot-test/pending-physical-verification distinction,
  and the unchanged upstream attribution; no built-from-scratch claim,
  no Titanium-upgrade promise.
- **Signing key**: unchanged; the standing caveat stands — the private
  half exists only as the `APT_SIGNING_KEY` secret, and **the owner
  must maintain an independent, securely stored backup of it** or
  accept that losing the secret means rotating to a fresh key with a
  full archive republication. No revocation certificate exists yet.
- **Remaining, genuinely**: the physical verification — booting the
  image on real hardware, running the installer to a real disk, using
  the desktop and the Store, the driver and hardware matrix. The
  in-place Titanium-to-Tilanux upgrade remains unsupported and
  unclaimed.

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
