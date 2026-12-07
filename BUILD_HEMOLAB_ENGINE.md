# Building HemoLab-Engine

`HemoLab-Engine` is a self-contained superbuild based on Kitware Pulse 4.4.1 (`REL_4_4_1`, commit `6c0843d9d189fcb8ed5e0f1a997e01f5c69abc5d`) incorporating all HemoLab cardiac mechanics and ventricular interdependence extensions directly inside `libPulse`.

## Prerequisites (macOS / Linux)

- C++20 compiler (AppleClang with macOS SDK, GCC, or Clang)
- CMake `>= 3.31`, Ninja, Git, Python 3

## Configure & Build

From the root of `<path-to-HemoLab-Engine>`:

```bash
export DEVELOPER_DIR="${DEVELOPER_DIR:-/Applications/Xcode.app/Contents/Developer}" # macOS only

cmake -S . -B build/release -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_SYSROOT="$(xcrun --sdk macosx --show-sdk-path)" \
  -DPulse_JAVA_API=OFF \
  -DPulse_PYTHON_API=OFF \
  -DPulse_GEN_DATA=OFF \
  -DPulse_DOWNLOAD_BASELINES=OFF \
  -DHemoLab_BUILD_TESTS=ON

cmake --build build/release
```

*(On Linux, omit `DEVELOPER_DIR` and `-DCMAKE_OSX_SYSROOT`.)*

To also register the checkpoint-backed integration tests alongside the unit tests, pass optional stabilized state/runtime paths at configure time:

```bash
  -DHemoLab_TEST_CHECKPOINT=<path-to-stabilized-state.json> \
  -DHemoLab_TEST_WORKDIR=<path-to-pulse-runtime-dir> \
  -DHemoLab_TEST_PYTHON=<path-to-python3>
```

This builds external dependencies (`absl`, `Eigen3`, `protobuf`), compiles `libPulse.a`, `libPulseC.dylib`, `HowToDriver`, and HemoLab unit/integration tests, and installs headers and `PulseConfig.cmake` into `build/release/install`.

## Engine-Level Tests

```bash
ctest --test-dir build/release/Innerbuild -R "^hemolab_" --output-on-failure
```

Unit tests (`hemolab_phase2a_regression`, `hemolab_phase2d_unit`) always register when `HemoLab_BUILD_TESTS=ON` (`-R "^hemolab_"` selects all HemoLab CTests without requiring downloaded upstream Pulse baseline zips). Checkpoint integration tests (`hemolab_phase2d_rollback_septum_lv`, `hemolab_phase2d_rollback_coupled_rv`, `hemolab_phase2d_checkpoint_roundtrip`, `hemolab_phase2d_effusion_guard`) register automatically when `HemoLab_TEST_CHECKPOINT` is supplied.

## Consuming from Downstream HemoLab Builds

Point CMake at `build/release/install` via `CMAKE_PREFIX_PATH` or `-DHEMOLAB_ENGINE_PREFIX=<path-to-HemoLab-Engine>/build/release/install`, then `find_package(Pulse 4.4.1 EXACT CONFIG REQUIRED)` and link `Pulse::Pulse`.

## Four-chamber mechanics

Use `PulseBiventricular` with `CardiacMode::FourChamber` and
`CouplingMode::SeptumAndPericardium` on a stabilized adult whole-body state.
Supply the checkpoint and runtime options above to enable the atrial conservation,
checkpoint and rejected-trial CTests. Existing cardiac modes keep their checkpoint formats.

The installed `Pulse_GIT_HASH` and runtime `PulseBuildInformation::Hash()` contain the full
configured revision. Incremental Ninja builds reconfigure when Git HEAD or the checked-out
branch reference changes. Build a clean checkout when recording experimental provenance.

### Optional cardiopulmonary attachment

Construct `hemolab::cardiac::PulseBiventricular` on a stabilized standard whole-body
checkpoint with `CardiacMode::Cardiopulmonary` and `CouplingMode::SeptumAndPericardium`.
The engine must outlive the attachment. Use the attachment's `save` and `restore`
for its version 4 checkpoints. The standard bilateral respiratory topology is
required. See [the circuit formulation](docs/HEMOLAB_CARDIOPULMONARY.md).

### Optional advanced arterial attachment

Use `CardiacMode::AdvancedVascular` and `CouplingMode::SeptumAndPericardium` on
a stabilized standard whole-body checkpoint. By default the attachment uses
finite valve losses with native gates. Set `arterial.dynamic_valves = true`
in the attachment parameters to enable pressure-driven opening and closure.
Use the attachment's `save` and `restore` for integrated version 5
checkpoints. Run the tests with the stabilized state and runtime paths above
to include both configurations and the rejected-trial check. The constitutive
law and analytical RLC checks register with `HemoLab_BUILD_TESTS=ON`.
[Advanced arterial mechanics](docs/HEMOLAB_ARTERIAL_MECHANICS.md)


### Optional coronary circulation and energetics

Use `CardiacMode::Coronary` with `CouplingMode::SeptumAndPericardium` on a
stabilized standard whole-body patient. Compression is enabled by default.
Set `coronary.autoregulation` and `coronary.energetics` to enable pressure
and metabolic regulation with the native myocardial tissue sink. Set
`coronary.contractility_feedback` for the reversible closed loop.
Use the attachment's `save` and `restore` for the integrated version 6
format. Configure the stabilized test state and runtime paths to include
the coronary pressure-sweep and whole-body integration tests.
[Coronary formulation](docs/HEMOLAB_CORONARY.md)

### Numerical stepping and solver reuse

The default SparseLU calculator reuses symbolic ordering only while the compressed matrix structure matches exactly. It refactors numeric values on every solve and never serializes the cache. Native fixed-step execution and the v7 checkpoint format are unchanged. The existing native dynamic timestep option advances all engine systems for the specified interval. Changing the timestep can change event timing and physiology. Fixed-step checkpoint continuation is the standard supported application workflow.
