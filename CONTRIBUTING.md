# Contributing to HemoLab-Engine

Thank you for your interest in contributing to **HemoLab-Engine**.

## 1. Scope & Non-Clinical Disclaimer

`HemoLab-Engine` is an experimental computational physiology engine for **research and education only**. Contributions must uphold scientific accuracy, conservation laws, dimensional consistency (`mmHg`, `mL`, `mL/s`, `s`), and numerical determinism—and must never introduce clinical decision-support claims or cosmetic waveform manipulation bypassing physical equations.

For bug fixes or features belonging purely to upstream Kitware Pulse (`REL_4_4_1` core infrastructure unrelated to `src/cpp/hemolab/` or HemoLab integration hooks), consider also checking upstream guidelines at <https://gitlab.kitware.com/physiology/engine/-/wikis/Contributing%20to%20Pulse>.

## 2. Licensing & Provenance

- All contributions are submitted under the **Apache License, Version 2.0** ([`LICENSE`](LICENSE)).
- Keep HemoLab additions isolated under `src/cpp/hemolab/` whenever possible and minimize diffs inside upstream Pulse translation units (`src/cpp/engine/`, `src/cpp/cdm/`).
- Preserve all upstream copyright headers, `LICENSE`, and [`NOTICE`](NOTICE) attributions; document significant engine modifications in [`HEMOLAB_PROVENANCE.md`](HEMOLAB_PROVENANCE.md).

## 3. Technical Requirements Before Submitting a Pull Request

1. **Zero stock regression:** Unattached execution must preserve stock Pulse `REL_4_4_1` outputs cleanly.
2. **Conservation & solver invariants:** Changes to cardiac or circulatory mechanics must verify finite-volume continuity, MNA capacitor charge conservation, positive branch stiffnesses, and rollback safety on rejected nonlinear trials.
3. **Tests & reproducibility:** Update or add unit/integration tests under `src/cpp/hemolab/tests/` and verify:
   ```bash
   cmake --build build/release
   ctest --test-dir build/release/Innerbuild -R "^hemolab_" --output-on-failure
   ```
4. **Hygiene:** Never commit build artifacts (`build/`), temporary checkpoints, credentials, secrets, personal identifiers, or real patient data.
