# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

"""
ECMO Cardiopulmonary Bypass and Centrifugal Pump Behavior Study

This script shows how to use the ECMO device for cardiopulmonary bypass (CPB) style support
and how to emulate a centrifugal pump from outside the engine:
  - Central VA cannulation (right atrium drainage, ascending aorta return)
  - A diastolic (cardioplegia-like) arrest with CardiovascularMechanicsConfiguration, holding
    the peak ventricular elastances at their diastolic (minimum) values
  - Afterload changes with an incremental CardiovascularMechanicsModification
    (SystemicResistanceMultiplier > 1)
  - An external centrifugal pump model that reads the circuit pressures and updates PumpFlow
    every time step, giving afterload sensitive and retrograde flow

An Arrhythmia action with the Asystole rhythm is not used for the arrest. It raises the
CardiacArrest event, which also stops breathing, turns off the baro/chemoreflexes, and switches
tissue metabolism to the pre-arrest flow distribution, so ECMO flow would not drive tissue gas
exchange.

Simulations
-----------
FixedFlow        Beating heart, central VA ECMO at 4 L/min (ideal flow source): SVR steps,
                 then a negative PumpFlow and recovery
PumpCurve        Same, driven by the external pump model: speed trimmed to 4 L/min, SVR steps,
                 then stepwise speed reductions to 0 rpm
ArrestFixedFlow  Full bypass (2.4 L/min/m^2, diastolic arrest, apnea) with an ideal flow
                 source, then SVR steps
ArrestPumpCurve  Same, driven by the external pump model
ArrestNoECMO     Diastolic arrest without ECMO, for comparison

Checks (written to Evaluation.csv)
----------------------------------
C1  Central VA ECMO delivers the requested PumpFlow.
C2  On full bypass, the arrested heart has no native output while ECMO maintains arterial
    pressure and oxygenation.
C3  The ideal flow source is afterload insensitive: SVR increases raise arterial pressure but
    not device flow.
C4  A negative PumpFlow gives retrograde device flow without an engine failure.
C5  The external pump model makes device flow fall as SVR rises, on full bypass and (C5b) with
    the heart beating, where the baroreflex can offset the SVR increase by lowering heart rate
    and native output.
C6  The external pump model gives retrograde flow when the pump speed falls below the speed
    needed to overcome arterial pressure.
C7  On full bypass the venous side tolerates the drainage when an SVR increase shifts volume to
    the arterial side. The device has no venous reservoir and does not model drainage line
    collapse, so nothing limits drainage as the venous volume runs out.

Figures
-------
BeatingHeart_FixedFlow_vs_PumpCurve.png  FixedFlow vs PumpCurve
FullBypass_FixedFlow_vs_PumpCurve.png    ArrestFixedFlow vs ArrestPumpCurve
Arrest.png                               ArrestFixedFlow vs ArrestNoECMO

External centrifugal pump model
-------------------------------
Quasi-static pump head, from the pump affinity laws (head scales with speed squared):
    H(w, Q) = A * w^2 - C * Q * |Q|        [mmHg], w in krpm, Q in L/min
with the circuit fluid inertance coupling the pump to the Pulse circuit:
    L * dQ/dt = H(w, Q) - dP_pump
where dP_pump is the pressure rise across the Pulse pump path (Pump node - Infuser node)
needed to drive the current flow. This is the same structure used in lumped-parameter
rotary blood pump models (e.g., Moscato et al. 2009), reduced to the speed^2 and Q^2 terms.
A and C are illustrative values that give a shutoff head of ~360 mmHg and ~260 mmHg at
5 L/min at 3000 rpm. They are not fitted to a specific commercial pump.
L is estimated from L = rho * length / area for ~2 m of 3/8" tubing:
    1060 kg/m^3 * 2 m / 7.1e-5 m^2 = 3.0e7 Pa*s^2/m^3 = ~0.22 mmHg*s^2/mL

References
----------
[1] Kunst G, Milojevic M, Boer C, et al. 2019 EACTS/EACTA/EBCP guidelines on cardiopulmonary
    bypass in adult cardiac surgery. Br J Anaesth. 2019;123(6):713-757.
    doi:10.1016/j.bja.2019.09.012  (target CPB flow is commonly >= 2.2-2.4 L/min/m^2)
[2] Clark JB, Guan Y, McCoach R, Kunselman AR, Myers JL, Undar A. An investigational study of
    minimum rotational pump speed to avoid retrograde flow in three centrifugal blood pumps in
    a pediatric extracorporeal life support model. Perfusion. 2011;26(3):185-190.
    doi:10.1177/0267659110394712  (retrograde flow at low rpm in Rotaflow, CentriMag, BP-50)
[3] Moscato F, Danieli GA, Schima H. Dynamic modeling and identification of an axial flow
    ventricular assist device. Int J Artif Organs. 2009;32(6):336-343.
    doi:10.1177/039139880903200604  (speed/flow/inertance pump head model structure)
[4] Mosteller RD. Simplified calculation of body-surface area. N Engl J Med.
    1987;317(17):1098. doi:10.1056/NEJM198710223171717

Run from the install bin directory (it loads ./states/StandardMale@0s.json):
    cd <build>/install/bin
    set PYTHONPATH=<build>/install/bin;<build>/install/python
    python <source>/src/python/pulse/study/ECMO_analysis/ECMO_CPB_PumpBehavior.py
"""

import math
import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pandas as pd

from pulse.cdm.engine import SEDataRequest, SEDataRequestManager
from pulse.cdm.extracorporeal_membrane_oxygenation_device import \
    eExtracorporealMembraneOxygenationDevice_CannulationLocation as eCannula
from pulse.cdm.extracorporeal_membrane_oxygenation_device_actions import \
    SEExtracorporealMembraneOxygenationDeviceConfiguration
from pulse.cdm.patient import SEPatient
from pulse.cdm.enums import eSwitch
from pulse.cdm.patient_actions import SECardiovascularMechanicsConfiguration, \
    SECardiovascularMechanicsModification, SEDyspnea
from pulse.cdm.scalars import FrequencyUnit, LengthUnit, MassUnit, PressureUnit, PressurePerVolumeUnit, \
    PressureTimePerVolumeUnit, VolumePerTimePressureUnit, VolumePerTimeUnit, VolumeUnit
from pulse.engine.PulseEngine import PulseEngine, version, git_hash

# ================================================================================================
# CONFIGURATION SETTINGS
# ================================================================================================

OUTPUT_DIR = "./test_results/study/ECMO_CPB_PumpBehavior"
STATE_FILE = "./states/StandardMale@0s.json"

# Phase durations
BASELINE_S = 60
ECMO_STABILIZE_S = 120
SVR_STEP_S = 120
RETROGRADE_STEP_S = 60
ARREST_S = 300
SAMPLE_INTERVAL_S = 0.5

# ECMO settings (sweep gas/membrane values match the ECMO VA validation scenario)
ECMO_PUMP_FLOW = 4.0  # L/min
ECMO_FIO2 = 1.0
ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY = 10.0  # mL/min/mmHg
ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY = 20.0  # mL/min/mmHg
ECMO_SWEEP_GAS_PRESSURE = 500.0  # mmHg
ECMO_SWEEP_GAS_FLOW = 3.0  # L/min

# Diastolic arrest: peak elastance held at the minimum (diastolic) elastance, PulseConfiguration.cpp
LEFT_HEART_DIASTOLIC_ELASTANCE = 0.049  # mmHg/mL
RIGHT_HEART_DIASTOLIC_ELASTANCE = 0.0243  # mmHg/mL
# Driver rate during arrest. Nothing ejects at any rate, but Pulse updates MAP/CO once per driver
# cycle, so a near zero rate would freeze those outputs. A fixed rate also keeps the baroreflex
# from driving the (now meaningless) reported heart rate.
ARREST_DRIVER_RATE = 60.0  # 1/min

# Full CPB flow index [1]
CPB_FLOW_INDEX = 2.4  # L/min/m^2

# SVR multipliers applied with CardiovascularMechanicsModification
SVR_MULTIPLIERS = [1.5, 2.0]

# Negative fixed flow test (C4)
NEGATIVE_PUMP_FLOW = -1.0  # L/min

# External centrifugal pump model
PUMP_A = 40.0  # mmHg/krpm^2
PUMP_C = 4.0  # mmHg/(L/min)^2
PUMP_INERTANCE = 0.22  # mmHg*s^2/mL
RPM_CALIBRATION_GAIN = 0.02  # krpm per (L/min) error per second, used only before SVR steps
RETROGRADE_RPM_FRACTIONS = [0.8, 0.6, 0.4, 0.0]  # fractions of the calibrated speed

# Data requests: (column name, request)
REQUESTS = [
    ("HeartRate_bpm", SEDataRequest.create_physiology_request("HeartRate", unit=FrequencyUnit.Per_min)),
    ("MAP_mmHg", SEDataRequest.create_physiology_request("MeanArterialPressure", unit=PressureUnit.mmHg)),
    ("SAP_mmHg", SEDataRequest.create_physiology_request("SystolicArterialPressure", unit=PressureUnit.mmHg)),
    ("DAP_mmHg", SEDataRequest.create_physiology_request("DiastolicArterialPressure", unit=PressureUnit.mmHg)),
    ("CVP_mmHg", SEDataRequest.create_physiology_request("CentralVenousPressure", unit=PressureUnit.mmHg)),
    ("CardiacOutput_L_per_min", SEDataRequest.create_physiology_request("CardiacOutput", unit=VolumePerTimeUnit.L_Per_min)),
    ("SVR_mmHg_s_per_mL", SEDataRequest.create_physiology_request("SystemicVascularResistance",
                                                                   unit=PressureTimePerVolumeUnit.mmHg_s_Per_mL)),
    ("SaO2", SEDataRequest.create_physiology_request("OxygenSaturation")),
    ("BloodPH", SEDataRequest.create_physiology_request("BloodPH")),
    ("RespirationRate_bpm", SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min)),
    ("BloodVolume_mL", SEDataRequest.create_physiology_request("BloodVolume", unit=VolumeUnit.mL)),
    ("AortaPO2_mmHg", SEDataRequest.create_liquid_compartment_substance_request("Aorta", "Oxygen", "PartialPressure",
                                                                                unit=PressureUnit.mmHg)),
    ("AortaPCO2_mmHg", SEDataRequest.create_liquid_compartment_substance_request("Aorta", "CarbonDioxide",
                                                                                 "PartialPressure",
                                                                                 unit=PressureUnit.mmHg)),
    ("ECMO_BloodFlow_L_per_min", SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
        "BloodFlow", unit=VolumePerTimeUnit.L_Per_min)),
    ("ECMO_DrainagePressure_mmHg", SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
        "DrainagePressure", unit=PressureUnit.mmHg)),
    ("ECMO_InletPressure_mmHg", SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
        "InletPressure", unit=PressureUnit.mmHg)),
    ("ECMO_OutletPressure_mmHg", SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
        "OutletPressure", unit=PressureUnit.mmHg)),
    ("ECMO_O2Contribution_mL_per_min", SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
        "MembraneLungOxygenContribution", unit=VolumePerTimeUnit.mL_Per_min)),
    ("ECMO_PumpInletPressure_mmHg", SEDataRequest.create_liquid_compartment_request(
        "ExtracorporealMembraneOxygenationDeviceInfuser", "Pressure", unit=PressureUnit.mmHg)),
    ("ECMO_PumpOutletPressure_mmHg", SEDataRequest.create_liquid_compartment_request(
        "ExtracorporealMembraneOxygenationDevicePump", "Pressure", unit=PressureUnit.mmHg)),
]
COLUMNS = [name for name, _ in REQUESTS]


# ================================================================================================
# HELPERS
# ================================================================================================

class Simulation:
    """Wraps an engine, its data requests, and a time series log with phase labels."""

    def __init__(self, name):
        self.name = name
        self.failed = False
        self.failed_phase = None
        self.rows = []
        self.phase = "Baseline"
        self.commanded_flow = float("nan")
        self.rpm = float("nan")
        self.pulse = PulseEngine()
        self.pulse.set_log_filename(f"{OUTPUT_DIR}/{name}.log")
        self.pulse.log_to_console(False)
        self.data_mgr = SEDataRequestManager([r for _, r in REQUESTS])
        if not self.pulse.serialize_from_file(STATE_FILE, self.data_mgr):
            raise RuntimeError("Unable to load " + STATE_FILE)
        self.dt_s = self.pulse._dt_s
        self._next_sample_s = 0.0
        self.record()

    def values(self):
        results = self.pulse.pull_data()
        return dict(zip(["Time_s"] + COLUMNS, results))

    def record(self):
        row = self.values()
        row["Phase"] = self.phase
        row["CommandedFlow_L_per_min"] = self.commanded_flow
        row["PumpSpeed_krpm"] = self.rpm
        self.rows.append(row)
        self._next_sample_s = row["Time_s"] + SAMPLE_INTERVAL_S

    def advance(self, duration_s):
        """Advance in sample sized chunks, logging each chunk."""
        if self.failed:
            return False
        n = int(round(duration_s / SAMPLE_INTERVAL_S))
        for _ in range(n):
            if not self.pulse.advance_time_s(SAMPLE_INTERVAL_S):
                self.failed = True
                self.failed_phase = self.phase
                print(f"  [{self.name}] Engine failed during phase '{self.phase}'")
                return False
            self.record()
        return True

    def step(self):
        """Advance a single engine time step, logging at the sample interval."""
        if self.failed:
            return False
        if not self.pulse.advance_time():
            self.failed = True
            self.failed_phase = self.phase
            print(f"  [{self.name}] Engine failed during phase '{self.phase}'")
            return False
        if self.pulse.pull_data()[0] >= self._next_sample_s - 1e-9:
            self.record()
        return True

    def frame(self):
        return pd.DataFrame(self.rows)

    def save(self):
        df = self.frame()
        df.to_csv(f"{OUTPUT_DIR}/{self.name}.csv", index=False)
        return df


def create_ecmo_configuration(pump_flow_L_per_min):
    cfg = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    cfg.set_comment("Central VA: right atrium drainage, ascending aorta return")
    settings = cfg.get_settings()
    settings.set_inlet_location(eCannula.RightAtrium)
    settings.set_outlet_location(eCannula.AscendingAorta)
    settings.get_pump_flow().set_value(pump_flow_L_per_min, VolumePerTimeUnit.L_Per_min)
    settings.get_fraction_of_inspired_oxygen().set_value(ECMO_FIO2)
    settings.get_oxygen_membrane_diffusing_capacity().set_value(
        ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    settings.get_carbon_dioxide_membrane_diffusing_capacity().set_value(
        ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    settings.get_supply_pressure().set_value(ECMO_SWEEP_GAS_PRESSURE, PressureUnit.mmHg)
    settings.get_sweep_gas_flow().set_value(ECMO_SWEEP_GAS_FLOW, VolumePerTimeUnit.L_Per_min)
    settings.set_bag_compound("Blood")
    settings.get_bag_volume().set_value(500, VolumeUnit.mL)
    settings.get_infuser_rate().set_value(0.0, VolumePerTimeUnit.mL_Per_hr)
    return cfg


def set_pump_flow(sim, cfg, flow_L_per_min):
    cfg.get_settings().get_pump_flow().set_value(flow_L_per_min, VolumePerTimeUnit.L_Per_min)
    sim.commanded_flow = flow_L_per_min
    sim.pulse.process_action(cfg)


def create_diastolic_arrest():
    """Hold both ventricles at their diastolic elastance so they never contract."""
    arrest = SECardiovascularMechanicsConfiguration()
    arrest.set_comment("Diastolic arrest (cardioplegia stand-in)")
    mechanics = arrest.get_settings()
    mechanics.set_active(eSwitch.On)
    mechanics.get_heart_rate().set_value(ARREST_DRIVER_RATE, FrequencyUnit.Per_min)
    mechanics.get_left_heart_peak_elastance().set_value(LEFT_HEART_DIASTOLIC_ELASTANCE,
                                                        PressurePerVolumeUnit.mmHg_Per_mL)
    mechanics.get_right_heart_peak_elastance().set_value(RIGHT_HEART_DIASTOLIC_ELASTANCE,
                                                         PressurePerVolumeUnit.mmHg_Per_mL)
    return arrest


def create_apnea():
    """The lungs are not ventilated on CPB."""
    apnea = SEDyspnea()
    apnea.set_comment("No ventilation on bypass")
    apnea.get_tidal_volume_severity().set_value(1.0)
    return apnea


def apply_svr_multiplier(sim, multiplier):
    mod = SECardiovascularMechanicsModification()
    mod.set_comment(f"Systemic resistance multiplier {multiplier}")
    # Incremental applies the change acutely. A non-incremental modification re-stabilizes the
    # engine with the reflexes off and resets the arterial pressure baselines (Controller.cpp),
    # i.e., it defines a new resting patient rather than an acute vasoconstriction.
    mod.set_incremental(True)
    mod.get_modifiers().get_systemic_resistance_multiplier().set_value(multiplier)
    sim.pulse.process_action(mod)


def pump_head_mmHg(krpm, flow_L_per_min):
    return PUMP_A * krpm * krpm - PUMP_C * flow_L_per_min * abs(flow_L_per_min)


def pump_rpm_for(flow_L_per_min, head_mmHg):
    return math.sqrt(max(head_mmHg + PUMP_C * flow_L_per_min * abs(flow_L_per_min), 0.0) / PUMP_A)


class CentrifugalPump:
    """External pump-curve function that updates PumpFlow every engine time step."""

    def __init__(self, sim, cfg, initial_flow_L_per_min):
        self.sim = sim
        self.cfg = cfg
        self.flow_L_per_min = initial_flow_L_per_min
        self.krpm = float("nan")

    def measured_head_mmHg(self):
        v = self.sim.values()
        return v["ECMO_PumpOutletPressure_mmHg"] - v["ECMO_PumpInletPressure_mmHg"]

    def run(self, duration_s, target_flow_L_per_min=None):
        """Run at the current speed. If a target flow is given, slowly trim the speed toward it
        (the way a perfusionist sets the speed knob), otherwise the speed is held fixed."""
        dt = self.sim.dt_s
        for _ in range(int(round(duration_s / dt))):
            head = self.measured_head_mmHg()
            if math.isnan(self.krpm):
                self.krpm = pump_rpm_for(self.flow_L_per_min, head)
            if target_flow_L_per_min is not None:
                self.krpm += RPM_CALIBRATION_GAIN * (target_flow_L_per_min - self.flow_L_per_min) * dt
            # L dQ/dt = H(w, Q) - dP, with Q in mL/s for the inertance units
            dq_mL_per_s = dt / PUMP_INERTANCE * (pump_head_mmHg(self.krpm, self.flow_L_per_min) - head)
            self.flow_L_per_min += dq_mL_per_s * 60.0 / 1000.0
            self.sim.rpm = self.krpm
            set_pump_flow(self.sim, self.cfg, self.flow_L_per_min)
            if not self.sim.step():
                return False
        return True


def phase_mean(df, phase, column, last_s=30.0):
    """Mean of a column over the last part of a phase (to skip the transient)."""
    p = df[df["Phase"] == phase]
    if p.empty:
        return float("nan")
    return p[p["Time_s"] >= p["Time_s"].max() - last_s][column].mean()


def last_svr_phase(df):
    phases = [p for p in df["Phase"].unique() if p.startswith("SVRx")]
    return phases[-1] if phases else "None"


# ================================================================================================
# EXPERIMENTS
# ================================================================================================

def run_fixed_flow():
    """C1, C3, C4: central VA ECMO with the built-in ideal flow source."""
    print("Running fixed flow (ideal flow source) experiment")
    sim = Simulation("FixedFlow")
    sim.advance(BASELINE_S)

    cfg = create_ecmo_configuration(ECMO_PUMP_FLOW)
    sim.phase = "ECMO"
    set_pump_flow(sim, cfg, ECMO_PUMP_FLOW)
    sim.advance(ECMO_STABILIZE_S)

    for m in SVR_MULTIPLIERS:
        sim.phase = f"SVRx{m}"
        apply_svr_multiplier(sim, m)
        sim.advance(SVR_STEP_S)

    apply_svr_multiplier(sim, 1.0)
    sim.phase = "NegativeFlow"
    set_pump_flow(sim, cfg, NEGATIVE_PUMP_FLOW)
    sim.advance(RETROGRADE_STEP_S)

    sim.phase = "Recovery"
    set_pump_flow(sim, cfg, ECMO_PUMP_FLOW)
    sim.advance(RETROGRADE_STEP_S)
    return sim


def run_pump_curve():
    """C5, C6: the same circuit driven by an external centrifugal pump curve."""
    print("Running external centrifugal pump curve experiment")
    sim = Simulation("PumpCurve")
    sim.advance(BASELINE_S)

    cfg = create_ecmo_configuration(ECMO_PUMP_FLOW)
    pump = CentrifugalPump(sim, cfg, ECMO_PUMP_FLOW)
    sim.phase = "ECMO"
    # Trim the speed to deliver the same flow as the fixed flow run, then freeze it
    pump.run(ECMO_STABILIZE_S, target_flow_L_per_min=ECMO_PUMP_FLOW)
    calibrated_krpm = pump.krpm
    print(f"  Calibrated pump speed: {calibrated_krpm * 1000:.0f} rpm")

    for m in SVR_MULTIPLIERS:
        sim.phase = f"SVRx{m}"
        apply_svr_multiplier(sim, m)
        if not pump.run(SVR_STEP_S):
            return sim, calibrated_krpm

    apply_svr_multiplier(sim, 1.0)
    for f in RETROGRADE_RPM_FRACTIONS:
        sim.phase = f"Speed{int(f * 100)}pct"
        pump.krpm = calibrated_krpm * f
        if not pump.run(RETROGRADE_STEP_S):
            break
    return sim, calibrated_krpm


def body_surface_area_m2(sim):
    patient = SEPatient()
    sim.pulse.get_initial_patient(patient)
    h_cm = patient.get_height().get_value(LengthUnit.cm)
    w_kg = patient.get_weight().get_value(MassUnit.kg)
    return math.sqrt(h_cm * w_kg / 3600.0)  # Mosteller [4]


def run_arrest(pump):
    """C2, C5: diastolic arrest as a cardioplegia stand-in, then SVR steps on full flow central VA ECMO.
    pump is None (no ECMO), "fixed" (ideal flow source), or "curve" (external pump curve).
    With the heart arrested, the baroreflex can no longer offset an SVR increase by lowering
    native cardiac output, so the device sees the afterload change, as on full CPB."""
    name = {None: "ArrestNoECMO", "fixed": "ArrestFixedFlow", "curve": "ArrestPumpCurve"}[pump]
    print(f"Running {name} experiment")
    sim = Simulation(name)
    sim.advance(BASELINE_S)
    full_flow = CPB_FLOW_INDEX * body_surface_area_m2(sim)

    arrest = create_diastolic_arrest()
    apnea = create_apnea()

    if pump is None:
        sim.pulse.process_actions([arrest, apnea])
        sim.phase = "Arrest"
        sim.advance(ARREST_S)
        return sim, full_flow, float("nan")

    cfg = create_ecmo_configuration(full_flow)
    sim.phase = "ECMO"
    if pump == "fixed":
        set_pump_flow(sim, cfg, full_flow)
        sim.advance(ECMO_STABILIZE_S)
        sim.pulse.process_actions([arrest, apnea])
        sim.phase = "Arrest"
        sim.advance(ARREST_S)
        for m in SVR_MULTIPLIERS:
            sim.phase = f"SVRx{m}"
            apply_svr_multiplier(sim, m)
            if not sim.advance(SVR_STEP_S):
                break
        return sim, full_flow, float("nan")

    # Trim the speed to full flow through the arrest, then freeze it for the SVR steps
    cpump = CentrifugalPump(sim, cfg, full_flow)
    cpump.run(ECMO_STABILIZE_S, target_flow_L_per_min=full_flow)
    sim.pulse.process_actions([arrest, apnea])
    sim.phase = "Arrest"
    cpump.run(ARREST_S, target_flow_L_per_min=full_flow)
    for m in SVR_MULTIPLIERS:
        sim.phase = f"SVRx{m}"
        apply_svr_multiplier(sim, m)
        if not cpump.run(SVR_STEP_S):
            break
    return sim, full_flow, cpump.krpm



# ================================================================================================
# EVALUATION
# ================================================================================================

def check(results, name, passed, detail):
    results.append({"Check": name, "Result": "PASS" if passed else "FAIL", "Detail": detail})
    print(f"  {name}: {'PASS' if passed else 'FAIL'} - {detail}")


def evaluate(fixed, curve, curve_krpm, bypass_fixed, bypass_curve, bypass_krpm, arrest_ctrl, full_flow):
    print("\n=== Evaluation ===")
    results = []
    f = fixed.frame()
    c = curve.frame()
    a = bypass_fixed.frame()
    bc = bypass_curve.frame()
    ac = arrest_ctrl.frame()
    last = f"SVRx{SVR_MULTIPLIERS[-1]}"

    # C1: central cannulation delivers the set flow
    q = phase_mean(f, "ECMO", "ECMO_BloodFlow_L_per_min")
    check(results, "C1 Central VA delivers PumpFlow", abs(q - ECMO_PUMP_FLOW) < 0.05 * ECMO_PUMP_FLOW,
          f"set {ECMO_PUMP_FLOW:.2f}, measured {q:.2f} L/min")

    # C2: diastolic arrest + full flow ECMO
    co = phase_mean(a, "Arrest", "CardiacOutput_L_per_min")
    map_ecmo = phase_mean(a, "Arrest", "MAP_mmHg")
    sao2 = phase_mean(a, "Arrest", "SaO2")
    pco2 = phase_mean(a, "Arrest", "AortaPCO2_mmHg")
    ph = phase_mean(a, "Arrest", "BloodPH")
    rr = phase_mean(a, "Arrest", "RespirationRate_bpm")
    map_ctrl = phase_mean(ac, "Arrest", "MAP_mmHg")
    sao2_ctrl = phase_mean(ac, "Arrest", "SaO2")
    if bypass_fixed.failed_phase in ("ECMO", "Arrest"):
        check(results, "C2 Diastolic arrest on full flow central VA", False,
              f"engine failed after {a['Time_s'].max():.0f} s")
    else:
        check(results, "C2 Diastolic arrest on full flow central VA",
              co < 0.1 and map_ecmo > 50.0 and sao2 > 0.90,
              f"flow {full_flow:.2f} L/min; last 30 s: native CO {co:.2f} L/min, "
              f"MAP {map_ecmo:.0f} mmHg, SaO2 {sao2:.3f}, PaCO2 {pco2:.1f} mmHg, pH {ph:.2f}, RR {rr:.1f} "
              f"(no ECMO: MAP {map_ctrl:.0f} mmHg, SaO2 {sao2_ctrl:.2f})")

    # C3: ideal flow source ignores afterload, beating heart and full bypass
    q0 = phase_mean(f, "ECMO", "ECMO_BloodFlow_L_per_min")
    q1 = phase_mean(f, last, "ECMO_BloodFlow_L_per_min")
    m0 = phase_mean(f, "ECMO", "MAP_mmHg")
    m1 = phase_mean(f, last, "MAP_mmHg")
    # The full bypass runs may not reach the last SVR step (see C7), so use the last one reached
    a_last = last_svr_phase(a)
    aq0 = phase_mean(a, "Arrest", "ECMO_BloodFlow_L_per_min")
    aq1 = phase_mean(a, a_last, "ECMO_BloodFlow_L_per_min")
    am0 = phase_mean(a, "Arrest", "MAP_mmHg")
    am1 = phase_mean(a, a_last, "MAP_mmHg")
    check(results, "C3 Ideal flow source is afterload insensitive",
          abs(q1 - q0) < 0.01 * abs(q0) and abs(aq1 - aq0) < 0.01 * abs(aq0) and am1 > am0,
          f"beating, {last}: flow {q0:.2f} -> {q1:.2f} L/min, MAP {m0:.0f} -> {m1:.0f}; "
          f"full bypass, {a_last}: flow {aq0:.2f} -> {aq1:.2f} L/min, MAP {am0:.0f} -> {am1:.0f} mmHg")

    # C4: negative PumpFlow
    qn = phase_mean(f, "NegativeFlow", "ECMO_BloodFlow_L_per_min")
    if fixed.failed:
        check(results, "C4 Negative PumpFlow is accepted", False,
              f"engine failed after {f['Time_s'].max():.0f} s")
    else:
        check(results, "C4 Negative PumpFlow is accepted", abs(qn - NEGATIVE_PUMP_FLOW) < 0.05,
              f"set {NEGATIVE_PUMP_FLOW:.2f}, measured {qn:.2f} L/min, "
              f"MAP {phase_mean(f, 'NegativeFlow', 'MAP_mmHg'):.0f} mmHg")

    # C5: pump curve makes flow afterload sensitive on full bypass
    bc_last = last_svr_phase(bc)
    bq0 = phase_mean(bc, "Arrest", "ECMO_BloodFlow_L_per_min")
    bq1 = phase_mean(bc, bc_last, "ECMO_BloodFlow_L_per_min")
    bm0 = phase_mean(bc, "Arrest", "MAP_mmHg")
    bm1 = phase_mean(bc, bc_last, "MAP_mmHg")
    check(results, "C5 Pump curve flow falls with SVR (full bypass)", bq1 < bq0 - 0.1,
          f"{bypass_krpm * 1000:.0f} rpm, {bc_last}: flow {bq0:.2f} -> {bq1:.2f} L/min, "
          f"MAP {bm0:.0f} -> {bm1:.0f} mmHg")

    # C5b: same test with the heart beating, where the baroreflex can buffer MAP
    cq0 = phase_mean(c, "ECMO", "ECMO_BloodFlow_L_per_min")
    cq1 = phase_mean(c, last, "ECMO_BloodFlow_L_per_min")
    cm0 = phase_mean(c, "ECMO", "MAP_mmHg")
    cm1 = phase_mean(c, last, "MAP_mmHg")
    ch0 = phase_mean(c, "ECMO", "HeartRate_bpm")
    ch1 = phase_mean(c, last, "HeartRate_bpm")
    cc0 = phase_mean(c, "ECMO", "CardiacOutput_L_per_min")
    cc1 = phase_mean(c, last, "CardiacOutput_L_per_min")
    check(results, "C5b Pump curve flow falls with SVR (beating heart)", cq1 < cq0 - 0.1,
          f"{curve_krpm * 1000:.0f} rpm, SVR x{SVR_MULTIPLIERS[-1]}: flow {cq0:.2f} -> {cq1:.2f} L/min, "
          f"MAP {cm0:.0f} -> {cm1:.0f} mmHg, HR {ch0:.0f} -> {ch1:.0f}, native CO {cc0:.2f} -> {cc1:.2f} L/min")

    # C6: retrograde flow at low speed
    flows = []
    for frac in RETROGRADE_RPM_FRACTIONS:
        flows.append((frac, phase_mean(c, f"Speed{int(frac * 100)}pct", "ECMO_BloodFlow_L_per_min")))
    check(results, "C6 Pump curve gives retrograde flow at low speed", any(q < 0.0 for _, q in flows),
          ", ".join(f"{curve_krpm * 1000 * frac:.0f} rpm: {q:.2f}" for frac, q in flows) + " L/min")

    # C7: drainage limitation. Nothing in the device limits drainage when venous volume runs out
    # (no line collapse/chatter, no venous reservoir), so watch for the venous side emptying.
    for sim, df in ((bypass_fixed, a), (bypass_curve, bc)):
        if sim.failed:
            p = df[df["Phase"] == sim.failed_phase]
            detail = (f"{sim.name}: engine failed {p['Time_s'].max() - p['Time_s'].min():.0f} s into "
                      f"{sim.failed_phase}; CVP {p['CVP_mmHg'].iloc[0]:.1f} -> {p['CVP_mmHg'].iloc[-1]:.1f} mmHg, "
                      f"drainage {p['ECMO_DrainagePressure_mmHg'].iloc[-1]:.0f} mmHg, "
                      f"flow {p['ECMO_BloodFlow_L_per_min'].iloc[-1]:.2f} L/min (see log for negative VenaCava volume)")
        else:
            detail = f"{sim.name}: completed all SVR steps"
        check(results, "C7 Venous side survives drainage on full bypass", not sim.failed, detail)

    pd.DataFrame(results).to_csv(f"{OUTPUT_DIR}/Evaluation.csv", index=False)
    return results


def shade_phases(ax, df):
    colors = ["#f0f0f0", "#ffffff"]
    for i, (phase, p) in enumerate(df.groupby("Phase", sort=False)):
        ax.axvspan(p["Time_s"].min(), p["Time_s"].max(), color=colors[i % 2], zorder=0)
        if ax.get_subplotspec().is_first_row():
            ax.text(p["Time_s"].mean(), 1.02, phase, transform=ax.get_xaxis_transform(),
                    ha="center", fontsize=7)


def plot_comparison(fixed, curve, filename):
    f = fixed.frame()
    c = curve.frame()
    fig, axs = plt.subplots(5, 1, figsize=(12, 13), sharex=True)
    panels = [("ECMO_BloodFlow_L_per_min", "Device flow (L/min)"),
              ("PumpSpeed_krpm", "Pump speed (krpm)"),
              ("MAP_mmHg", "MAP (mmHg)"),
              ("HeartRate_bpm", "Heart rate (1/min)"),
              ("CardiacOutput_L_per_min", "Native cardiac output (L/min)")]
    for ax, (col, label) in zip(axs, panels):
        shade_phases(ax, c)
        ax.plot(f["Time_s"], f[col], label="Ideal flow source", lw=1)
        ax.plot(c["Time_s"], c[col], label="External pump curve", lw=1)
        ax.set_ylabel(label)
        ax.grid(True, alpha=0.3)
    axs[0].axhline(0.0, color="k", lw=0.5)
    axs[0].legend(loc="lower left")
    axs[-1].set_xlabel("Time (s)")
    fig.tight_layout()
    fig.savefig(f"{OUTPUT_DIR}/{filename}", dpi=150)
    plt.close(fig)


def plot_arrest(arrest, arrest_ctrl):
    a = arrest.frame()
    ac = arrest_ctrl.frame()
    # Align both runs on the time the arrest was applied
    a_t0 = a[a["Phase"] == "Arrest"]["Time_s"].min()
    ac_t0 = ac[ac["Phase"] == "Arrest"]["Time_s"].min()
    fig, axs = plt.subplots(4, 1, figsize=(10, 10), sharex=True)
    panels = [("MAP_mmHg", "MAP (mmHg)"), ("CardiacOutput_L_per_min", "Native CO (L/min)"),
              ("SaO2", "SaO2"), ("AortaPCO2_mmHg", "Aortic PCO2 (mmHg)")]
    for ax, (col, label) in zip(axs, panels):
        ax.plot(a["Time_s"] - a_t0, a[col], label="Central VA ECMO at full flow", lw=1)
        ax.plot(ac["Time_s"] - ac_t0, ac[col], label="No ECMO", lw=1)
        ax.axvline(0.0, color="k", lw=0.5)
        ax.set_ylabel(label)
        ax.grid(True, alpha=0.3)
    axs[0].legend()
    axs[-1].set_xlabel("Time from arrest (s)")
    fig.tight_layout()
    fig.savefig(f"{OUTPUT_DIR}/Arrest.png", dpi=150)
    plt.close(fig)


def Study_ECMO_CPB_PumpBehavior():
    print("Using Pulse Version " + version() + "-" + git_hash())
    os.makedirs(OUTPUT_DIR, exist_ok=True)

    fixed = run_fixed_flow()
    fixed.save()
    curve, curve_krpm = run_pump_curve()
    curve.save()
    bypass_fixed, full_flow, _ = run_arrest("fixed")
    bypass_fixed.save()
    bypass_curve, _, bypass_krpm = run_arrest("curve")
    bypass_curve.save()
    arrest_ctrl, _, _ = run_arrest(None)
    arrest_ctrl.save()

    evaluate(fixed, curve, curve_krpm, bypass_fixed, bypass_curve, bypass_krpm, arrest_ctrl, full_flow)
    plot_comparison(fixed, curve, "BeatingHeart_FixedFlow_vs_PumpCurve.png")
    plot_comparison(bypass_fixed, bypass_curve, "FullBypass_FixedFlow_vs_PumpCurve.png")
    plot_arrest(bypass_fixed, arrest_ctrl)
    print(f"\nResults written to {OUTPUT_DIR}")

if __name__ == "__main__":
    Study_ECMO_CPB_PumpBehavior()
