# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import logging
import time
import shutil
from pathlib import Path

from pulse.engine.PulseEngine import PulseEngine
from pulse.engine.PulseConfiguration import PulseConfiguration
from pulse.cdm.engine import SEDataRequest, SEDataRequestManager
from pulse.cdm.enums import eSwitch
from pulse.cdm.patient import SEPatientConfiguration, eSex
from pulse.cdm.patient_actions import SERespiratoryMechanicsConfiguration
from pulse.cdm.environment_actions import SEChangeEnvironmentalConditions
from pulse.cdm.scalars import FrequencyUnit, LengthUnit, MassUnit, MassPerVolumeUnit, \
    PressureUnit, \
    TimeUnit, VolumeUnit, LengthUnit

_log = logging.getLogger("pulse")

PARTICULATES = [  # Name, Concentration (g_Per_cm3), Size (um)
    ("GenericParticulate", 1, 0.5),
    ("GenericParticulate", 1, 2.0),
    ("GenericParticulate", 1, 10.0)
]

# The head (Mouth/NasalCavity/Pharynx/Larynx) plus the Trachea
SHARED_AIRWAY_COMPARTMENTS = [
    ("Mouth",       "Mouth"),
    ("NasalCavity", "NasalCavity"),
    ("Pharynx",     "Pharynx"),
    ("Larynx",      "Larynx"),
    ("Trachea",     "Trachea"),
]

# Per-side lung compartments. These exist in the simple model ONLY.
STANDARD_LUNG_COMPARTMENTS = [
    ("LeftConductingAirways",  "LeftDeadSpace"),
    ("LeftAlveoli",            "LeftAlveoli"),
    ("RightConductingAirways", "RightDeadSpace"),
    ("RightAlveoli",           "RightAlveoli"),
]

# 18 bronchopulmonary segments (expanded lungs model). Each entry pairs the
# sub-lobe alveoli compartment with its bronchiole (dead space) counterpart and
# tags it with which lobe it belongs to.
#  (alveoli_cmpt, bronchiole_cmpt, short_label, lobe_key)
EXPANDED_SEGMENTS = [
    # Right Superior Lobe (3 segments)
    ("RightSuperiorLobeApicalAlveoli",         "RightSuperiorLobeApicalBronchiole",         "R.Sup.Apical",       "RightSuperior"),
    ("RightSuperiorLobePosteriorAlveoli",      "RightSuperiorLobePosteriorBronchiole",      "R.Sup.Posterior",    "RightSuperior"),
    ("RightSuperiorLobeAnteriorAlveoli",       "RightSuperiorLobeAnteriorBronchiole",       "R.Sup.Anterior",     "RightSuperior"),
    # Right Middle Lobe (2 segments)
    ("RightMiddleLobeLateralAlveoli",          "RightMiddleLobeLateralBronchiole",          "R.Mid.Lateral",      "RightMiddle"),
    ("RightMiddleLobeMedialAlveoli",           "RightMiddleLobeMedialBronchiole",           "R.Mid.Medial",       "RightMiddle"),
    # Right Inferior Lobe (5 segments)
    ("RightInferiorLobeSuperiorAlveoli",       "RightInferiorLobeSuperiorBronchiole",       "R.Inf.Superior",     "RightInferior"),
    ("RightInferiorLobeMedialBasalAlveoli",    "RightInferiorLobeMedialBasalBronchiole",    "R.Inf.MedialBasal",  "RightInferior"),
    ("RightInferiorLobeAnteriorBasalAlveoli",  "RightInferiorLobeAnteriorBasalBronchiole",  "R.Inf.AntBasal",     "RightInferior"),
    ("RightInferiorLobeLateralBasalAlveoli",   "RightInferiorLobeLateralBasalBronchiole",   "R.Inf.LatBasal",     "RightInferior"),
    ("RightInferiorLobePosteriorBasalAlveoli", "RightInferiorLobePosteriorBasalBronchiole", "R.Inf.PostBasal",    "RightInferior"),
    # Left Superior Lobe (4 segments, includes lingula)
    ("LeftSuperiorLobeApicoposteriorAlveoli",  "LeftSuperiorLobeApicoposteriorBronchiole",  "L.Sup.Apicopost",    "LeftSuperior"),
    ("LeftSuperiorLobeAnteriorAlveoli",        "LeftSuperiorLobeAnteriorBronchiole",        "L.Sup.Anterior",     "LeftSuperior"),
    ("LeftSuperiorLobeSuperiorLingulaAlveoli", "LeftSuperiorLobeSuperiorLingulaBronchiole", "L.Sup.SupLingula",   "LeftSuperior"),
    ("LeftSuperiorLobeInferiorLingulaAlveoli", "LeftSuperiorLobeInferiorLingulaBronchiole", "L.Sup.InfLingula",   "LeftSuperior"),
    # Left Inferior Lobe (4 segments)
    ("LeftInferiorLobeSuperiorAlveoli",        "LeftInferiorLobeSuperiorBronchiole",        "L.Inf.Superior",     "LeftInferior"),
    ("LeftInferiorLobeAnteromedialBasalAlveoli","LeftInferiorLobeAnteromedialBasalBronchiole","L.Inf.AntmedBasal","LeftInferior"),
    ("LeftInferiorLobeLateralBasalAlveoli",    "LeftInferiorLobeLateralBasalBronchiole",    "L.Inf.LatBasal",     "LeftInferior"),
    ("LeftInferiorLobePosteriorBasalAlveoli",  "LeftInferiorLobePosteriorBasalBronchiole",  "L.Inf.PostBasal",    "LeftInferior"),
]

# Lobe ordering for output tables.
LOBE_KEYS = ["RightSuperior", "RightMiddle", "RightInferior", "LeftSuperior", "LeftInferior"]

# Target respiratory parameters
TARGET_RR_BPM   = 12.0
TARGET_IE_RATIO = 1.0   # Inspiratory:Expiratory ratio (e.g., 0.5 = 1:2, 1.0 = 1:1, 2.0 = 2:1)
TARGET_VT_ML    = 1000.0
VT_TOLERANCE_ML = 10.0


def setup_patient_state(state_file: Path, log_path: Path, expanded_lungs: bool) -> bool:
    """Stabilize a patient (optionally with expanded lungs) and serialize the state."""
    _log.info(f"Setting up patient file: {state_file}")

    if state_file.exists():
        _log.info(f"{state_file} already exists, skipping execution")
        return True

    mode_tag = "Expanded" if expanded_lungs else "Standard"
    _log.info(f"{'#'*60}")
    _log.info(f"MODE: {mode_tag}  (expanded_lungs={expanded_lungs})")
    _log.info(f"{'#'*60}")

    pulse = PulseEngine()
    pulse.set_log_filename(str(log_path))
    pulse.log_to_console(False)

    if expanded_lungs:
        cfg = PulseConfiguration()
        cfg.set_expanded_lungs(eSwitch.On)
        pulse.set_configuration_override(cfg)

    data_requests = [
        SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("TidalVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_physiology_request("TotalLungVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_physiology_request("InspiratoryExpiratoryRatio"),
        SEDataRequest.create_patient_request("FunctionalResidualCapacity", unit=VolumeUnit.mL),
    ]
    data_mgr = SEDataRequestManager(data_requests)
    setup_csv = str(state_file).replace(".json", "_Setup.csv")
    data_mgr.set_results_filename(setup_csv)

    pc = SEPatientConfiguration()
    patient = pc.get_patient()
    patient.set_name("LungDepositionPatient")
    patient.set_sex(eSex.Male)
    patient.get_functional_residual_capacity().set_value(3000.0, VolumeUnit.mL)
    # Tell Pulse where it can find its data files
    pc.set_data_root_dir("./")

    _log.info("Stabilizing patient...")
    if not pulse.initialize_engine(pc, data_mgr):
        _log.error("ERROR: Could not initialize engine")
        return False
    _log.info("Patient stabilized.")

    _log.info("Configuring respiratory mechanics...")
    pulse.advance_time_s(60)
    configure_respiratory_mechanics(pulse)

    pulse.serialize_to_file(str(state_file))
    _log.info(f"Patient state serialized to {state_file}")
    pulse.clear()
    return True


def configure_respiratory_mechanics(pulse):
    """
    Apply SERespiratoryMechanicsConfiguration to achieve:
      RR = 12 bpm, I:E = 1:1, VT ~ 1000 mL
    Iterates on inspiratory peak pressure to converge on target VT.
    """
    total_breath_time_s = 60.0 / TARGET_RR_BPM

    # I:E ratio determines the split between inspiratory and expiratory time
    inspiratory_time_s = total_breath_time_s * TARGET_IE_RATIO / (1.0 + TARGET_IE_RATIO)
    inspiratory_fraction = inspiratory_time_s / total_breath_time_s
    expiratory_fraction  = 1.0 - inspiratory_fraction

    insp_rise_frac    = inspiratory_fraction
    insp_hold_frac    = 0.0
    insp_release_frac = min(inspiratory_fraction, expiratory_fraction * 0.5)
    insp_pause_frac   = 1.0 - insp_rise_frac - insp_release_frac
    exp_rise_frac     = 0.0
    exp_hold_frac     = 0.0
    exp_release_frac  = 0.0

    muscle_pressure = 8.0
    measured_vt = 0.0

    for attempt in range(10):
        config = SERespiratoryMechanicsConfiguration()
        mechanics = config.get_settings()
        mechanics.set_active(eSwitch.On)

        mechanics.get_inspiratory_rise_time().set_value(insp_rise_frac * total_breath_time_s, TimeUnit.s)
        mechanics.get_inspiratory_hold_time().set_value(insp_hold_frac * total_breath_time_s, TimeUnit.s)
        mechanics.get_inspiratory_release_time().set_value(insp_release_frac * total_breath_time_s, TimeUnit.s)
        mechanics.get_inspiratory_to_expiratory_pause_time().set_value(insp_pause_frac * total_breath_time_s, TimeUnit.s)
        mechanics.get_expiratory_rise_time().set_value(exp_rise_frac * total_breath_time_s, TimeUnit.s)
        mechanics.get_expiratory_hold_time().set_value(exp_hold_frac * total_breath_time_s, TimeUnit.s)
        mechanics.get_expiratory_release_time().set_value(exp_release_frac * total_breath_time_s, TimeUnit.s)

        mechanics.get_inspiratory_peak_pressure().set_value(-muscle_pressure, PressureUnit.cmH2O)
        mechanics.get_expiratory_peak_pressure().set_value(0.0, PressureUnit.cmH2O)

        pulse.process_action(config)

        pulse.advance_time_s(20)
        results = pulse.pull_data()
        measured_vt = results[2]

        _log.info(f"Attempt {attempt}: "
                  f"Muscle Pressure = {muscle_pressure:.2f} cmH2O, "
                  f"Measured VT = {measured_vt:.1f} mL")

        if abs(measured_vt - TARGET_VT_ML) < VT_TOLERANCE_ML:
            break

        if measured_vt > 0:
            muscle_pressure *= TARGET_VT_ML / measured_vt
        else:
            muscle_pressure *= 2.0

    results = pulse.pull_data()
    ie_ratio = results[4]
    frc_mL = results[5]
    _log.info(f"Final: VT = {measured_vt:.1f} mL, "
              f"RR = {results[1]:.1f} bpm, "
              f"I:E = {ie_ratio:.2f}, FRC = {frc_mL:.1f} mL")


def build_deposition_data_requests(substance_name, expanded_lungs):
    """
    Returns (data_requests, layout) where layout describes how to interpret
    indices in results: layout['tracked'] -> the (compartment, label) pairs that
    were requested, layout['standard'] -> their indices, layout['segments'] ->
    list of (alveoli_idx, bronchiole_idx) for the 18 segments (expanded only).
    """
    data_requests = [
        SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("TidalVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_physiology_request("TotalLungVolume", unit=VolumeUnit.mL),
    ]
    # pull_data() puts SimulationTime at index 0, so a request appended at
    # data_requests[n] is read back at results[n + 1]. Store the RESULTS index.
    layout = {"standard": [], "segments": [], "tracked": []}

    tracked = list(SHARED_AIRWAY_COMPARTMENTS)
    if not expanded_lungs:
        tracked += STANDARD_LUNG_COMPARTMENTS
    layout["tracked"] = tracked

    for cmpt_name, _ in tracked:
        data_requests.append(
            SEDataRequest.create_liquid_compartment_substance_request(
                cmpt_name, substance_name, "MassDeposited", unit=MassUnit.ug))
        layout["standard"].append(len(data_requests))

    if expanded_lungs:
        for alv, bronch, _, _ in EXPANDED_SEGMENTS:
            data_requests.append(
                SEDataRequest.create_liquid_compartment_substance_request(
                    alv, substance_name, "MassDeposited", unit=MassUnit.ug))
            alv_idx = len(data_requests)
            data_requests.append(
                SEDataRequest.create_liquid_compartment_substance_request(
                    bronch, substance_name, "MassDeposited", unit=MassUnit.ug))
            bronch_idx = len(data_requests)
            layout["segments"].append((alv_idx, bronch_idx))

    return data_requests, layout


def run_deposition(substance_name: str,
                   concentration_g_Per_cm3: float, particle_size_um: float,
                   state_file: Path, output_dir: Path, expanded_lungs: bool):
    """
    Load serialized state, add aerosol to environment, simulate 2 breaths, and
    return a results dict with totals at every aggregation level.
    """
    mode_tag = "Expanded" if expanded_lungs else "Standard"
    _log.info(f"Running {particle_size_um}um particulate deposition on {mode_tag} lungs.")

    data_requests, layout = build_deposition_data_requests(substance_name, expanded_lungs)
    data_mgr = SEDataRequestManager(data_requests)
    data_mgr.set_results_filename(
        str(output_dir / f"LungDeposition_{mode_tag}_{particle_size_um}um.csv"))

    eng = PulseEngine()
    eng.set_log_filename(
        str(output_dir / f"LungDeposition_{mode_tag}_{particle_size_um}um.log"))
    eng.log_to_console(False)

    if expanded_lungs:
        cfg = PulseConfiguration()
        cfg.set_expanded_lungs(eSwitch.On)
        eng.set_configuration_override(cfg)

    if not eng.serialize_from_file(str(state_file), data_mgr):
        _log.error(f"ERROR: Could not load state for {substance_name}")
        return None

    env_change = SEChangeEnvironmentalConditions()
    aerosol = env_change.get_environmental_conditions().get_ambient_aerosol(substance_name)
    aerosol.get_concentration().set_value(concentration_g_Per_cm3, MassPerVolumeUnit.g_Per_cm3)
    aerosol.get_particulate_size_distribution().set_values(fractions=[1.0],
                                                           lengths=[particle_size_um, particle_size_um],
                                                           length_unit=LengthUnit.um)
    eng.process_action(env_change)

    breath_time_s = 60.0 / TARGET_RR_BPM
    sim_time_s = 2.0 * breath_time_s
    dt_s = eng._dt_s
    num_steps = int(sim_time_s / dt_s + 0.5)

    for _ in range(num_steps):
        if not eng.advance_time():
            _log.error("ERROR: Unable to advance time")
            break

    results = eng.pull_data()

    # Deposition by tracked compartment. The head and trachea are present in both
    # modes, the per-side lung compartments only in the simple model.
    standard_deposited = {label: results[idx]
                          for (_, label), idx in zip(layout["tracked"], layout["standard"])}

    # Per-segment totals (alveoli + bronchiole) and lobe rollups (expanded only).
    segment_totals = []
    lobe_totals = {key: 0.0 for key in LOBE_KEYS}
    if expanded_lungs:
        for (alv_idx, bronch_idx), (_, _, label, lobe_key) in zip(layout["segments"], EXPANDED_SEGMENTS):
            seg_total = results[alv_idx] + results[bronch_idx]
            segment_totals.append((label, lobe_key, seg_total))
            lobe_totals[lobe_key] += seg_total

    # Two-lung totals. The expanded model has no per-side aerosol aggregate, so
    # sum its segments. The simple model reads its per-side leaves directly.
    if expanded_lungs:
        lung_totals = {
            "LeftLung":  sum(t for _, key, t in segment_totals if key.startswith("Left")),
            "RightLung": sum(t for _, key, t in segment_totals if key.startswith("Right")),
        }
    else:
        lung_totals = {
            "LeftLung":  standard_deposited["LeftAlveoli"] + standard_deposited["LeftDeadSpace"],
            "RightLung": standard_deposited["RightAlveoli"] + standard_deposited["RightDeadSpace"],
        }

    # Estimate total inhaled mass: concentration * VT * numBreaths.
    final_vt_mL = results[2]
    ambient_conc_ug_per_mL = concentration_g_Per_cm3 * 1.0e6  # 1 g/cm^3 = 1e6 ug/mL
    num_breaths = 2.0
    total_inhaled_ug = ambient_conc_ug_per_mL * final_vt_mL * num_breaths

    total_deposited_ug = sum(standard_deposited.values())
    if expanded_lungs:
        total_deposited_ug += sum(t for _, _, t in segment_totals)

    eng.clear()

    return {
        "substance": substance_name,
        "particle_size_um": particle_size_um,
        "mode": mode_tag,
        "total_inhaled_ug": total_inhaled_ug,
        "total_deposited_ug": total_deposited_ug,
        "compartment_deposited_ug": standard_deposited,
        "lung_totals_ug": lung_totals,
        "lobe_totals_ug": lobe_totals if expanded_lungs else None,
        "segment_totals_ug": segment_totals if expanded_lungs else None,
    }


def run_mode(state_file: Path, log_path: Path, output_dir: Path, expanded_lungs: bool):
    """Stabilize + serialize a patient in this mode, then run all substance deps."""

    if not setup_patient_state(state_file, log_path, expanded_lungs):
        _log.info(f"Patient setup failed")
        return []

    results = []
    for name, concentration_g_Per_cm3, size_um in PARTICULATES:
        r = run_deposition(name, concentration_g_Per_cm3, size_um, state_file, output_dir, expanded_lungs)
        results.append(r)
    return results


def print_summary(result):
    _log.info(f"{'-' * 60}")
    _log.info(f"Mode: {result['mode']}  |  Particle size: {result['particle_size_um']} um ({result['substance']})")
    _log.info(f"{'-' * 60}")

    _log.info(f"  Total Inhaled:   {result['total_inhaled_ug']:.2f} ug")
    _log.info(f"  Total Deposited: {result['total_deposited_ug']:.2f} ug "
              f"({(result['total_deposited_ug'] / result['total_inhaled_ug'] * 100 if result['total_inhaled_ug'] else 0):.2f}%)")
    _log.info(f"  Per compartment (ug):")
    for label, value in result['compartment_deposited_ug'].items():
        _log.info(f"    {label:18s} {value:12.2f}")

    if result['mode'] == "Expanded":
        _log.info(f"  Two lungs (ug):")
        for label in ("LeftLung", "RightLung"):
            _log.info(f"    {label:18s} {result['lung_totals_ug'][label]:12.2f}")
        _log.info(f"  Five lobes (ug):")
        for key in LOBE_KEYS:
            _log.info(f"    {key:18s} {result['lobe_totals_ug'][key]:12.2f}")
        _log.info(f"  Eighteen segments (ug):")
        for label, _, val in result['segment_totals_ug']:
            _log.info(f"    {label:20s} {val:12.2f}")


def print_lung_comparison(results_by_mode):
    """Side-by-side comparison of the two-lung totals (standard vs expanded)."""
    sizes = sorted({r["particle_size_um"] for results in results_by_mode.values() for r in results if r})

    _log.info("")
    _log.info("=" * 80)
    _log.info("                     TWO-LUNG DEPOSITION COMPARISON (ug)")
    _log.info("=" * 80)
    header = f"{'Size(um)':>10} {'Lung':>10} {'Standard':>14} {'Expanded':>14} {'Delta':>14} {'Delta%':>10}"
    _log.info(header)
    _log.info("-" * 80)
    for size in sizes:
        std_r = next((r for r in results_by_mode.get("Standard", []) if r and r["particle_size_um"] == size), None)
        exp_r = next((r for r in results_by_mode.get("Expanded", []) if r and r["particle_size_um"] == size), None)
        for side in ("LeftLung", "RightLung"):
            std_v = std_r["lung_totals_ug"][side] if std_r else 0.0
            exp_v = exp_r["lung_totals_ug"][side] if exp_r else 0.0
            delta = exp_v - std_v
            pct = (delta / std_v * 100.0) if std_v else 0.0
            _log.info(f"{size:>10.1f} {side:>10s} {std_v:>14.2f} {exp_v:>14.2f} {delta:>14.2f} {pct:>9.1f}%")
    _log.info("=" * 80)


def print_expanded_breakdown(expanded_results):
    """Lobe and segment breakdown for the expanded run."""
    if not expanded_results or all(r is None for r in expanded_results):
        return

    sizes = [r["particle_size_um"] for r in expanded_results if r]

    _log.info("")
    _log.info("=" * (16 + 16 * len(sizes)))
    _log.info("                FIVE-LOBE DEPOSITION (ug)  --  expanded model")
    _log.info("=" * (16 + 16 * len(sizes)))
    header = f"{'Lobe':<16}" + "".join(f"{s:>14.1f}um" for s in sizes)
    _log.info(header)
    _log.info("-" * (16 + 16 * len(sizes)))
    for key in LOBE_KEYS:
        row = f"{key:<16}"
        for r in expanded_results:
            if r is None:
                row += f"{'-':>16}"
            else:
                row += f"{r['lobe_totals_ug'][key]:>16.2f}"
        _log.info(row)
    _log.info("=" * (16 + 16 * len(sizes)))

    _log.info("")
    _log.info("=" * (22 + 16 * len(sizes)))
    _log.info("           EIGHTEEN-SEGMENT DEPOSITION (ug)  --  expanded model")
    _log.info("=" * (22 + 16 * len(sizes)))
    header = f"{'Segment':<22}" + "".join(f"{s:>14.1f}um" for s in sizes)
    _log.info(header)
    _log.info("-" * (22 + 16 * len(sizes)))
    # Use the first non-None result for label ordering.
    template = next(r for r in expanded_results if r is not None)
    for i, (label, _, _) in enumerate(template["segment_totals_ug"]):
        row = f"{label:<22}"
        for r in expanded_results:
            if r is None:
                row += f"{'-':>16}"
            else:
                row += f"{r['segment_totals_ug'][i][2]:>16.2f}"
        _log.info(row)
    _log.info("=" * (22 + 16 * len(sizes)))


def main():
    logging.basicConfig(level=logging.INFO, format='%(asctime)s -  %(message)s', datefmt='%Y-%m-%d %H:%M:%S')
    output_dir = Path("./test_results/study/deposition/LungDeposition")
    output_dir.mkdir(parents=True, exist_ok=True)

    file_handler = logging.FileHandler(output_dir / f"LungDeposition.log", mode='w')
    file_handler.setFormatter(logging.Formatter('%(asctime)s - %(message)s'))
    file_handler.setLevel(logging.INFO)
    _log.addHandler(file_handler)

    total_start = time.perf_counter()
    timings = []

    # Standard lung model
    step_start = time.perf_counter()
    std_state = output_dir / "LungDeposition_Standard_Baseline.json"
    std_log = output_dir / "LungDeposition_Standard_Setup.log"
    std_results = run_mode(std_state, std_log, output_dir, expanded_lungs=False)
    timings.append(("Standard mode (setup + 3 sizes)", time.perf_counter() - step_start))

    # Expanded lungs model
    step_start = time.perf_counter()
    exp_state = output_dir / "LungDeposition_Expanded_Baseline.json"
    exp_log = output_dir / "LungDeposition_Expanded_Setup.log"
    exp_results = run_mode(exp_state, exp_log, output_dir, expanded_lungs=True)
    timings.append(("Expanded mode (setup + 3 sizes)", time.perf_counter() - step_start))

    # Log results
    for r in std_results:
        print_summary(r)
    for r in exp_results:
        print_summary(r)
    print_lung_comparison({"Standard": std_results, "Expanded": exp_results})
    print_expanded_breakdown(exp_results)

    total_elapsed = time.perf_counter() - total_start
    _log.info(f"\n{'='*60}")
    _log.info("                    TIMING SUMMARY")
    _log.info(f"{'='*60}")
    for label, t in timings:
        _log.info(f"  {label:40s} {t:8.3f}s")
    _log.info(f"  {'-'*48}")
    _log.info(f"  {'Total':40s} {total_elapsed:8.3f}s")
    _log.info(f"{'='*60}")
    _log.info("\nFinished.")


if __name__ == "__main__":
    main()
