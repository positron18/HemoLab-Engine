# HemoLab-Engine

**HemoLab-Engine** is the computational physiology engine repository of the **HemoLab** project — an open-source, science-first cardiovascular and critical care simulation core derived from the [Kitware Pulse Physiology Engine](https://gitlab.kitware.com/physiology/engine) (`REL_4_4_1`, commit `6c0843d9d189fcb8ed5e0f1a997e01f5c69abc5d`).

> [!WARNING]
> **Experimental Research & Educational Software — Not for Clinical Use**
>
> `HemoLab-Engine` is experimental software intended exclusively for **computational physiology research, biomedical engineering, and healthcare professional simulation/education**. It is **not** a medical device, is **not** clinically validated for patient-specific prediction, and must **never** be used for diagnosis, treatment planning, or clinical decision-making.

---

## 1. Relationship to Kitware Pulse

- **Upstream Base:** Forked from Kitware Pulse `4.4.1` (`REL_4_4_1`, `6c0843d9d189fcb8ed5e0f1a997e01f5c69abc5d`), preserving the complete upstream Git history (`4,136` commits) on remote `upstream`.
- **Two-Repository Separation:**
  - **`HemoLab-Engine`** (this repository): Physiological chamber/interdependence models, Pulse dispatch hooks, native MNA circuit solver integration, serialization, CMake library packaging (`Pulse::Pulse`), and engine-level CTests.
  - **`HemoLab`** (companion experiment & application repository): Whole-body verification suites, literature memos, experimental reproduction scripts, validation datasets, and future decoupled monitoring/UI applications.
- **Preserved Upstream Documentation:** The original Pulse top-level readme is preserved verbatim at [`UPSTREAM_PULSE_README.md`](UPSTREAM_PULSE_README.md).
- **Drop-In Native Interfaces:** Existing Pulse C++ APIs (`PhysiologyEngine`, `SEFluidCircuit`, `SEAction`, JSON serialization) remain intact. When HemoLab cardiac attachments are not enabled, unmodified stock Pulse behavior is preserved identically (`0.0` numerical difference across `5 ms` and `20 ms` regression baselines).

---

## 2. Implemented Physiological Extensions

All HemoLab extensions reside in modular source files under [`src/cpp/hemolab/`](src/cpp/hemolab/) with minimal dispatch hooks inside [`CardiovascularModel.cpp`](src/cpp/engine/common/system/physiology/CardiovascularModel.cpp):

| Module | Location | Implemented Physics & Capabilities |
| --- | --- | --- |
| **Time-Varying Elastance Ventricles** | [`Ventricle.{h,cpp}`](src/cpp/hemolab/cardiac_mechanics/Ventricle.h) | Shifted-exponential / matched-linear end-diastolic pressure–volume relationship (EDPVR) and symmetric/asymmetric systolic activation waveforms with analytic derivatives. |
| **Isolated Verification Loop** | [`HydraulicLoop.{h,cpp}`](src/cpp/hemolab/cardiac_mechanics/HydraulicLoop.h) | Open pressure-driven and closed systemic hydraulic circuit harness for unit constitutive and hydraulic work verification. |
| **Biventricular Interdependence** | [`BiventricularInterdependence.{h,cpp}`](src/cpp/hemolab/cardiac_mechanics/BiventricularInterdependence.h) | Implements the lumped-parameter ventricular-interaction formulation of Smith et al. (2004): cavity volume partition ($V_{lvf}=V_{lv}-V_{spt}$, $V_{rvf}=V_{rv}+V_{spt}$), 1D safeguarded Newton–bisection transseptal equilibrium with smooth $C^1$ leftward bowing symmetry, shared nonlinear pericardial constraint ($P_{pcd}=P_{0,pcd}[e^{\lambda_{pcd}(V_{pcd}-V_{0,pcd})}-1]$ including effusion fluid volume $V_{\text{eff}}$), and exact symmetric positive-definite $2\times 2$ Jacobian. |
| **Whole-Body Pulse Attachment** | [`PulseBiventricular.{h,cpp}`](src/cpp/hemolab/cardiac_mechanics/PulseBiventricular.h) | Realizes the exact coupled $2\times 2$ Jacobian inside Pulse's MNA circuit calculator via a 3-capacitor Y-network (`HemoLabSharedCouplingNode`, `HemoLabLVStorage`, `HemoLabRVStorage`, `HemoLabSharedStorage`) without modifying `SECircuitCalculator`; enforces `CircuitTrial` rollback safety, `LeftHeart1`/`RightHeart1` continuity and aggregate circuit-storage checks, explicit external/transmural pressure separation, and versioned checkpoint save/restore (`HemoLab-Biv-v2-Pulse-6c0843d9`). |
| **Substance Inventory Ledger** | [`PulseInventory.{h,cpp}`](src/cpp/hemolab/cardiac_mechanics/PulseInventory.h) | Tracks whole-body intravascular sodium and hemoglobin tracer conservation across accepted transport steps. |
| **Cardiovascular Dispatch Hooks** | [`CardiovascularModel.cpp`](src/cpp/engine/common/system/physiology/CardiovascularModel.cpp) | Delegates active LV/RV elastance and effusion pressure handling to `PulseBiventricular` when attached (`owns_lv`, `owns_rv`, `owns_pericardium`), suppressing native `0.4 * P_pericardium` double-counting while keeping native `GroundToPericardium1` fluid inflow intact. |

### Phase 3A four-chamber mechanics

**Confirmed.** The active left and right atria have independently configurable passive stiffness, contractility and atrioventricular timing. They use distinct hydraulic storage, finite AV valve resistance and a shared four-chamber pericardial constraint. The ventricular septum and native Pulse circuit solver, transport and systemic regulation remain in use. Each side retains one native mixed-blood compartment.

Select FourChamber with SeptumAndPericardium through PulseBiventricular. Stock Pulse, LVOnly and the four biventricular configurations remain selectable.

### Phase 3B cardiopulmonary mechanics

Select `Cardiopulmonary` with `SeptumAndPericardium` on a stabilized standard
bilateral patient. Native pleural and alveolar pressures load cardiac and
vascular storage. The existing transport topology retains its liquid
inventories. The native solver iterates the four cardiac walls and six
collapsible pulmonary storage sites in the same circulation.
[Cardiopulmonary equations and ownership](docs/HEMOLAB_CARDIOPULMONARY.md)

### Phase 3C arterial and valve mechanics

**Confirmed.** `AdvancedVascular` adds pressure-dependent arterial walls,
native blood inertance, a systemic arterial ladder, a pulmonary trunk and a
peripheral arterial site. All four valves have finite losses. Optional
pressure-driven opening kinetics permit transient reverse closure flow.
The arterial mode participates in native circulation and transport, with
four-chamber, septal, pericardial and cardiopulmonary coupling active.
[Equations, topology and ownership](docs/HEMOLAB_ARTERIAL_MECHANICS.md)

### Phase 3D coronary perfusion and myocardial energetics

**Confirmed.** `Coronary` adds compressed LV and RV coronary beds supplied
from the proximal aortic root. Pressure autoregulation and metabolic reserve
can be enabled with a native myocardial oxygen sink driven by accepted
pressure–volume mechanics. Optional reversible deficit feedback scales
ventricular inotropy. Both coronary beds retain one native mixed myocardial
vascular and tissue exchange system.
[Equations, topology and ownership](docs/HEMOLAB_CORONARY.md)

### Verification

At tested engine revision 11e1f9603049549e0c5af8b30a932aeebfcb84e3, all eight engine CTests passed. Stock and all five preceding cardiac modes reproduced archived 5 ms signals exactly over 24 seconds. Thirty research runs covered baseline circulation, loss of atrial contraction, AV timing, stiffness and native perturbations. Maximum chamber continuity residual was $3.27\times10^{-13}$ mL. Rejected-trial rollback and checkpoint continuation were verified. The 5 ms run exceeded real time on the test Mac. The 2 and 1 ms runs completed below real time. [Engine build and tests](BUILD_HEMOLAB_ENGINE.md)

**Phase 3B verification.** The tested engine revision
`3c091f1287c74b32e8a8d0f8b4ddff274f6ae90d` passed 11 engine CTests, including
an active ventilator restart, pressure-reference invariance, rejected-trial
rollback and native caval hemorrhage. All seven legacy operating modes
reproduced their prior 24-second traces exactly. In a stabilized standard
bilateral patient, quiet breathing and controlled ventilation completed at
5, 2 and 1 ms. The 5 ms quiet run exceeded real time on the test host.
[Build and tests](BUILD_HEMOLAB_ENGINE.md)

**Phase 3C verification.** The tested engine revision
`15f6b7bd5276a66cabc29ba110158be235878a24` passed 15 engine CTests,
including analytical RLC, native pressure-reference shifts, both valve
configurations, checkpoint continuation and rejected-trial rollback. Eight
prior modes reproduced their archived traces byte for byte. The advanced
modes ran at 5, 2 and 1 ms in the standard bilateral fixture. The new
arterial root showed a dip and rebound after closure in both valve modes.
The magnitude of this feature depends on the network and timestep.


**Phase 3D verification.** The tested engine revision
`6ac037b887bc7aff57d844a04ee585a14b6b9a53` passed 17 HemoLab CTests,
including two-territory native continuity, analytical pressure sweep,
gauge invariance, biochemical accounting, reversible deficit, checkpoint
continuation and rejected-trial protection. Ten preceding configurations
reproduced their archived regression traces byte for byte. Active metabolic
feedback continued from a checkpoint to floating-point precision.

---

## 3. Current Limitations & Development Roadmap

### Known limitations (Confirmed)

- The four-chamber model starts from stabilized stock states and conservatively reallocates existing cardiac volume. Fresh patient stabilization with active four-chamber mechanics remains open.
- Atrial stiffness, AV resistance, waveform amplitude and the four-chamber pericardial reference use provisional engineering parameters. Empirical calibration remains open.
- Each same-side atrium and ventricle shares one mixed solute compartment. The default AV path uses finite resistance and ideal closure. The advanced mode also offers kinetic valve closure.
- The bilateral cardiopulmonary attachment uses one vascular network per lung
  and a provisional collapsible-vessel law. Regional gravity, empirical
  calibration, coronary compression, pacing and mechanical circulatory
  support remain outside the implementation.
- The arterial network and valve parameters require empirical calibration.
  The lumped topology supports local pressure and flow differences. It has
  no verified anatomical regional or pulse-wave-velocity accuracy. Fine
  valve transients are sensitive to timestep and initialization.
- Coronary hydraulic territories share myocardial solute and tissue oxygen
  storage. Resting venous saturation and phasic coronary flow require
  empirical comparison. The reversible deficit law is exploratory.
- Pulse's C++ library target is the current supported integration interface.

### Planned work

Future milestones include physical support devices and pacing, headless telemetry and quantitative calibration.


## 4. Build & Test Instructions

Full platform instructions are documented in [`BUILD_HEMOLAB_ENGINE.md`](BUILD_HEMOLAB_ENGINE.md).

```bash
# Quick release build (macOS/Linux; omit -DCMAKE_OSX_SYSROOT on Linux)
cmake -S . -B build/release -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_SYSROOT="$(xcrun --sdk macosx --show-sdk-path)" \
  -DPulse_JAVA_API=OFF \
  -DPulse_PYTHON_API=OFF \
  -DPulse_GEN_DATA=OFF \
  -DPulse_DOWNLOAD_BASELINES=OFF \
  -DHemoLab_BUILD_TESTS=ON

cmake --build build/release

# Run HemoLab unit tests (adds integration tests automatically when HemoLab_TEST_CHECKPOINT is set)
ctest --test-dir build/release/Innerbuild -R "^hemolab_" --output-on-failure
```

To consume the installed engine from downstream CMake projects:
```cmake
find_package(Pulse 4.4.1 EXACT CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE Pulse::Pulse)
```

---

## 5. Provenance, Licensing & Contributing

- **License:** Distributed under the **Apache License, Version 2.0** ([`LICENSE`](LICENSE)).
- **Attribution & Modifications:** Original copyrights of Kitware, Inc. & Contributors, Applied Research Associates, Inc. (BioGears 6.1.1), and third-party dependencies (Eigen3, Google Protocol Buffers, Abseil, pybind11) are preserved in [`NOTICE`](NOTICE), along with HemoLab derivative notices and a complete modification ledger in [`HEMOLAB_PROVENANCE.md`](HEMOLAB_PROVENANCE.md).
- **Contributing:** See [`CONTRIBUTING.md`](CONTRIBUTING.md).
