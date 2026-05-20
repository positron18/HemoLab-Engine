# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.
#
# Validates the standard healthy expanded-lung baseline against per-segment
# expected reference values
#
# Expected values:
#   Alveolar ventilation per kg of ideal body weight (mL/min/kg)
#   Pulmonary capillary perfusion (mL/min)
#   Plus literature reference curves vs lung height from:
#     reference_amis.csv       - Amis et al. V/Q
#     reference_petersson.csv  - Petersson et al. V/Q
#     reference_west.csv       - West et al. V, Q, V/Q, PO2, PCO2
#
# Outputs:
#   - Per-segment validation tables for ventilation and perfusion (compared
#     against the PBLI paper expected values).
#   - V/Q vs lung height plot: simulated points with polynomial trendline
#     overlaid on the literature curves.
#   - Capillary PO2 / PCO2 vs lung height plot: simulated points overlaid on
#     the West et al. reference, each with a polynomial trendline.

import csv
import os
import time
from collections import OrderedDict

from pulse.engine.PulseEngine import PulseEngine
from pulse.engine.PulseConfiguration import PulseConfiguration
from pulse.cdm.engine import SEDataRequest, SEDataRequestManager
from pulse.cdm.enums import eSwitch
from pulse.cdm.patient import SEPatientConfiguration
from pulse.cdm.scalars import FrequencyUnit, MassUnit, PressureUnit, VolumePerTimeUnit, VolumeUnit


# --------------------------------------------------------------------------
# Compartment naming -- (alveoli_gas, capillaries_liquid, short_label, centroid_height_pct)
# centroid_height_pct values come from the Experimental table in the spreadsheet.
# --------------------------------------------------------------------------
SEGMENTS = [
    # Right Superior Lobe
    ("RightSuperiorLobeApicalAlveoli",          "RightSuperiorLobeApicalPulmonaryCapillaries",          "RSAp", 84),
    ("RightSuperiorLobePosteriorAlveoli",       "RightSuperiorLobePosteriorPulmonaryCapillaries",       "RSPo", 72),
    ("RightSuperiorLobeAnteriorAlveoli",        "RightSuperiorLobeAnteriorPulmonaryCapillaries",        "RSAn", 55),
    # Right Middle Lobe
    ("RightMiddleLobeLateralAlveoli",           "RightMiddleLobeLateralPulmonaryCapillaries",           "RMLa", 27),
    ("RightMiddleLobeMedialAlveoli",            "RightMiddleLobeMedialPulmonaryCapillaries",            "RMMe", 29),
    # Right Inferior Lobe
    ("RightInferiorLobeSuperiorAlveoli",        "RightInferiorLobeSuperiorPulmonaryCapillaries",        "RISu", 46),
    ("RightInferiorLobeMedialBasalAlveoli",     "RightInferiorLobeMedialBasalPulmonaryCapillaries",     "RIMe", 23),
    ("RightInferiorLobeAnteriorBasalAlveoli",   "RightInferiorLobeAnteriorBasalPulmonaryCapillaries",   "RIAn", 14),
    ("RightInferiorLobeLateralBasalAlveoli",    "RightInferiorLobeLateralBasalPulmonaryCapillaries",    "RILa", 10),
    ("RightInferiorLobePosteriorBasalAlveoli",  "RightInferiorLobePosteriorBasalPulmonaryCapillaries",  "RIPo", 19),
    # Left Inferior Lobe
    ("LeftInferiorLobeLateralBasalAlveoli",     "LeftInferiorLobeLateralBasalPulmonaryCapillaries",     "LILa", 12),
    ("LeftInferiorLobePosteriorBasalAlveoli",   "LeftInferiorLobePosteriorBasalPulmonaryCapillaries",   "LIPo", 18),
    ("LeftInferiorLobeAnteromedialBasalAlveoli","LeftInferiorLobeAnteromedialBasalPulmonaryCapillaries","LIAn", 21),
    ("LeftInferiorLobeSuperiorAlveoli",         "LeftInferiorLobeSuperiorPulmonaryCapillaries",         "LISu", 46),
    # Left Superior Lobe (includes lingula)
    ("LeftSuperiorLobeInferiorLingulaAlveoli",  "LeftSuperiorLobeInferiorLingulaPulmonaryCapillaries",  "LSIn", 25),
    ("LeftSuperiorLobeSuperiorLingulaAlveoli",  "LeftSuperiorLobeSuperiorLingulaPulmonaryCapillaries",  "LSSu", 37),
    ("LeftSuperiorLobeAnteriorAlveoli",         "LeftSuperiorLobeAnteriorPulmonaryCapillaries",         "LSAn", 57),
    ("LeftSuperiorLobeApicoposteriorAlveoli",   "LeftSuperiorLobeApicoposteriorPulmonaryCapillaries",   "LSAp", 78),
]

# --------------------------------------------------------------------------
# Expected per-segment values from the paper
# --------------------------------------------------------------------------
# Table 7: expected alveolar ventilation (mL/min/kg of ideal body weight)
EXPECTED_VENTILATION_mL_per_min_per_kg = {
    "RSAp": 3.38, "RSPo": 3.71, "RSAn": 4.18,
    "RMLa": 4.95, "RMMe": 4.90,
    "RISu": 4.43, "RIMe": 5.06, "RIAn": 5.31, "RILa": 5.42, "RIPo": 5.17,
    "LILa": 5.20, "LIPo": 5.37, "LIAn": 5.12, "LISu": 4.43,
    "LSIn": 5.01, "LSSu": 4.68, "LSAn": 4.13, "LSAp": 3.55,
}

# Table 8: expected pulmonary capillary perfusion (mL/min)
EXPECTED_PERFUSION_mL_per_min = {
    "RSAp": 112, "RSPo": 161, "RSAn": 231,
    "RMLa": 346, "RMMe": 338,
    "RISu": 268, "RIMe": 363, "RIAn": 400, "RILa": 416, "RIPo": 379,
    "LILa": 383, "LIPo": 408, "LIAn": 371, "LISu": 268,
    "LSIn": 354, "LSSu": 305, "LSAn": 223, "LSAp": 136,
}

# Reference CSV file names (located in this script's directory)
CSV_AMIS      = "reference_amis.csv"
CSV_PETERSSON = "reference_petersson.csv"
CSV_WEST      = "reference_west.csv"

# Stabilization / sampling parameters
STABILIZE_AFTER_INIT_S = 60.0
SAMPLE_DURATION_S      = 60.0


# --------------------------------------------------------------------------
# Reference CSV loading and interpolation
# --------------------------------------------------------------------------
def _script_dir():
    return os.path.dirname(os.path.abspath(__file__))


def load_reference_csv(filename):
    """Read a reference CSV from this script's directory. Returns a list of dicts;
    each numeric column is coerced to float, missing cells are dropped."""
    rows = []
    with open(os.path.join(_script_dir(), filename), newline="") as f:
        for row in csv.DictReader(f):
            converted = {}
            for k, v in row.items():
                if v is None or v == "":
                    continue
                try:
                    converted[k] = float(v)
                except ValueError:
                    converted[k] = v
            rows.append(converted)
    return rows


# --------------------------------------------------------------------------
# Data requests and per-tick sampling
# --------------------------------------------------------------------------
def build_data_requests():
    """Build the list of data requests + an index map so we can read results by name."""
    reqs = []
    idx = OrderedDict()

    def add(name, req):
        reqs.append(req)
        # pull_data() returns time at index 0, then one slot per data request; so the i-th
        # request added lands at index i+1 in the result list.
        idx[name] = len(reqs)

    # Whole-body sanity-check signals
    add("RespirationRate", SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min))
    add("TidalVolume",     SEDataRequest.create_physiology_request("TidalVolume", unit=VolumeUnit.mL))
    add("CardiacOutput",   SEDataRequest.create_physiology_request("CardiacOutput", unit=VolumePerTimeUnit.mL_Per_min))
    add("IdealBodyWeight", SEDataRequest.create_patient_request("IdealBodyWeight", unit=MassUnit.kg))

    # Per-segment alveolar inflow (ventilation), capillary inflow (perfusion),
    # and capillary O2 / CO2 partial pressures.
    for alv, cap, short, _ in SEGMENTS:
        add(f"{short}_AlvInflow",
            SEDataRequest.create_gas_compartment_request(alv, "Inflow", unit=VolumePerTimeUnit.mL_Per_s))
        add(f"{short}_CapInflow",
            SEDataRequest.create_liquid_compartment_request(cap, "Inflow", unit=VolumePerTimeUnit.mL_Per_s))
        add(f"{short}_CapO2_PP",
            SEDataRequest.create_liquid_compartment_substance_request(cap, "Oxygen", "PartialPressure", unit=PressureUnit.mmHg))
        add(f"{short}_CapCO2_PP",
            SEDataRequest.create_liquid_compartment_substance_request(cap, "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg))

    return reqs, idx


def initialize_patient(output_dir, csv_path):
    """Initialize the standard healthy male with expanded lungs enabled."""
    pulse = PulseEngine()
    pulse.set_log_filename(os.path.join(output_dir, "ValidateHealthyExpandedLung.log"))
    pulse.log_to_console(True)

    cfg = PulseConfiguration()
    cfg.set_expanded_lungs(eSwitch.On)
    pulse.set_configuration_override(cfg)

    reqs, idx = build_data_requests()
    data_mgr = SEDataRequestManager(reqs)
    data_mgr.set_results_filename(csv_path)

    pc = SEPatientConfiguration()
    pc.set_patient_file("./patients/StandardMale.json")

    if not pulse.initialize_engine(pc, data_mgr):
        print("ERROR: Could not initialize engine")
        return None, None, None

    return pulse, idx, pulse._dt_s


def sample_and_average(pulse, idx, dt_s, duration_s):
    """Step the engine for `duration_s`, integrating per-segment inflows over time
    and mean-sampling partial pressures.
    Returns:
        ventilation_mL_per_min[short], perfusion_mL_per_min[short],
        capO2_mmHg[short], capCO2_mmHg[short], whole_body summary.
    """
    num_steps = int(duration_s / dt_s + 0.5)

    alv_volume_mL = {s: 0.0 for _, _, s, _ in SEGMENTS}
    cap_volume_mL = {s: 0.0 for _, _, s, _ in SEGMENTS}
    pp_o2_sum     = {s: 0.0 for _, _, s, _ in SEGMENTS}
    pp_co2_sum    = {s: 0.0 for _, _, s, _ in SEGMENTS}

    cardiac_output_sum = 0.0
    rr_sum = 0.0
    tv_last = 0.0
    samples = 0

    for _ in range(num_steps):
        if not pulse.advance_time():
            print("  ERROR: advance_time failed during sampling")
            break
        results = pulse.pull_data()

        for _, _, short, _ in SEGMENTS:
            alv_volume_mL[short] += results[idx[f"{short}_AlvInflow"]] * dt_s
            cap_volume_mL[short] += results[idx[f"{short}_CapInflow"]] * dt_s
            pp_o2_sum[short]     += results[idx[f"{short}_CapO2_PP"]]
            pp_co2_sum[short]    += results[idx[f"{short}_CapCO2_PP"]]

        cardiac_output_sum += results[idx["CardiacOutput"]]
        rr_sum             += results[idx["RespirationRate"]]
        tv_last             = results[idx["TidalVolume"]]
        samples            += 1

    if samples == 0:
        samples = 1
    elapsed_s = samples * dt_s

    ventilation_mL_per_min = {s: alv_volume_mL[s] / elapsed_s * 60.0 for s in alv_volume_mL}
    perfusion_mL_per_min   = {s: cap_volume_mL[s] / elapsed_s * 60.0 for s in cap_volume_mL}
    capO2_mmHg             = {s: pp_o2_sum[s]  / samples for s in pp_o2_sum}
    capCO2_mmHg            = {s: pp_co2_sum[s] / samples for s in pp_co2_sum}

    whole_body = {
        "elapsed_s":       elapsed_s,
        "RespirationRate": rr_sum / samples,
        "TidalVolume":     tv_last,
        "CardiacOutput":   cardiac_output_sum / samples,
    }
    return ventilation_mL_per_min, perfusion_mL_per_min, capO2_mmHg, capCO2_mmHg, whole_body


# --------------------------------------------------------------------------
# Tables
# --------------------------------------------------------------------------
def _percent_error(measured, expected):
    if expected == 0:
        return float("nan")
    return (measured - expected) / expected * 100.0


def print_ventilation_table(ventilation_mL_per_min, ibw_kg):
    print()
    print("=" * 70)
    print(f"  ALVEOLAR VENTILATION  (mL/min/kg of ideal body weight)")
    print(f"  IBW = {ibw_kg:.2f} kg")
    print("=" * 70)
    print(f"  {'Segment':<10}{'Measured':>14}{'Expected':>14}{'% Error':>14}")
    print("-" * 70)
    total_meas_per_kg = 0.0
    total_exp_per_kg  = 0.0
    for _, _, short, _ in SEGMENTS:
        meas_per_kg = ventilation_mL_per_min[short] / ibw_kg if ibw_kg > 0 else 0.0
        exp_per_kg  = EXPECTED_VENTILATION_mL_per_min_per_kg[short]
        err         = _percent_error(meas_per_kg, exp_per_kg)
        print(f"  {short:<10}{meas_per_kg:>14.3f}{exp_per_kg:>14.3f}{err:>13.1f}%")
        total_meas_per_kg += meas_per_kg
        total_exp_per_kg  += exp_per_kg
    print("-" * 70)
    total_err = _percent_error(total_meas_per_kg, total_exp_per_kg)
    print(f"  {'TOTAL':<10}{total_meas_per_kg:>14.3f}{total_exp_per_kg:>14.3f}{total_err:>13.1f}%")


def print_perfusion_table(perfusion_mL_per_min, whole_body):
    print()
    print("=" * 70)
    print(f"  PULMONARY CAPILLARY PERFUSION  (mL/min)")
    print(f"  Mean cardiac output during sampling = {whole_body['CardiacOutput']:.0f} mL/min")
    print("=" * 70)
    print(f"  {'Segment':<10}{'Measured':>14}{'Expected':>14}{'% Error':>14}")
    print("-" * 70)
    total_meas = 0.0
    total_exp  = 0.0
    for _, _, short, _ in SEGMENTS:
        meas = perfusion_mL_per_min[short]
        exp  = EXPECTED_PERFUSION_mL_per_min[short]
        err  = _percent_error(meas, exp)
        print(f"  {short:<10}{meas:>14.1f}{exp:>14.1f}{err:>13.1f}%")
        total_meas += meas
        total_exp  += exp
    print("-" * 70)
    total_err = _percent_error(total_meas, total_exp)
    print(f"  {'TOTAL':<10}{total_meas:>14.1f}{total_exp:>14.1f}{total_err:>13.1f}%")


# --------------------------------------------------------------------------
# Figures
# --------------------------------------------------------------------------
def _try_matplotlib():
    try:
        import matplotlib
        matplotlib.use("Agg")  # non-interactive: save to PNG only
        import matplotlib.pyplot as plt
        import numpy as np
        return plt, np
    except ImportError:
        print("  (matplotlib not available, skipping plots)")
        return None, None


def plot_figure7_vq(perfusion_mL_per_min, ventilation_mL_per_min,
                    amis_rows, petersson_rows, west_rows,
                    output_path):
    """V/Q ratio vs lung height. Every dataset (Pulse + three literature sources)
    is shown as scatter points with a polynomial trendline that extends across
    the full plot x-range."""
    plt, np = _try_matplotlib()
    if plt is None:
        return

    # X-axis bounds for trendline extrapolation (full lung height range).
    x_lo, x_hi = 0.0, 100.0
    xx = np.linspace(x_lo, x_hi, 300)

    def trendline(xs, ys, color, label, order=2):
        n = len(xs)
        if n < 2:
            return
        order = min(order, n - 1)
        coefs = np.polyfit(xs, ys, order)
        ax.plot(xx, np.polyval(coefs, xx), color=color, linewidth=2, alpha=0.85, label=label)

    fig, ax = plt.subplots(figsize=(9, 6.5))

    def plot_ref(rows, label, color, marker, order=2):
        rows_sorted = sorted([r for r in rows if "VQ" in r], key=lambda r: r["Height_pct"])
        xs = np.array([r["Height_pct"] for r in rows_sorted])
        ys = np.array([r["VQ"]         for r in rows_sorted])
        ax.scatter(xs, ys, color=color, marker=marker, s=36, alpha=0.85, zorder=3,
                   label=f"{label} (data)")
        trendline(xs, ys, color, f"{label} (trend)", order=order)

    plot_ref(amis_rows,      "Amis et al.",    "tab:green",  "^")
    plot_ref(petersson_rows, "Petersson et al.","tab:purple","v")
    plot_ref(west_rows,      "West et al.",    "tab:blue",   "s", order=3)

    sim_h, sim_vq = [], []
    for _, _, short, height in SEGMENTS:
        v = ventilation_mL_per_min[short]
        q = perfusion_mL_per_min[short]
        if q > 0:
            sim_h.append(height)
            sim_vq.append(v / q)
    sim_h_arr  = np.array(sim_h)
    sim_vq_arr = np.array(sim_vq)
    ax.scatter(sim_h_arr, sim_vq_arr, color="black", marker="x", s=60, zorder=4,
               label="Pulse (data)")
    trendline(sim_h_arr, sim_vq_arr, "black", "Pulse (trend)", order=3)

    ax.set_xlim(x_lo, x_hi)
    ax.set_xlabel("Lung height (% from base)")
    ax.set_ylabel("V/Q ratio")
    ax.set_title("V/Q ratio vs lung height")
    ax.grid(True, alpha=0.3)
    ax.legend(loc="upper left", fontsize=8, ncol=2)
    fig.tight_layout()
    fig.savefig(output_path, dpi=130)
    plt.close(fig)
    print(f"  Wrote {output_path}")


def plot_figure8_gas_partial_pressures(capO2_mmHg, capCO2_mmHg, west_rows, output_path):
    """Capillary PO2 and PCO2 vs lung height. Pulse simulated points plus West et al.
    reference values, each with a polynomial trendline that spans the plot bounds."""
    plt, np = _try_matplotlib()
    if plt is None:
        return

    x_lo, x_hi = 0.0, 100.0

    def trendline(ax, xs, ys, color, label, linestyle="-"):
        n = len(xs)
        if n < 2:
            return
        order = min(2, n - 1)
        coefs = np.polyfit(xs, ys, order)
        # Constrain trendline to the actual data span -- no extrapolation.
        xx = np.linspace(float(np.min(xs)), float(np.max(xs)), 200)
        ax.plot(xx, np.polyval(coefs, xx), color=color, linewidth=2, alpha=0.85,
                linestyle=linestyle, label=label)

    sim_h, sim_o2, sim_co2 = [], [], []
    for _, _, short, height in SEGMENTS:
        sim_h.append(height)
        sim_o2.append(capO2_mmHg[short])
        sim_co2.append(capCO2_mmHg[short])
    sim_h_arr   = np.array(sim_h)
    sim_o2_arr  = np.array(sim_o2)
    sim_co2_arr = np.array(sim_co2)

    west_o2_rows  = sorted([r for r in west_rows if "PO2_mmHg"  in r], key=lambda r: r["Height_pct"])
    west_co2_rows = sorted([r for r in west_rows if "PCO2_mmHg" in r], key=lambda r: r["Height_pct"])
    west_h_o2     = np.array([r["Height_pct"] for r in west_o2_rows])
    west_o2       = np.array([r["PO2_mmHg"]   for r in west_o2_rows])
    west_h_co2    = np.array([r["Height_pct"] for r in west_co2_rows])
    west_co2      = np.array([r["PCO2_mmHg"]  for r in west_co2_rows])

    fig, ax = plt.subplots(figsize=(9, 6.5))

    ax.scatter(west_h_o2,  west_o2,  color="tab:red",  marker="o", s=40, alpha=0.85, zorder=3, label="West et al. PO2 (data)")
    trendline(ax, west_h_o2, west_o2, "tab:red", "West et al. PO2 (trend)", linestyle="--")
    ax.scatter(west_h_co2, west_co2, color="tab:blue", marker="o", s=40, alpha=0.85, zorder=3, label="West et al. PCO2 (data)")
    trendline(ax, west_h_co2, west_co2, "tab:blue", "West et al. PCO2 (trend)", linestyle="--")

    ax.scatter(sim_h_arr, sim_o2_arr,  color="darkred",  marker="x", s=60, zorder=4, label="Pulse PO2 (data)")
    trendline(ax, sim_h_arr, sim_o2_arr,  "darkred",  "Pulse PO2 (trend)")
    ax.scatter(sim_h_arr, sim_co2_arr, color="darkblue", marker="x", s=60, zorder=4, label="Pulse PCO2 (data)")
    trendline(ax, sim_h_arr, sim_co2_arr, "darkblue", "Pulse PCO2 (trend)")

    ax.set_xlim(x_lo, x_hi)
    ax.set_xlabel("Lung height (% from base)")
    ax.set_ylabel("Partial pressure (mmHg)")
    ax.set_title("Capillary PO2 and PCO2 vs lung height")
    ax.grid(True, alpha=0.3)
    ax.legend(loc="center right", fontsize=8, ncol=2)
    fig.tight_layout()
    fig.savefig(output_path, dpi=130)
    plt.close(fig)
    print(f"  Wrote {output_path}")


# --------------------------------------------------------------------------
# Entry point
# --------------------------------------------------------------------------
def ValidateHealthyExpandedLung():
    output_dir = "./test_results/study/expanded_lung"
    csv_path   = os.path.join(output_dir, "ValidateHealthyExpandedLung.csv")
    os.makedirs(output_dir, exist_ok=True)

    t0 = time.perf_counter()

    print("Loading reference CSVs...")
    amis_rows      = load_reference_csv(CSV_AMIS)
    petersson_rows = load_reference_csv(CSV_PETERSSON)
    west_rows      = load_reference_csv(CSV_WEST)
    print(f"  Amis: {len(amis_rows)}  Petersson: {len(petersson_rows)}  "
          f"West: {len(west_rows)}")

    print("Initializing standard healthy male with expanded lungs enabled...")
    pulse, idx, dt_s = initialize_patient(output_dir, csv_path)
    if pulse is None:
        return
    t_init = time.perf_counter()
    print(f"  [{t_init - t0:.1f}s] Engine ready (dt={dt_s} s)")

    print(f"Stabilizing for an additional {STABILIZE_AFTER_INIT_S:.0f}s...")
    pulse.advance_time_s(STABILIZE_AFTER_INIT_S)
    t_stab = time.perf_counter()
    print(f"  [{t_stab - t_init:.1f}s] Stabilization complete")

    print(f"Sampling per-segment inflows and gas partial pressures for {SAMPLE_DURATION_S:.0f}s...")
    ventilation, perfusion, capO2, capCO2, wb = sample_and_average(
        pulse, idx, dt_s, SAMPLE_DURATION_S)
    t_sample = time.perf_counter()
    print(f"  [{t_sample - t_stab:.1f}s] Sampling done over {wb['elapsed_s']:.1f}s "
          f"({wb['RespirationRate']:.1f} bpm, TV={wb['TidalVolume']:.0f} mL, "
          f"CO={wb['CardiacOutput']:.0f} mL/min)")

    ibw_kg = pulse.pull_data()[idx["IdealBodyWeight"]]

    # Tables -- ventilation and perfusion against paper Tables 7 & 8.
    print_ventilation_table(ventilation, ibw_kg)
    print_perfusion_table(perfusion, wb)

    # Plots
    fig7_path = os.path.join(output_dir, "Figure7_VQ_vs_height.png")
    fig8_path = os.path.join(output_dir, "Figure8_PO2_PCO2_vs_height.png")
    print("\nGenerating plots...")
    plot_figure7_vq(perfusion, ventilation, amis_rows, petersson_rows,
                    west_rows, fig7_path)
    plot_figure8_gas_partial_pressures(capO2, capCO2, west_rows, fig8_path)

    print(f"\nTotal elapsed: {time.perf_counter() - t0:.1f}s")
    pulse.clear()


if __name__ == "__main__":
    ValidateHealthyExpandedLung()
