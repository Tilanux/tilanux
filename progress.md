# Tilanux development record

The authoritative state of the Tilanux implementation: what exists, what
works, what is blocked and what is outstanding. The Git history, the CI
runs and the published artifacts are the primary record; this file is
the index. A fresh session should be able to resume from here alone.

Session: the Tilanux migration (2026-12-02) — the complete engineering
migration of the released TitaniumOS implementation (current release
0.2.1) into one canonical monorepo under a new identity, per the
migration mandate this session executes.

## Phase 0 — the App Store crash (TitaniumOS, corrected first)

The real 0.2.1 desktop still aborted `/usr/bin/titanium-store` at launch:
`SIGSEGV (signal 11)` on a Titanium Toolkit ThreadPool worker, the two
repeated executable offsets `0x8d58a` and `0x8f39d`. Both symbolized
against the exact shipped binary (titanium-store
`0.1.1~git20261201211134.e2d155f-1+t40f42696`, BuildID
`62f1d864…`, stripped, disassembled — not against a rebuild):

- `+0x8d58a` is the return address of `call strlen@plt` whose argument
  was loaded from the second member of a `std::pair<const char*, const
  char*>` — the replacement column of the description markup table in
  `descriptionText`;
- `+0x8f39d` is the return address immediately after the inlined
  `descriptionText` call in `readComponents`' component loop on the
  worker thread.

The table's empty values were brace-initialized null `const char*`
values (`{"<em>", {}}`), so the first catalog description carrying
`<em>` or `<code>` — which a stock Debian desktop's AppStream catalog
has — died inside `strlen(nullptr)` under `std::string::replace`. The
original function, verbatim from `e2d155f`, reproduces the exact SEGV
under AddressSanitizer ("SEGV on unknown address 0x0" in `strlen` from
`replace`); the corrected conversion passes.

Corrected in `TitaniumOS/store` at `bad64ba` (published as the store's
0.1.2): the conversion extracted into its own tested unit
(`descriptiontext`), the empty replacements made empty strings, the
reader audited for every null the metadata can answer (component
identifiers, screenshot image URLs, categories, keywords — skipped, not
assigned; the pool's component box released), the trailing-space
collapse corrected to match its own contract, seven new description
regression tests, a window close-and-reopen test, all green under
ASan/UBSan and TSan locally and in the store's CI. Published through
the existing signed Titanium archive (see below); **no ISO was rebuilt
for the correction, per the mandate** — installed 0.2.0/0.2.1 systems
receive it as a normal APT update.

Not verified, stated plainly: the corrected application has still not
run on the affected real machine — this sandbox has no populated
AppStream catalog, no PackageKit and no display to run the graphical
store against. The physical launch check (apt upgrade on the affected
installation, then open the store) remains the owner's.

## Phase 1 — the monorepo (this repository)

Imported the complete maintained source of the 28-project distribution
from its TitaniumOS repositories' HEADs as plain trees (`git archive`,
modes and symbolic links preserved — 1,424 icon-theme links among them),
no Git history imported, per the mandate. The exact revisions are
recorded in `docs/PROVENANCE.md`. `titanium-webkit` is deliberately not
imported: the distribution does not build or ship it (audited during
0.2.0), and its repository remains a historical reference; the decision
and its audit live in the TitaniumOS record.

The ignored-source question was investigated rather than assumed: no
tracked file of any component repository is ignored by its own rules
(audited with `git ls-files | git check-ignore --stdin` across every
repository — zero findings); the nested `.gitignore` files are the
upstream Qt/CMake build-output boilerplate. The workspace-level
exclusion that once hid sources was the outer sandbox's `/workspace/`
rule, by design, and does not exist here. This repository's root
`.gitignore` ignores only build outputs, caches, package/ISO artifacts,
the reproducibly fetched external worktrees and secrets — never source
patterns.

Initial history: one root commit representing the complete snapshot,
authored as `developerasaad <developer.asaad@gmail.com>` per the
mandate.

## Phases 2–8 — outstanding

- Phase 2: adapt the packaging toolchain to the monorepo —
  per-component fingerprints from tracked source-directory contents
  (not the repository commit), dependency-aware reuse proven for the
  documented cases A–E.
- Phase 3: copyright, licensing and provenance (LICENSES/, the
  UPSTREAM/COPYRIGHT/LICENSING documents, debian/copyright accuracy).
- Phase 4: the system-wide Tilanux identity migration (os-release
  diversion safety, D-Bus/Wayland/CMake/package names, transitional
  relationships).
- Phase 5: the official Tilanux wordmark — **the supplied
  `Tilanux_Logo.webp` asset is not present in this sandbox**; branding
  integration waits for the actual asset and nothing may substitute a
  generated approximation.
- Phase 6: the signed Tilanux APT archive, keyring, publication and
  clean-install validation; website hosting.
- Phase 7: the first Tilanux ISO from published packages, VM smoke
  tests, the prerelease.
- Phase 8: documentation, website migration, this record's completion.

## Infrastructure notes

- The Tilanux organization's PAT is supplied in-conversation and used
  through a temporary credential helper only; no credentials exist in
  any repository or the workspace snapshot.
- `repo.tar` (the outer sandbox snapshot) is refreshed at session
  boundaries; this repository's canonical persistence is its Tilanux
  remote.
