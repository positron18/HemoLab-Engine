# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.
#
# PBPK dose sweep for Fentanyl and Naloxone
#
# Two parallel batches via PulseScenarioExec:
#   1. Calibration batch (2 scenarios, one per drug) -- IV bolus at the
#      existing PK-validation dose. We estimate the transition point between
#      the rapid early decline and slower late decline of the plasma
#      concentration curve using a continuous two-segment log-linear fit.
#   2. Production batch (10 scenarios per drug, 20 total) -- doses are
#      linearly scaled from the calibration result to hit target transition
#      concentrations of:
#        Fentanyl: 1 - 20 ng/mL
#        Naloxone: 1 - 12 ng/mL

import csv
import os
import time

from pulse.cdm.engine import SEAdvanceTime, SEDataRequest
from pulse.cdm.enums import eSerializationFormat, eSwitch
from pulse.cdm.io.scenario import (
    serialize_scenario_to_file,
    serialize_scenario_exec_status_list_to_file,
    serialize_scenario_exec_status_list_from_file,
)
from pulse.cdm.patient_actions import SESubstanceBolus, eSubstance_Administration
from pulse.cdm.scalars import MassPerVolumeUnit, MassUnit, TimeUnit, VolumeUnit
from pulse.cdm.scenario import SEScenario, SEScenarioExecStatus
from pulse.engine.PulseConfiguration import PulseConfiguration
from pulse.engine.PulseScenarioExec import PulseScenarioExec
from pulse.engine.io.PulseConfiguration import serialize_pulse_configuration_to_string


# --------------------------------------------------------------------------
# Drug-specific configuration
# --------------------------------------------------------------------------
DRUGS = {
    "Fentanyl": {
        "calibration_dose_ug":         585.0,   # 58.5 mL @ 10 ug/mL (FentanylValidation.json)
        "concentration_ug_per_mL":     10.0,
        "target_transition_ng_per_mL": [1.0, 3.1, 5.2, 7.3, 9.4, 11.6, 13.7, 15.8, 17.9, 20.0],
    },
    "Naloxone": {
        "calibration_dose_ug":         800.0,   # 8.0 mL @ 100 ug/mL (NaloxoneValidation.json)
        "concentration_ug_per_mL":     100.0,
        "target_transition_ng_per_mL": [1.0, 2.2, 3.4, 4.6, 5.8, 7.0, 8.2, 9.4, 10.6, 12.0],
    },
}

STATE_FILE         = "./states/StandardMale@0s.json"
SIM_DURATION_S     = 3600.0   # 1 hour
SAMPLES_PER_S      = 1.0      # one CSV row every 1 s

# Set True to run only the calibration batch and transition fit, skipping the
# production dose sweep and post-processing.
CALIBRATION_ONLY   = False

# Set True to skip the simulations entirely and regenerate the tables and
# plots from CSVs already on disk from a previous run.
REPLOT_ONLY        = False


# --------------------------------------------------------------------------
# Scenario construction
# --------------------------------------------------------------------------
def build_data_requests(substance):
    return [
        SEDataRequest.create_substance_request(
            substance, "PlasmaConcentration", unit=MassPerVolumeUnit.ug_Per_L),
        SEDataRequest.create_liquid_compartment_substance_request(
            "BrainVasculature", substance, "Concentration", unit=MassPerVolumeUnit.ug_Per_L),
        SEDataRequest.create_liquid_compartment_substance_request(
            "BrainTissueExtracellular", substance, "Concentration", unit=MassPerVolumeUnit.ug_Per_L),
        SEDataRequest.create_liquid_compartment_substance_request(
            "BrainTissueIntracellular", substance, "Concentration", unit=MassPerVolumeUnit.ug_Per_L),
        SEDataRequest.create_substance_request(
            substance, "MassInBody", unit=MassUnit.ug),
    ]


def build_scenario(name, substance, dose_ug, concentration_ug_per_mL, results_csv):
    """Build an in-memory SEScenario: load StandardMale, IV bolus, advance 1 hr."""
    s = SEScenario()
    s.set_name(name)
    s.set_description(f"{substance} IV bolus {dose_ug:.2f} ug for PBPK dose-response sweep")
    s.set_engine_state(STATE_FILE)

    drm = s.get_data_request_manager()
    drm.set_samples_per_second(SAMPLES_PER_S)
    drm.set_data_requests(build_data_requests(substance))
    drm.set_results_filename(results_csv)

    bolus = SESubstanceBolus()
    bolus.set_substance(substance)
    bolus.set_admin_route(eSubstance_Administration.Intravenous)
    bolus.get_concentration().set_value(concentration_ug_per_mL, MassPerVolumeUnit.ug_Per_mL)
    bolus.get_dose().set_value(dose_ug / concentration_ug_per_mL, VolumeUnit.mL)
    s.get_actions().append(bolus)

    adv = SEAdvanceTime()
    adv.get_time().set_value(SIM_DURATION_S, TimeUnit.s)
    s.get_actions().append(adv)
    return s


def pd_off_config_json():
    cfg = PulseConfiguration()
    cfg.set_pd_model(eSwitch.Off)
    return serialize_pulse_configuration_to_string(cfg, eSerializationFormat.JSON)


# --------------------------------------------------------------------------
# Parallel batch execution
# --------------------------------------------------------------------------
def run_batch(batch_label, scenarios_and_paths, exec_status_path, config_json):
    """Serialize each (scenario, path) to disk, build the exec_status list,
    and dispatch via PulseScenarioExec. The executor uses one thread per
    scenario up to cores-1."""
    statuses = []
    for s, path in scenarios_and_paths:
        serialize_scenario_to_file(s, path)
        st = SEScenarioExecStatus()
        st.set_scenario_filename(path)
        statuses.append(st)
    serialize_scenario_exec_status_list_to_file(statuses, exec_status_path)

    executor = PulseScenarioExec()
    executor.set_log_to_console(eSwitch.Off)
    executor.set_engine_configuration_content(config_json)
    executor.set_scenario_exec_list_filename(exec_status_path)

    n = len(scenarios_and_paths)
    print(f"  Dispatching {n} scenarios in parallel ({batch_label})...")
    t0 = time.perf_counter()
    if not executor.execute_scenario():
        print(f"  ERROR: batch {batch_label} failed")
        return None
    elapsed = time.perf_counter() - t0
    print(f"  Batch complete in {elapsed:.1f}s ({elapsed / n:.1f}s avg per scenario)")

    final = []
    serialize_scenario_exec_status_list_from_file(exec_status_path, final)
    return final


# --------------------------------------------------------------------------
# CSV parsing
# --------------------------------------------------------------------------
def _find_col(headers, *substrings):
    """Return the first header containing every substring (case sensitive)."""
    for h in headers:
        if all(sub in h for sub in substrings):
            return h
    return None


def load_pulse_csv(csv_path, substance):
    """Parse a Pulse-generated CSV. Returns a dict of column-name -> list of floats,
    keyed by the short labels in COLUMN_KEYS (time, plasma, brain_vasc, brain_extra,
    brain_intra, mass_in_body). Returns None if the file cannot be read."""
    if not os.path.exists(csv_path):
        return None
    with open(csv_path, "r", newline="") as f:
        reader = csv.reader(f)
        headers = next(reader)
        rows = [r for r in reader if r]
    columns = {
        "time":         _find_col(headers, "Time"),
        "plasma":       _find_col(headers, substance, "PlasmaConcentration"),
        "brain_vasc":   _find_col(headers, "BrainVasculature",         substance, "Concentration"),
        "brain_extra":  _find_col(headers, "BrainTissueExtracellular", substance, "Concentration"),
        "brain_intra":  _find_col(headers, "BrainTissueIntracellular", substance, "Concentration"),
        "mass_in_body": _find_col(headers, substance, "MassInBody"),
    }
    missing = [k for k, v in columns.items() if v is None]
    if missing:
        print(f"  Missing columns {missing} in {csv_path}")
        return None
    idx = {k: headers.index(v) for k, v in columns.items()}
    out = {k: [] for k in columns}
    for r in rows:
        for k, i in idx.items():
            try:
                out[k].append(float(r[i]))
            except (ValueError, IndexError):
                out[k].append(float("nan"))
    return out


# --------------------------------------------------------------------------
# Transition-point detection (continuous two-segment log-linear fit)
# --------------------------------------------------------------------------
def find_inflection(times_s, concs_ug_per_L):
    """Locate the transition between the rapid early decline and slower late
    decline using a continuous two-segment log-linear fit.

    Model in log-space, using tau = time since peak:

        log(C) = a + m1*tau                         for tau <= tau_break
        log(C) = a + m1*tau_break + m2*(tau-tau_break) for tau > tau_break

    The fitted transition is the breakpoint that minimizes squared error while
    enforcing a faster early decline and slower late decline. The returned
    dictionary keeps the historical names t_inflection_s and
    c_inflection_ug_per_L so the rest of the script does not need to change.
    """
    try:
        import numpy as np
    except ImportError:
        return None

    t = np.asarray(times_s,        dtype=float)
    c = np.asarray(concs_ug_per_L, dtype=float)

    mask = np.isfinite(t) & np.isfinite(c) & (c > 0)
    t, c = t[mask], c[mask]

    if len(c) < 12 or np.max(c) <= 0:
        return None

    # Work only from peak onward.
    peak = int(np.argmax(c))
    t, c = t[peak:], c[peak:]

    if len(c) < 12:
        return None

    t0 = float(t[0])
    tau = t - t0
    y = np.log(c)

    n = len(tau)
    min_pts = max(4, int(0.08 * n))

    best = None

    # Continuous piecewise model:
    #   y = a + m1*min(tau,tb) + m2*max(0,tau-tb)
    # where m1 is the early log-slope and m2 is the late log-slope.
    for k in range(min_pts, n - min_pts):
        tb = float(tau[k])

        x1 = np.minimum(tau, tb)
        x2 = np.maximum(0.0, tau - tb)
        X = np.column_stack([np.ones_like(tau), x1, x2])

        try:
            coef, _, _, _ = np.linalg.lstsq(X, y, rcond=None)
        except Exception:
            continue

        a, m1, m2 = [float(v) for v in coef]
        yhat = X @ coef
        sse = float(np.sum((y - yhat) ** 2))

        # Both phases must decay, and the early phase must decay faster.
        # Example: m1=-0.008 and m2=-0.0003 is valid because m1 < m2 < 0.
        if not (m1 < m2 < 0.0):
            continue

        alpha = -m1
        beta = -m2

        # Require meaningful phase separation to avoid fitting tiny curvature
        # as a pharmacokinetic transition.
        if alpha < 1.25 * beta:
            continue

        c_break = float(np.exp(a + m1 * tb))

        if best is None or sse < best["sse"]:
            best = {
                "sse": sse,
                "t_inflection_s":        float(t0 + tb),
                "c_inflection_ug_per_L": c_break,
                "fit_ok":                True,
                "t0":                    t0,
                "break_tau":             tb,
                "A":                     float(np.exp(a)),
                "alpha":                 alpha,
                "B":                     c_break,
                "beta":                  beta,
            }

    if best is None:
        return {
            "t_inflection_s":        float(t[0]),
            "c_inflection_ug_per_L": float(c[0]),
            "fit_ok":                False,
            "t0":                    float(t[0]),
            "break_tau":             0.0,
            "A": None, "alpha": None, "B": None, "beta": None,
        }

    best.pop("sse")
    return best


def plot_calibration_fit(substance, data, fit, dose_ug, output_path):
    """Diagnostic plot of the calibration plasma curve, fitted log-linear
    phase summaries, and transition marker."""
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        import numpy as np
    except ImportError:
        print(f"  (matplotlib not available, skipping calibration plot for {substance})")
        return

    times = np.array(data["time"])
    concs = np.array(data["plasma"])

    fig, ax = plt.subplots(figsize=(10, 6))
    ax.scatter(times, concs, s=14, color="black", alpha=0.7, zorder=3,
               label=f"{substance} plasma (data)")

    if fit["fit_ok"]:
        A, alpha = fit["A"], fit["alpha"]
        B, beta  = fit["B"], fit["beta"]
        t0       = fit["t0"]
        t_inf    = fit["t_inflection_s"]

        tt1 = np.linspace(times.min(), t_inf, 300)
        tt2 = np.linspace(t_inf, times.max(), 300)

        tau1 = tt1 - t0
        tau2 = tt2 - t_inf

        ax.plot(tt1, A * np.exp(-alpha * tau1),
                color="tab:red", linestyle="--", linewidth=1.8, alpha=0.85,
                label=f"Early phase   C={A:.2f}·exp(-{alpha:.4f} Δt)")
        ax.plot(tt2, B * np.exp(-beta * tau2),
                color="tab:blue", linestyle="--", linewidth=1.8, alpha=0.85,
                label=f"Late phase    C={B:.2f}·exp(-{beta:.4f} Δt)")

    t_inf = fit["t_inflection_s"]
    c_inf = fit["c_inflection_ug_per_L"]
    marker_label = ("Transition from piecewise log-linear fit" if fit["fit_ok"]
                    else "Transition collapsed to peak  (no clean two-phase fit)")
    ax.scatter([t_inf], [c_inf], s=110, marker="x", color="magenta",
               linewidths=2.5, zorder=4, label=marker_label)
    ax.annotate(f"  t = {t_inf:.1f} s\n  C = {c_inf:.3f} ng/mL",
                xy=(t_inf, c_inf), xytext=(8, 8), textcoords="offset points",
                fontsize=9, color="magenta")

    ax.set_yscale("log")
    # Clip the y-axis to the black data range with a little padding so the
    # fit curves do not autoscale the plot beyond the useful diagnostic range.
    positive = concs[concs > 0]
    if len(positive) > 0:
        ax.set_ylim(float(positive.min()) * 0.8, float(positive.max()) * 1.25)
    ax.set_xlabel("Time (s)")
    ax.set_ylabel(f"{substance} plasma concentration (ug/L = ng/mL)")
    ax.set_title(f"{substance} calibration fit  --  IV bolus {dose_ug:.0f} ug")
    ax.grid(True, which="both", alpha=0.3)
    ax.legend(loc="upper right", fontsize=9)
    fig.tight_layout()
    fig.savefig(output_path, dpi=130)
    plt.close(fig)
    print(f"  Wrote {output_path}")


# --------------------------------------------------------------------------
# Plotting
# --------------------------------------------------------------------------
def plot_dose_sweep(substance, run_records, output_path):
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print(f"  (matplotlib not available, skipping plot for {substance})")
        return

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(13, 6))
    cmap = plt.cm.viridis
    n = max(1, len(run_records))

    for i, rec in enumerate(run_records):
        d = rec["data"]
        color = cmap(i / max(1, n - 1))
        label = f"{rec['target_ng_per_mL']:.1f} ng/mL (dose {rec['dose_ug']:.0f} ug)"
        ax1.plot(d["time"], d["plasma"],      color=color, linewidth=1.5, label=label)
        ax2.plot(d["time"], d["brain_intra"], color=color, linewidth=1.5, label=label)

    for ax, title, ylabel in ((ax1, "Plasma", "Plasma concentration (ug/L)"),
                              (ax2, "Brain (tissue intracellular)", "Concentration (ug/L)")):
        ax.set_yscale("log")
        ax.set_xlabel("Time (s)")
        ax.set_ylabel(ylabel)
        ax.set_title(f"{substance} -- {title}")
        ax.grid(True, which="both", alpha=0.3)
        ax.legend(fontsize=7, loc="upper right")

    # Clamp the brain panel's y-axis to the peak-and-decay range so the
    # near-zero ramp-up doesn't stretch the log scale and crunch the part
    # of the curve that matters.
    peak_vals = []
    tail_vals = []
    for rec in run_records:
        bi = rec["data"]["brain_intra"]
        if not bi:
            continue
        peak_idx = max(range(len(bi)), key=lambda i: bi[i])
        peak = bi[peak_idx]
        if peak <= 0:
            continue
        post_peak = [v for v in bi[peak_idx:] if v > 0]
        if not post_peak:
            continue
        peak_vals.append(peak)
        tail_vals.append(min(post_peak))
    if peak_vals and tail_vals:
        ax2.set_ylim(min(tail_vals) * 0.8, max(peak_vals) * 1.25)
    fig.tight_layout()
    fig.savefig(output_path, dpi=130)
    plt.close(fig)
    print(f"  Wrote {output_path}")


# --------------------------------------------------------------------------
# Entry point
# --------------------------------------------------------------------------
def FentanylNaloxonePBPK():
    output_dir = "./test_results/study/deposition/FentanylNaloxonePBPK"
    scenarios_dir = os.path.join(output_dir, "scenarios")
    csv_dir       = os.path.join(output_dir, "csv")
    os.makedirs(scenarios_dir, exist_ok=True)
    os.makedirs(csv_dir,       exist_ok=True)

    overall_start = time.perf_counter()

    # --- Shared PD-off configuration ---------------------------------------
    config_json = pd_off_config_json()

    # --- Calibration batch -------------------------------------------------
    print("\n" + "#" * 60)
    print("  Calibration batch  (1 scenario per drug)")
    print("#" * 60)
    calibration_meta = {}
    calibration_batch = []
    for substance, spec in DRUGS.items():
        dose_ug = spec["calibration_dose_ug"]
        csv_path = os.path.join(csv_dir, f"{substance}_Calibration.csv")
        s = build_scenario(f"{substance}_Calibration", substance, dose_ug,
                           spec["concentration_ug_per_mL"], csv_path)
        scn_path = os.path.join(scenarios_dir, f"{substance}_Calibration.json")
        calibration_batch.append((s, scn_path))
        calibration_meta[substance] = {"dose_ug": dose_ug, "csv_path": csv_path}

    exec_status_path = os.path.join(scenarios_dir, "calibration_exec_status.json")
    if REPLOT_ONLY:
        print("  REPLOT_ONLY: skipping calibration simulation, using existing CSVs")
    else:
        run_batch("calibration", calibration_batch, exec_status_path, config_json)

    # --- Transition detection -> compute production doses -------------------
    production_meta = {}
    for substance, spec in DRUGS.items():
        meta = calibration_meta[substance]
        data = load_pulse_csv(meta["csv_path"], substance)
        if data is None:
            print(f"  {substance}: could not load calibration CSV, skipping")
            continue
        fit = find_inflection(data["time"], data["plasma"])
        if fit is None or fit["c_inflection_ug_per_L"] <= 0:
            print(f"  {substance}: could not detect transition -- skipping production")
            continue
        t_inf = fit["t_inflection_s"]
        c_inf = fit["c_inflection_ug_per_L"]
        tag = "two-phase fit" if fit["fit_ok"] else "transition collapsed to peak"
        print(f"  {substance}: calibration transition t={t_inf:7.1f}s  C={c_inf:6.3f} ng/mL"
              f"  ({tag})  =>  scaling 1 ng/mL ~ {meta['dose_ug'] / c_inf:.1f} ug")

        cal_plot = os.path.join(output_dir, f"{substance}_CalibrationFit.png")
        plot_calibration_fit(substance, data, fit, meta["dose_ug"], cal_plot)

        production_meta[substance] = {
            "c_inf_cal": c_inf,
            "dose_cal":  meta["dose_ug"],
            "targets":   spec["target_transition_ng_per_mL"],
            "conc":      spec["concentration_ug_per_mL"],
        }

    if not production_meta:
        print("\nNo drugs survived calibration. Aborting.")
        return

    if CALIBRATION_ONLY:
        print(f"\nCalibration-only run complete. Total elapsed: "
              f"{time.perf_counter() - overall_start:.1f}s")
        return

    # --- Production batch --------------------------------------------------
    print("\n" + "#" * 60)
    print(f"  Production batch  ({sum(len(p['targets']) for p in production_meta.values())} scenarios)")
    print("#" * 60)
    production_batch  = []
    production_paths  = {}  # substance -> list of (target, dose_ug, csv_path) in scenario order
    for substance, pm in production_meta.items():
        production_paths[substance] = []
        for target in pm["targets"]:
            dose_ug = pm["dose_cal"] * (target / pm["c_inf_cal"])
            tag = f"{target:05.2f}ngmL".replace(".", "_")
            csv_path = os.path.join(csv_dir, f"{substance}_{tag}.csv")
            scn_path = os.path.join(scenarios_dir, f"{substance}_{tag}.json")
            s = build_scenario(f"{substance}_target_{tag}", substance, dose_ug,
                               pm["conc"], csv_path)
            production_batch.append((s, scn_path))
            production_paths[substance].append({
                "target_ng_per_mL": target,
                "dose_ug":          dose_ug,
                "csv_path":         csv_path,
            })

    exec_status_path = os.path.join(scenarios_dir, "production_exec_status.json")
    if REPLOT_ONLY:
        print("  REPLOT_ONLY: skipping production simulation, using existing CSVs")
    else:
        run_batch("production", production_batch, exec_status_path, config_json)

    # --- Post-process: load CSVs, find achieved transition, plot, summarize -
    print("\n" + "#" * 60)
    print("  Post-processing")
    print("#" * 60)
    for substance in production_meta:
        run_records = []
        for entry in production_paths[substance]:
            data = load_pulse_csv(entry["csv_path"], substance)
            if data is None:
                continue
            fit = find_inflection(data["time"], data["plasma"])
            achieved = fit["c_inflection_ug_per_L"] if fit else None
            run_records.append({
                "target_ng_per_mL":   entry["target_ng_per_mL"],
                "dose_ug":            entry["dose_ug"],
                "achieved_ng_per_mL": achieved,
                "csv_path":           entry["csv_path"],
                "data":               data,
            })

        if not run_records:
            print(f"  {substance}: no production runs to summarize")
            continue

        plot_path = os.path.join(output_dir, f"{substance}_DoseSweep.png")
        plot_dose_sweep(substance, run_records, plot_path)

        print()
        print(f"  {substance} dose-sweep summary:")
        print(f"  {'Target (ng/mL)':>16}{'Dose (ug)':>14}{'Achieved (ng/mL)':>20}{'Error (%)':>14}")
        print(f"  {'-' * 64}")
        for rec in run_records:
            a = rec["achieved_ng_per_mL"]
            if a:
                err = (a - rec["target_ng_per_mL"]) / rec["target_ng_per_mL"] * 100.0
                err_str = f"{err:8.1f}%"
                a_str = f"{a:8.3f}"
            else:
                err_str = "       n/a"
                a_str = "     n/a"
            print(f"  {rec['target_ng_per_mL']:>16.2f}{rec['dose_ug']:>14.2f}"
                  f"{a_str:>20s}{err_str:>14s}")

    print(f"\nTotal elapsed: {time.perf_counter() - overall_start:.1f}s")


if __name__ == "__main__":
    FentanylNaloxonePBPK()
