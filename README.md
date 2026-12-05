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

## 2. Implemented Physiological Extensions (Phases 2A–2D / Consolidated in Phase 2E)

All HemoLab extensions reside in modular source files under [`src/cpp/hemolab/`](src/cpp/hemolab/) with minimal dispatch hooks inside [`CardiovascularModel.cpp`](src/cpp/engine/common/system/physiology/CardiovascularModel.cpp):

| Module | Location | Implemented Physics & Capabilities |
| --- | --- | --- |
| **Time-Varying Elastance Ventricles** | [`Ventricle.{h,cpp}`](src/cpp/hemolab/cardiac_mechanics/Ventricle.h) | Shifted-exponential / matched-linear end-diastolic pressure–volume relationship (EDPVR) and symmetric/asymmetric systolic activation waveforms with analytic derivatives. |
| **Isolated Verification Loop** | [`HydraulicLoop.{h,cpp}`](src/cpp/hemolab/cardiac_mechanics/HydraulicLoop.h) | Open pressure-driven and closed systemic hydraulic circuit harness for unit constitutive and hydraulic work verification. |
| **Biventricular Interdependence** | [`BiventricularInterdependence.{h,cpp}`](src/cpp/hemolab/cardiac_mechanics/BiventricularInterdependence.h) | Implements the lumped-parameter ventricular-interaction formulation of Smith et al. (2004): cavity volume partition ($V_{lvf}=V_{lv}-V_{spt}$, $V_{rvf}=V_{rv}+V_{spt}$), 1D safeguarded Newton–bisection transseptal equilibrium with smooth $C^1$ leftward bowing symmetry, shared nonlinear pericardial constraint ($P_{pcd}=P_{0,pcd}[e^{\lambda_{pcd}(V_{pcd}-V_{0,pcd})}-1]$ including effusion fluid volume $V_{\text{eff}}$), and exact symmetric positive-definite $2\times 2$ Jacobian. |
| **Whole-Body Pulse Attachment** | [`PulseBiventricular.{h,cpp}`](src/cpp/hemolab/cardiac_mechanics/PulseBiventricular.h) | Realizes the exact coupled $2\times 2$ Jacobian inside Pulse's MNA circuit calculator via a 3-capacitor Y-network (`HemoLabSharedCouplingNode`, `HemoLabLVStorage`, `HemoLabRVStorage`, `HemoLabSharedStorage`) without modifying `SECircuitCalculator`; enforces `CircuitTrial` rollback safety, `LeftHeart1`/`RightHeart1` continuity and aggregate circuit-storage checks, explicit external/transmural pressure separation, and versioned checkpoint save/restore (`HemoLab-Biv-v2-Pulse-6c0843d9`). |
| **Substance Inventory Ledger** | [`PulseInventory.{h,cpp}`](src/cpp/hemolab/cardiac_mechanics/PulseInventory.h) | Tracks whole-body intravascular sodium and hemoglobin tracer conservation across accepted transport steps. |
| **Cardiovascular Dispatch Hooks** | [`CardiovascularModel.cpp`](src/cpp/engine/common/system/physiology/CardiovascularModel.cpp) | Delegates active LV/RV elastance and effusion pressure handling to `PulseBiventricular` when attached (`owns_lv`, `owns_rv`, `owns_pericardium`), suppressing native `0.4 * P_pericardium` double-counting while keeping native `GroundToPericardium1` fluid inflow intact. |

Selectable runtime modes via `PulseBiventricular`: unattached **Stock Pulse**, **`LVOnly`**, **`Biventricular`** with **`CouplingMode::{Uncoupled, SeptumOnly, PericardiumOnly, SeptumAndPericardium}`**.

---

## 3. Current Limitations & Development Roadmap

### Known Limitations (`Confirmed`)
- **Provisional, uncalibrated baseline parameters:** Smith et al. (2004) septal/pericardial parameters layered onto provisional HemoLab LV/RV free-wall parameters yield an elevated resting end-diastolic pericardial pressure (`~1.6 mmHg`) and slightly lower baseline cardiac output (`~4.89 L/min` vs. `~5.10 L/min` uncoupled) prior to formal multi-chamber calibration.
- **Unmodeled structures:** Atrial chambers and atrial kick, pleural-respiratory intrathoracic pressure coupling, coronary microvascular compression, and mechanical circulatory support (MCS) devices are not yet implemented.
- **Pericardial sub-unstressed behavior:** Follows raw Smith et al. (2004) Eq. (2.2), producing modest negative pericardial pressure (`~-0.4 mmHg`) during mid-systole when $V_{pcd} < V_{0,pcd} = 200\text{ mL}$.
- **Interface boundary:** Currently exposed strictly through Pulse's native C++ library targets (`Pulse::Pulse`).

### Roadmap (Planned Milestones)
1. **Atrial Mechanics & Venous Return Coupling:** Active/passive left and right atrial chambers coupled to ventricular filling and preload dynamics.
2. **Cardiopulmonary & Pleural Coupling:** Dynamic intrathoracic/pleural pressure transmission from Pulse respiratory mechanics to cardiac external reference nodes (`LeftHeart3`/`RightHeart3`) and PEEP physiology.
3. **Mechanical Circulatory Support & Pacing:** Physical boundary-coupled devices (IABP, Impella, VA-ECMO, VV-ECMO, combined support, temporary pacing) preserving strict state/device/measurement/UI separation.
4. **Decoupled Telemetry & Calibration:** Versioned headless runtime contracts and systematic quantitative validation/calibration against physiological benchmarks.

---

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
