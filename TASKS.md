<!-- Copyright (c) 2026 Asaad Khan. All rights reserved. See LICENSE and NOTICE. -->
# Tilanux lifecycle execution register

Architecture section numbers refer to the approved root specification.
Follow prompt §§8–12 and 67. Each phase requires its predecessor's exit
evidence and separate owner authorization. Only Phase 1 is authorized.

States apply to each task under a heading unless overridden. **N** not started,
**I** in progress, **B** blocked, **V** implemented awaiting verification,
**C** verified and complete, **E** external verification outstanding.

## Phase 1 — Baseline and engineering inventory · G-baseline · I

- 1.1 Freeze revision, preserve work and establish development controls (§§1–4, 7, 51–52).
- 1.2 Reconcile version and consumer graph, mutation, trust and state inventory (§§3–4, 15, 22, 37, 41–46).
- 1.3 Verify historical CI, exact image and reproducible legacy install fixture (§§42, 47–51).
- 1.4 Record G0 prerequisites, review evidence against the gate and stop (§§10–12, 51, 57).

## Phase 2 — Binding architecture validation · G0 · N

- 2.1 Prove actual trixie dependencies, signed selection, runtime integrity and threat model (§§5–12).
- 2.2 Demonstrate offline, delta, shared state, independent recovery and interruption matrix in CI, measure capacity and record decision (G0-1–3).

## Phase 3 — Kernel and system construction · G1 · N

- 3.1 Pin and build maintained kernel, ABI, patches and corresponding source (§18, K-1–2).
- 3.2 Verify distinct roots and isolated SDK, authenticated closure, release identity and provenance (§§23–26, 47, P-1–2).

## Phase 4 — Deployment and UEFI boot infrastructure · G2 · N

- 4.1 Implement one verified deployment contract and per-owner persistent state (§§13–17).
- 4.2 Boot two complete signed releases, test selection, splash, health, interruption and fallback (§§19–22, B-3–7).

## Phase 5 — Recovery and installer · G3 · N

- 5.1 Verify all three independent recovery paths and restricted native interface (§§27–29, B-1–2, R-1–5).
- 5.2 Replace executor, verify guarded installation, complete payload and preserving reinstall (§§30–34, I-1–7).

## Phase 6 — Setup Assistant and system integration · G4 · N

- 6.1 Verify durable setup, authenticated transition and interruption handling (§§35–36, S-1–2).
- 6.2 Verify protected applications, session and SDK under new ownership (§§45–46, A-2).

## Phase 7 — System updates and third-party software · G5 · N

- 7.1 Verify system authority, native clients, cumulative transfers, restart, rollback and recovery refresh (§§37–40, U-1–10).
- 7.2 Verify separate application ownership and remove host mutation (§41, A-1).

## Phase 8 — Migration, security and compatibility · G6 · N

- 8.1 Prove migration or safe refusal with tested restoration (§§42–44, M-1–2).
- 8.2 Close trust, storage, compatibility, data and failure matrices (§§12–16, 34, 48–50).

## Phase 9 — Final closure and delivery · G7 · N

- 9.1 Audit removal and documentation (§§22, 45–47, 53, 55).
- 9.2 Verify exact final artifacts and all gates, report hardware separately (§§26, 48–54, P-1–3, H-1–2).
