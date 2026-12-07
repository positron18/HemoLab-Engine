# HemoLab-Engine Upstream Provenance & Modification Log

## Upstream Origin

- **Upstream Repository:** `https://gitlab.kitware.com/physiology/engine.git` (configured as Git remote `upstream`)
- **Pinned Upstream Base Tag:** `REL_4_4_1`
- **Pinned Upstream Commit:** `6c0843d9d189fcb8ed5e0f1a997e01f5c69abc5d`
- **History Preservation:** Full upstream Git commit history (`4136` commits through `REL_4_4_1`) is preserved directly in `HemoLab-Engine`.
- **License & Notices:** Upstream Apache License 2.0 (`LICENSE`) and third-party dependency attributions (`NOTICE`, including BioGears 6.1.1, Eigen3, Google Protocol Buffers, Abseil, and pybind11) are preserved unmodified with HemoLab derivative notices appended to `NOTICE`.

## Summary of HemoLab Additions and Modifications (Phases 2A–2E)

| Component | Path in `HemoLab-Engine` | Purpose |
| --- | --- | --- |
| Ventricular free-wall elastance law | `src/cpp/hemolab/cardiac_mechanics/Ventricle.{h,cpp}` | Shifted-exponential/matched-linear EDPVR and symmetric/asymmetric systolic activation |
| Single-ventricle closed/open hydraulic loop | `src/cpp/hemolab/cardiac_mechanics/HydraulicLoop.{h,cpp}` | Isolated constitutive verification loop (Phase 2A) |
| Whole-body tracer mass accumulator | `src/cpp/hemolab/cardiac_mechanics/PulseInventory.{h,cpp}` | Sodium and hemoglobin mass ledger across vascular leaves |
| Ventricular interdependence law | `src/cpp/hemolab/cardiac_mechanics/BiventricularInterdependence.{h,cpp}` | Smith et al. (2004) septum equilibrium + $C^1$ leftward symmetry + nonlinear shared pericardium + exact SPD $2 \times 2$ Jacobian |
| Whole-body Pulse cardiac attachment | `src/cpp/hemolab/cardiac_mechanics/PulseBiventricular.{h,cpp}` | Exact 3-capacitor Y-network MNA stamping, `CircuitTrial` rollback protection, `HemoLab-Biv-v2-Pulse-6c0843d9` checkpoint save/restore |
| Cardiovascular system dispatch hooks | `src/cpp/engine/common/system/physiology/CardiovascularModel.cpp` | Dispatches to `PulseBiventricular` when attached (`owns_lv`, `owns_rv`, `owns_pericardium`) while keeping unattached stock behavior identical (`0.0` diff) |
| Engine CMake & test integration | `CMakeLists.txt`, `cmake/external/CMakeLists.txt`, `src/cpp/CMakeLists.txt`, `src/cpp/hemolab/files.cmake`, `src/cpp/howto/CMakeLists.txt`, `src/cpp/hemolab/tests/` | Builds HemoLab modules directly into `libPulse`, exports headers under `include/pulse/hemolab/cardiac_mechanics/`, and registers engine CTests |
| Public repository documentation & notices | `README.md`, `AGENTS.md`, `UPSTREAM_PULSE_README.md` (moved from `ReadMe.md`), `CONTRIBUTING.md`, `BUILD_HEMOLAB_ENGINE.md`, `HEMOLAB_PROVENANCE.md`, `NOTICE` | Documents HemoLab-Engine physiology/limitations/build steps, engine agent guidelines, preserves upstream Pulse README and Apache 2.0/third-party notices verbatim, and states experimental non-clinical scope |

## Phase 3A

- `src/cpp/hemolab/cardiac_mechanics/PulseBiventricular.*` adds optional four-chamber storage and a nested native capacitor network. The original modes keep their native topology and checkpoint format.
- `src/cpp/engine/common/system/physiology/CardiovascularModel.cpp` passes the existing arrest state into the four-chamber activation dispatch.
- The atria retain the native same-side mixed-blood compartments. Hydraulic atrial and ventricular volume are distinct. Atrial and ventricular solute concentrations on each side share one native transported state.

## Phase 3B cardiopulmonary coupling

- HemoLab-owned topology, vascular pressure/volume laws and mechanical sampling are in
  `src/cpp/hemolab/cardiac_mechanics/CardiopulmonaryMechanics.{h,cpp}`. Mode selection,
  checkpoint dispatch and transactional trial integration are in `PulseBiventricular.{h,cpp}`.
- In `engine/common/system/physiology/CardiovascularModel.cpp`, the attached mode owns
  pleural vascular coupling and retires the native pleural-venous damping update.
  Native control pointers for the displaced storage and caval paths remain valid during
  native setup and restore. Their control coefficients are committed during postprocessing.
- `engine/common/system/physiology/RespiratoryModel.cpp` uses the native disease-related
  capillary resistance history in this mode. This prevents mechanical resistance from
  entering the native damper feedback and leaves native respiratory equations and advection intact.
- Engine-level law, checkpoint, pressure gauge and rollback checks are in
  `src/cpp/hemolab/tests/phase3b_cardiopulmonary_mechanics.cpp`.

- The version 4 checkpoint path in `engine/io/protobuf/PBState.cpp` and
  `PBEquipment.{h,cpp}` preserves native ventilator runtime and distinguishes
  stored active modes from explicitly pending configurations.

## Phase 3C arterial and valve mechanics

- `src/cpp/hemolab/cardiac_mechanics/ArterialMechanics.{h,cpp}` defines the
  optional arterial ladder, trunk and peripheral storage, affine vascular
  charge, native inertors and passive valve opening kinetics.
- `PulseBiventricular.{h,cpp}` attaches the guarded mode, adds its walls to
  the native trial solve and identifies its version 5 checkpoints.
  `CardiopulmonaryMechanics.{h,cpp}` partitions pulmonary compliance and
  routes the existing lung modifiers to the active pulmonary paths.
- `src/cpp/engine/common/system/physiology/CardiovascularModel.cpp` preserves
  the native regulation and hemorrhage plumbing for the remapped leg flow.
- `src/cpp/hemolab/tests/phase3c_arterial_mechanics.cpp` checks the native RLC
  response, both valve modes, pressure references, checkpoint continuation
  and rejected-trial rollback.
- [Equations, parameters and ownership](docs/HEMOLAB_ARTERIAL_MECHANICS.md)


## Phase 3D coronary hemodynamics and energetics

- `src/cpp/hemolab/cardiac_mechanics/CoronaryMechanics.{h,cpp}` owns the native
  two-territory attachment, pressure-source and resistance stamping, beat
  energetics, interpreted oxygen delivery, metabolic tone and deficit state.
- `PulseBiventricular.{h,cpp}` integrates the guarded mode with Phase 3C,
  dispatches the oxygen sink command and serializes version 6 state.
- `src/cpp/engine/common/system/physiology/CardiovascularModel.cpp` retains
  native control identities for displaced myocardial paths. `TissueModel.cpp`
  replaces only the myocardial oxygen and aerobic CO₂ terms when the new
  mode owns oxygen demand. Native intracellular mass exchange and systemic
  blood advection remain active.
- `src/cpp/hemolab/tests/phase3d_coronary.cpp` exercises the pressure-controlled
  native circuit, both venous beds, metabolic accounting, reversible feedback,
  checkpoint continuation, gauge invariance and rejected trials.
- [Equations, parameters and ownership](docs/HEMOLAB_CORONARY.md)

## Sparse circuit solver workspace

Phase 4C retains SparseLU symbolic analysis in `src/cpp/cdm/circuit/SECircuitCalculator.cpp`. The reuse key is the exact compressed structural indices and matrix dimensions. Numeric factorization, solved values, fallback handling, circuit assembly, checkpoint state and accepted-step semantics use the established native path. Cold-solve and topology-change verification is in `src/cpp/hemolab/tests/phase4c_sparse_pattern.cpp`.
