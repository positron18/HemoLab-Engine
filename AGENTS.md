# AGENTS.md — Development Guidelines for HemoLab-Engine

This document defines repository-specific engineering, physiological, and licensing rules for AI agents and contributors working in **HemoLab-Engine**.

---

## 1. Repository Scope & Separation

- **Engine Boundary (`HemoLab-Engine`):** Owns the Pulse-derived C++ physiology engine, native MNA circuit solver integration, serialization/checkpoint state, CMake package exports (`Pulse::Pulse`), and engine-level unit/integration tests (`src/cpp/hemolab/tests/`).
- **Consumer Boundary (`HemoLab`):** Experimental protocols, research memos, validation datasets, benchmark scripts, and application/UI consumers reside in the separate `HemoLab` repository, which consumes this engine as an installed CMake dependency (`HEMOLAB_ENGINE_PREFIX`).
- **Public Hygiene:** Keep unpublished experimental notes, private research discussions, patient/clinical data, credentials, and local machine paths strictly out of `HemoLab-Engine`.

---

## 2. Experimental Scope & Scientific Integrity

- **Experimental / Non-Clinical Status:** `HemoLab-Engine` is an experimental research and educational physiology engine derived from Kitware Pulse (`REL_4_4_1`). It is **not** clinically validated and **must not** be represented or used as a clinical decision-support or patient-prediction tool.
- **No Unverified Claims:** Never claim physiological validation or fabricate citations, equations, or upstream Pulse behaviors. Cite only inspected source files and reproducible tests.

---

## 3. Physiological & Numerical Requirements

Every physiological extension in `HemoLab-Engine` must satisfy these invariants:

1. **Mass, Volume, and Tracer Conservation:** Explicitly preserve fluid volume and substance/tracer mass (e.g., sodium, hemoglobin) across compartments and coupled devices. Do not silently create, clamp away, or destroy volume or mass.
2. **Dimensional Consistency:** Use Pulse's canonical internal units (`mmHg`, `mL`, `mL/s`, `s`, etc.) inside all computational models and solver hooks; defer unit display conversions to external adapters.
3. **Numerical Determinism & Rollback Safety:** Execution must be deterministic for fixed inputs, configurations, and timesteps. Nonlinear chamber/interdependence updates evaluated during tentative solver iterations must never permanently mutate committed state if a `CircuitTrial` or step is rejected.
4. **Physical Coupling Over Cosmetic Manipulation:** Never bypass physics or falsify waveforms to mimic clinical physiology.
5. **Four-Way Separation:** Preserve strict separation between physiological ground truth (this engine), physical device/MCS coupling, sensed signal/artifact simulation, and application/UI layers.

---

## 4. Modularity & Upstream Compatibility

- Keep HemoLab-specific C++ modules isolated under `src/cpp/hemolab/` (for example `src/cpp/hemolab/cardiac_mechanics/`) and exposed via `include/pulse/hemolab/...`.
- Keep changes to upstream Pulse files (`src/cpp/engine/`, `src/cpp/cdm/`, top-level CMake) minimal, explicitly guarded, and documented.
- When HemoLab hooks are unattached, stock Pulse `4.4.1` behavior and numerical outputs **must** remain unchanged (`0.0` regression).

---

## 5. Build, Regression Testing & Consumer Coordination

Before finalizing any change in `HemoLab-Engine`:

1. **Build:** Build cleanly following [`BUILD_HEMOLAB_ENGINE.md`](BUILD_HEMOLAB_ENGINE.md) (`cmake --build build/release`).
2. **Engine Tests:** Run and pass the HemoLab engine test suite:
   ```bash
   ctest --test-dir build/release/Innerbuild -R "^hemolab_" --output-on-failure
   ```
   and confirm affected stock Pulse tests (`PulseTests`) pass when upstream files are touched.
3. **Downstream Coordination:** When modifying public headers, CMake targets, checkpoint formats, or constitutive physics, rebuild and re-verify downstream consumers in `HemoLab` against the updated engine install prefix before concluding work.

---

## 6. Licensing, Provenance & Commit Hygiene

- Preserve the upstream Apache License 2.0 ([`LICENSE`](LICENSE)), [`NOTICE`](NOTICE) (including all third-party attributions), [`UPSTREAM_PULSE_README.md`](UPSTREAM_PULSE_README.md), and full upstream Git history (`upstream` remote tracking `REL_4_4_1`).
- Record new engine modules or modified upstream hook locations in [`HEMOLAB_PROVENANCE.md`](HEMOLAB_PROVENANCE.md).
- Keep the repository-local Git author/committer identity configured (use a GitHub noreply email, never personal emails) and never commit build artifacts, credentials, or local machine paths.

---

## Phase-completion Git policy (Confirmed)

- Develop engine changes on dedicated local feature branches and make incremental, scoped commits.
- Keep physiology implementation and engine-level tests in HemoLab-Engine. Keep experimental protocols, results and private research documentation in HemoLab.
- After completing the phase and passing all required tests, verify the GitHub destinations and visibility. HemoLab-Engine is public and HemoLab is private. Inspect the public changes for private materials, credentials and sensitive information.
- Merge and publish the completed HemoLab-Engine phase to main first, then commit and push the private HemoLab phase. Verify both remote heads. Routine publication after successful completion is authorized without a separate approval.
- Keep incomplete phases and phases with unresolved critical test failures local. Never force-push or rewrite published history.
- Record the full tested engine revision and its relationship to the published main revision, even when they differ.
