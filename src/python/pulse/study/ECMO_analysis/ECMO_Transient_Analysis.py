# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

"""
ECMO Transient Analysis Script for Publication

This script simulates the transient physiological response to venovenous ECMO therapy
in a patient with ARDS receiving mechanical ventilation support.
"""

import csv
import os
import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

from pulse.engine.PulseEngine import PulseEngine, version, git_hash
from pulse.cdm.engine import SEDataRequestManager, SEDataRequest, SEAdvanceUntilStable
from pulse.cdm.patient import SEPatient, SEPatientConfiguration, eSex
from pulse.cdm.patient_actions import SEDyspnea, SEIntubation, eIntubationType, \
    SEAcuteRespiratoryDistressSyndromeExacerbation
from pulse.cdm.physiology import eLungCompartment
from pulse.cdm.mechanical_ventilator import eSwitch, eDriverWaveform
from pulse.cdm.mechanical_ventilator_actions import SEMechanicalVentilatorVolumeControl, \
    eMechanicalVentilator_VolumeControlMode
from pulse.cdm.extracorporeal_membrane_oxygenation_device import \
    eExtracorporealMembraneOxygenationDevice_CannulationLocation
from pulse.cdm.extracorporeal_membrane_oxygenation_device_actions import \
    SEExtracorporealMembraneOxygenationDeviceConfiguration
from pulse.cdm.scalars import FrequencyUnit, LengthUnit, MassUnit, PressureUnit, TimeUnit, VolumeUnit, \
    VolumePerTimeUnit, VolumePerTimePressureUnit, AmountPerVolumeUnit

# ================================================================================================
# STUDY MODE SELECTION
# ================================================================================================
# Set these flags to control which studies to run (any combination)
RUN_HEALTHY_PATIENT = True       # Healthy patient with standard plots
RUN_ARDS_SEVERITY_STUDY = True   # Step through ARDS severities (mild, moderate, severe)
RUN_PATIENT_SIZE_STUDY = True    # Step through patient sizes (small woman, standard male, big man)

# ================================================================================================
# ARDS SEVERITY STUDY CONFIGURATION
# ================================================================================================
# ARDS severities to test (applied equally to both lungs)
# These are applied at the first stabilization step
ARDS_SEVERITY_CONFIGS = [
    {"name": "Mild ARDS", "severity": 0.3, "label": "Mild (0.3)"},
    {"name": "Moderate ARDS", "severity": 0.6, "label": "Moderate (0.6)"},
    {"name": "Severe ARDS", "severity": 0.9, "label": "Severe (0.9)"},
]

# ================================================================================================
# PATIENT SIZE STUDY CONFIGURATION
# ================================================================================================
# Patient size configurations - applied before patient initialization
# Height and weight define the patient size; blood volume is determined after initialization
PATIENT_SIZE_CONFIGS = [
    {
        "name": "Small_Woman",
        "sex": eSex.Female,
        "weight_kg": 45.0,      # Very small woman ~99 lbs
        "height_cm": 150.0,     # 4'11"
        "label": "Small Woman"
    },
    {
        "name": "Standard_Male",
        "sex": eSex.Male,
        "weight_kg": 77.0,      # ~170 lbs (matches StandardMale.json)
        "height_cm": 180.0,     # 5'11"
        "label": "Standard Male"
    },
    {
        "name": "Large_Man",
        "sex": eSex.Male,
        "weight_kg": 115.0,     # ~253 lbs (max BMI ~29.3 to stay under 30 limit)
        "height_cm": 198.0,     # 6'6"
        "label": "Large Man"
    },
]

# ================================================================================================
# CONFIGURATION SETTINGS
# ================================================================================================

# Patient Settings
# Creating a new male patient with specified characteristics
PATIENT_NAME = "ECMO_Study_Patient"
PATIENT_SEX = eSex.Male
PATIENT_WEIGHT_KG = 86.0  # kg

# SvO2 Target Settings for Pre-ECMO Stabilization
TARGET_SVO2 = 0.8  # Target SvO2 before starting ECMO
SVO2_CONVERGENCE_TOLERANCE = 0.02  # Acceptable difference from target (2%)
STABILIZATION_STEP_TIME_S = 60 * 10  # Seconds to run between VT adjustments
MAX_STABILIZATION_ITERATIONS = 20  # Maximum adjustment iterations

# Ventilator Settings (Volume Control Mode)
# Settings based on ventilator screen parameters
VENTILATOR_TIDAL_VOLUME = 320.0  # mL - Initial tidal volume (will be adjusted)
VT_MIN = 200.0  # mL - Minimum tidal volume
VT_MAX = 800.0  # mL - Maximum tidal volume
VT_INCREMENT = 25.0  # mL - Increment for each adjustment step
VENTILATOR_FLOW = 60.0  # L/min (inspiratory flow)
INSPIRATORY_PERIOD = 0.9  # s
VENTILATOR_FIO2 = 0.21  # 21% oxygen (room air)
VENTILATOR_PEEP = 5.0  # cmH2O
VENTILATOR_RESP_RATE = 18.0  # breaths/min

# Initial ECMO Settings
#ECMO_INLET_LOCATION = eExtracorporealMembraneOxygenationDevice_CannulationLocation.SuperiorVenaCava
#ECMO_OUTLET_LOCATION = eExtracorporealMembraneOxygenationDevice_CannulationLocation.SuperiorVenaCava
ECMO_INLET_LOCATION = eExtracorporealMembraneOxygenationDevice_CannulationLocation.InferiorVenaCava
ECMO_OUTLET_LOCATION = eExtracorporealMembraneOxygenationDevice_CannulationLocation.RightAtrium
ECMO_SUPPLY_PRESSURE = 0.0  # mmHg
# Diffusing capacity source = Martine Hexamer
ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY = 0.7  # mL/min/mmHg
ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY = 25.0  # mL/min/mmHg

# Simulation Settings
# Final stabilization after VT adjustment converges
STABILIZATION_TIME_MIN = 0  # Minutes of final stabilization before starting ECMO
DATA_LOGGING_INTERVAL_S = 1  # Seconds between data points

# ECMO Sequence Configuration
# Each tuple: (Blood Flow L/min, Sweep Gas Flow L/min, Duration seconds, FiO2 in sweep)
# Sweep gas flow is constant at 0.6 L/min throughout the simulation
# Blood flow changes at specific time points as specified
ECMO_SWEEP_GAS_FLOW = 0.6  # L/min - constant throughout simulation
ECMO_SEQUENCE = [
    # Time t=0s: start ECMO blood flow at 5.0 L/min
    (5.0, ECMO_SWEEP_GAS_FLOW, 225, 1.0),   # t=0 to t=225s
    # Time t=225s: decrease ECMO blood flow to 3.5 L/min
    (3.5, ECMO_SWEEP_GAS_FLOW, 350, 1.0),   # t=225 to t=575s
    # Time t=575s: decrease ECMO blood flow to 2.0 L/min
    (2.0, ECMO_SWEEP_GAS_FLOW, 450, 1.0),   # t=575 to t=1025s
    # Time t=1025s: increase ECMO blood flow to 3.5 L/min
    (3.5, ECMO_SWEEP_GAS_FLOW, 335, 1.0),   # t=1025 to t=1360s
    # Time t=1360s: increase ECMO blood flow to 5.0 L/min
    (5.0, ECMO_SWEEP_GAS_FLOW, 340, 1.0),   # t=1360 to t=1700s
    # Time t=1700s: decrease ECMO blood flow to 3.5 L/min
    (3.5, ECMO_SWEEP_GAS_FLOW, 300, 1.0),   # t=1700 to t=2000s
    # Time t=2000s: decrease ECMO blood flow to 2.0 L/min
    (2.0, ECMO_SWEEP_GAS_FLOW, 500, 1.0),   # t=2000 to t=2500s (end simulation)
]

# Output Settings
OUTPUT_DIR = "./test_results/study/ECMO_Transient"
LOG_FILENAME = "ECMO_Transient_Analysis.log"
CSV_FILENAME = "ECMO_Transient_Analysis.csv"
STABILIZATION_CSV_FILENAME = "ECMO_Transient_Analysis-Stabilization.csv"


def setup_data_requests():
    """
    Define all data requests needed for the analysis.

    Returns:
        tuple: (data_requests list, data_request_indexes dict)
    """
    data_requests = [
        # ===== Mixed Venous (Vena Cava / Right Atrium) =====
        # SvO2 - Mixed venous oxygen saturation
        SEDataRequest.create_liquid_compartment_substance_request(
            "VenaCava", "Oxygen", "Saturation"),
        # PvO2 - Mixed venous partial pressure of oxygen
        SEDataRequest.create_liquid_compartment_substance_request(
            "VenaCava", "Oxygen", "PartialPressure", unit=PressureUnit.mmHg),
        # PvCO2 - Mixed venous partial pressure of carbon dioxide
        SEDataRequest.create_liquid_compartment_substance_request(
            "VenaCava", "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg),
        # Venous bicarbonate
        SEDataRequest.create_liquid_compartment_substance_request(
            "VenaCava", "Bicarbonate", "Molarity", unit=AmountPerVolumeUnit.mmol_Per_L),
        # Venous pH
        SEDataRequest.create_liquid_compartment_request("VenaCava", "PH"),

        # ===== Oxygenator Inlet (Blood entering oxygenator) =====
        # Inlet oxygen saturation
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("InletOxygenSaturation"),
        # Inlet partial pressure of oxygen
        SEDataRequest.create_liquid_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceInletProbe", "Oxygen", "PartialPressure", unit=PressureUnit.mmHg),
        # Inlet partial pressure of carbon dioxide
        SEDataRequest.create_liquid_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceInletProbe", "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg),
        # Inlet bicarbonate
        SEDataRequest.create_liquid_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceInletProbe", "Bicarbonate", "Molarity", unit=AmountPerVolumeUnit.mmol_Per_L),
        # Inlet pH
        SEDataRequest.create_liquid_compartment_request("ExtracorporealMembraneOxygenationDeviceInletProbe", "PH"),

        # ===== Oxygenator Outlet (Blood exiting oxygenator) =====
        # Outlet oxygen saturation
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("OutletOxygenSaturation"),
        # Outlet partial pressure of oxygen
        SEDataRequest.create_liquid_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceOutletProbe", "Oxygen", "PartialPressure", unit=PressureUnit.mmHg),
        # Outlet partial pressure of carbon dioxide
        SEDataRequest.create_liquid_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceOutletProbe", "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg),
        # Outlet bicarbonate
        SEDataRequest.create_liquid_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceOutletProbe", "Bicarbonate", "Molarity", unit=AmountPerVolumeUnit.mmol_Per_L),
        # Outlet pH
        SEDataRequest.create_liquid_compartment_request("ExtracorporealMembraneOxygenationDeviceOutletProbe", "PH"),

        # ===== Arterial (Aorta) =====
        # Arterial oxygen saturation
        SEDataRequest.create_liquid_compartment_substance_request(
            "Aorta", "Oxygen", "Saturation"),
        # Arterial oxygen partial pressure
        SEDataRequest.create_liquid_compartment_substance_request(
            "Aorta", "Oxygen", "PartialPressure", unit=PressureUnit.mmHg),
        # Arterial carbon dioxide partial pressure
        SEDataRequest.create_liquid_compartment_substance_request(
            "Aorta", "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg),
        # Arterial bicarbonate
        SEDataRequest.create_liquid_compartment_substance_request(
            "Aorta", "Bicarbonate", "Molarity", unit=AmountPerVolumeUnit.mmol_Per_L),
        # Arterial pH
        SEDataRequest.create_liquid_compartment_request("Aorta", "PH"),

        # ===== Oxygenator Gas Exhaust =====
        # CO2 volume fraction in exhaust gas (can convert to partial pressure using total pressure)
        SEDataRequest.create_gas_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceOxygenatorGas", "CarbonDioxide", "VolumeFraction"),
        # CO2 partial pressure in exhaust gas
        SEDataRequest.create_gas_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceOxygenatorGas", "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg),

        # ===== ECMO Device Parameters =====
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
            "BloodFlow", unit=VolumePerTimeUnit.L_Per_min),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
            "SweepGasFlow", unit=VolumePerTimeUnit.L_Per_min),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
            "MembraneLungOxygenContribution", unit=VolumePerTimeUnit.mL_Per_min),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
            "MembraneLungCarbonDioxideContribution", unit=VolumePerTimeUnit.mL_Per_min),

        # ===== Additional Vitals =====
        SEDataRequest.create_physiology_request("HeartRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("OxygenSaturation"),  # SpO2
        SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("MeanArterialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("TidalVolume", unit=VolumeUnit.mL),
    ]

    # Index mapping (0 is always Time in results array)
    data_request_indexes = {
        'SvO2': 1,
        'PvO2': 2,
        'PvCO2': 3,
        'VenousBicarb': 4,
        'VenousPH': 5,
        'InletSO2': 6,
        'InletPO2': 7,
        'InletPCO2': 8,
        'InletBicarb': 9,
        'InletPH': 10,
        'OutletSO2': 11,
        'OutletPO2': 12,
        'OutletPCO2': 13,
        'OutletBicarb': 14,
        'OutletPH': 15,
        'SaO2': 16,
        'PaO2': 17,
        'PaCO2': 18,
        'ArterialBicarb': 19,
        'ArterialPH': 20,
        'ExhaustCO2Frac': 21,
        'ExhaustCO2': 22,
        'ECMOBloodFlow': 23,
        'SweepGasFlow': 24,
        'VO2_ECMO': 25,
        'VCO2_ECMO': 26,
        'HR': 27,
        'SpO2': 28,
        'RR': 29,
        'MAP': 30,
        'Vt': 31,
    }

    return data_requests, data_request_indexes


def adjust_vt_for_target_svo2(pulse, ventilator, current_vt, target_svo2, current_svo2):
    """
    Adjusts the tidal volume to achieve target SvO2.

    Logic:
    - If SvO2 is too HIGH (above target), DECREASE VT (less ventilation = less O2)
    - If SvO2 is too LOW (below target), INCREASE VT (more ventilation = more O2)

    Args:
        pulse: The Pulse engine instance
        ventilator: The ventilator action object
        current_vt: Current tidal volume (mL)
        target_svo2: Target SvO2 value (e.g., 0.78 for 78%)
        current_svo2: Current SvO2 value

    Returns:
        tuple: (new_vt, convergence_achieved)
    """
    # Calculate the error (difference from target)
    error = target_svo2 - current_svo2

    # Check if we're already within acceptable range
    if abs(error) <= SVO2_CONVERGENCE_TOLERANCE:
        print(f"  SvO2 at {current_svo2*100:.1f}% is within tolerance of target {target_svo2*100:.1f}%")
        return current_vt, True

    # Determine direction of adjustment
    # - If SvO2 too HIGH -> decrease VT (less ventilation = less O2 delivery)
    # - If SvO2 too LOW -> increase VT (more ventilation = more O2 delivery)
    if error < 0:  # SvO2 is too high, need to decrease VT
        new_vt = max(current_vt - VT_INCREMENT, VT_MIN)
        direction = "decreased"
    else:  # SvO2 is too low, need to increase VT
        new_vt = min(current_vt + VT_INCREMENT, VT_MAX)
        direction = "increased"

    # Apply the new tidal volume
    if new_vt != current_vt:
        ventilator.get_tidal_volume().set_value(new_vt, VolumeUnit.mL)
        pulse.process_action(ventilator)
        print(f"  Tidal volume {direction} from {current_vt:.0f} mL to {new_vt:.0f} mL")
    else:
        # We've hit the min/max limits
        if error < 0 and current_vt < VT_MIN:
            print(f"  WARNING: Cannot decrease VT below minimum {VT_MIN} mL")
        elif error > 0 and current_vt > VT_MAX:
            print(f"  WARNING: Cannot increase VT beyond maximum {VT_MAX} mL")

    # Check if we've reached the limits of adjustment
    convergence_achieved = (new_vt == current_vt and
                           new_vt in [VT_MIN, VT_MAX])

    return new_vt, convergence_achieved


def run_ecmo_transient_simulation(patient_size_config=None, ards_severity=None, output_prefix=""):
    """
    Run the ECMO transient analysis simulation.

    Args:
        patient_size_config: Optional dict with patient size configuration
                            {"name": str, "sex": eSex, "weight_kg": float, "height_cm": float, "label": str}
        ards_severity: Optional float (0.0-1.0) for ARDS severity to apply at first stabilization
        output_prefix: String prefix for output files (e.g., "ARDS_Mild_")

    Returns:
        dict with keys: 'csv_path', 'stabilization_csv_path', 'blood_volume_mL', 'label'
        or None if simulation fails
    """
    print(f"Using Pulse Version {version()}-{git_hash()}")

    # Create output directory
    os.makedirs(OUTPUT_DIR, exist_ok=True)

    # Determine output filenames based on prefix
    log_filename = f"{output_prefix}{LOG_FILENAME}" if output_prefix else LOG_FILENAME
    csv_filename = f"{output_prefix}{CSV_FILENAME}" if output_prefix else CSV_FILENAME
    stab_csv_filename = f"{output_prefix}{STABILIZATION_CSV_FILENAME}" if output_prefix else STABILIZATION_CSV_FILENAME

    # Initialize engine
    pulse = PulseEngine()
    pulse.set_log_filename(os.path.join(OUTPUT_DIR, log_filename))
    pulse.log_to_console(True)

    # Setup data requests
    data_requests, idx = setup_data_requests()
    data_req_mgr = SEDataRequestManager(data_requests)
    csv_path = os.path.join(OUTPUT_DIR, csv_filename)
    # Store stabilization outputs for debugging
    stabilization_csv_path = os.path.join(OUTPUT_DIR, stab_csv_filename)
    data_req_mgr.set_results_filename(stabilization_csv_path)  # Must be set before initialize_engine

    # Determine patient settings
    if patient_size_config is not None:
        patient_name = patient_size_config["name"]
        patient_sex = patient_size_config["sex"]
        patient_weight_kg = patient_size_config["weight_kg"]
        patient_height_cm = patient_size_config.get("height_cm")
        label = patient_size_config.get("label", patient_name)
    else:
        patient_name = PATIENT_NAME
        patient_sex = PATIENT_SEX
        patient_weight_kg = PATIENT_WEIGHT_KG
        patient_height_cm = None  # Use Pulse default
        label = "Healthy"

    # Create a new patient with specified characteristics
    print("\n=== Creating New Patient ===")
    print(f"  Name: {patient_name}")
    print(f"  Sex: {patient_sex}")
    print(f"  Weight: {patient_weight_kg} kg")
    if patient_height_cm:
        print(f"  Height: {patient_height_cm} cm")

    # Setup patient configuration
    patient_config = SEPatientConfiguration()
    patient_config.set_data_root_dir("./")

    # Configure patient properties
    patient = patient_config.get_patient()
    patient.set_name(patient_name)
    patient.set_sex(patient_sex)
    patient.get_weight().set_value(patient_weight_kg, MassUnit.kg)
    if patient_height_cm:
        patient.get_height().set_value(patient_height_cm, LengthUnit.cm)

    # Initialize engine with patient configuration (this will stabilize the patient)
    print("\n=== Initializing and Stabilizing Patient ===")
    if not pulse.initialize_engine(patient_config, data_req_mgr):
        print("Unable to initialize engine with patient configuration")
        return None

    # Get the stabilized patient info and blood volume
    initial_patient = SEPatient()
    pulse.get_initial_patient(initial_patient)
    blood_volume_mL = None
    if initial_patient.has_blood_volume_baseline():
        blood_volume_mL = initial_patient.get_blood_volume_baseline().get_value(VolumeUnit.mL)
        print(f"  Blood Volume: {blood_volume_mL:.0f} mL")
    print(f"\n=== Patient Stabilized ===")

    # Get initial data
    results = pulse.pull_data()
    data_req_mgr.to_console(results)

    # Apply apnea (patient cannot breathe spontaneously)
    dyspnea = SEDyspnea()
    dyspnea.get_tidal_volume_severity().set_value(1.0)
    pulse.process_action(dyspnea)

    # ===== Setup Mechanical Ventilator (Volume Control Mode) =====
    print("\n=== Setting Up Mechanical Ventilator (Volume Control) ===")
    print(f"  Tidal Volume: {VENTILATOR_TIDAL_VOLUME} mL")
    print(f"  Respiratory Rate: {VENTILATOR_RESP_RATE} breaths/min")
    print(f"  FiO2: {VENTILATOR_FIO2 * 100:.0f}%")
    print(f"  PEEP: {VENTILATOR_PEEP} cmH2O")

    # Intubate patient
    intubation = SEIntubation()
    intubation.set_type(eIntubationType.Tracheal)
    pulse.process_action(intubation)

    # Configure ventilator - Volume Control Mode
    ventilator = SEMechanicalVentilatorVolumeControl()
    ventilator.set_connection(eSwitch.On)
    ventilator.set_mode(eMechanicalVentilator_VolumeControlMode.ContinuousMandatoryVentilation)
    ventilator.set_inspiration_waveform(eDriverWaveform.Square)
    ventilator.get_inspiratory_period().set_value(INSPIRATORY_PERIOD, TimeUnit.s)
    ventilator.get_flow().set_value(VENTILATOR_FLOW, VolumePerTimeUnit.L_Per_min)
    ventilator.get_tidal_volume().set_value(VENTILATOR_TIDAL_VOLUME, VolumeUnit.mL)
    ventilator.get_fraction_inspired_oxygen().set_value(VENTILATOR_FIO2)
    ventilator.get_positive_end_expired_pressure().set_value(VENTILATOR_PEEP, PressureUnit.cmH2O)
    ventilator.get_respiration_rate().set_value(VENTILATOR_RESP_RATE, FrequencyUnit.Per_min)
    pulse.process_action(ventilator)

    # ===== Initialize ECMO with first/low settings from the sequence =====
    # Use the first settings from ECMO_SEQUENCE for stabilization phase
    initial_blood_flow = ECMO_SEQUENCE[0][0]
    initial_sweep_flow = ECMO_SEQUENCE[0][1]
    initial_fio2 = ECMO_SEQUENCE[0][3]
    print(f"\n=== Initializing ECMO Device (Blood Flow: {initial_blood_flow} L/min, Sweep: {initial_sweep_flow} L/min) ===")
    ecmo_config = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    ecmo_settings = ecmo_config.get_settings()
    ecmo_settings.set_inlet_location(ECMO_INLET_LOCATION)
    ecmo_settings.set_outlet_location(ECMO_OUTLET_LOCATION)
    ecmo_settings.get_pump_flow().set_value(initial_blood_flow, VolumePerTimeUnit.L_Per_min)
    ecmo_settings.get_fraction_of_inspired_oxygen().set_value(initial_fio2)
    ecmo_settings.get_oxygen_membrane_diffusing_capacity().set_value(
        ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_carbon_dioxide_membrane_diffusing_capacity().set_value(
        ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_supply_pressure().set_value(ECMO_SUPPLY_PRESSURE, PressureUnit.mmHg)
    ecmo_settings.get_sweep_gas_flow().set_value(initial_sweep_flow, VolumePerTimeUnit.L_Per_min)
    pulse.process_action(ecmo_config)

    # ===== Apply ARDS Exacerbation if specified =====
    if ards_severity is not None and ards_severity > 0:
        print(f"\n=== Applying ARDS Exacerbation (Severity: {ards_severity}) ===")
        ards_exacerbation = SEAcuteRespiratoryDistressSyndromeExacerbation()
        ards_exacerbation.get_severity(eLungCompartment.LeftLung).set_value(ards_severity)
        ards_exacerbation.get_severity(eLungCompartment.RightLung).set_value(ards_severity)
        pulse.process_action(ards_exacerbation)

    # ===== Initialize by advancing until stable =====
    print("  Advancing until stable...")
    adv_stable = SEAdvanceUntilStable()
    pulse.process_action(adv_stable)

    # ===== Stabilization Period with VT Adjustment =====
    # Iteratively adjust tidal volume until SvO2 stabilizes near the target value
    current_vt = VENTILATOR_TIDAL_VOLUME
    print(f"\n=== Stabilizing Patient to Target SvO2 = {TARGET_SVO2*100:.0f}% ===")
    print(f"  Initial Tidal Volume: {current_vt:.0f} mL")
    print(f"  Convergence Tolerance: +/-{SVO2_CONVERGENCE_TOLERANCE*100:.0f}%")
    print(f"  Max Iterations: {MAX_STABILIZATION_ITERATIONS}")

    # Initial stabilization period to let the system settle
    print(f"\n  Running initial stabilization ({STABILIZATION_STEP_TIME_S}s)...")
    pulse.advance_time_s(STABILIZATION_STEP_TIME_S)
    results = pulse.pull_data()
    current_svo2 = results[idx['SvO2']]
    print(f"  Initial SvO2: {current_svo2*100:.1f}%")

    # Iteratively adjust tidal volume to reach target SvO2
    convergence_achieved = False
    for iteration in range(MAX_STABILIZATION_ITERATIONS):
        print(f"\n  --- Iteration {iteration + 1}/{MAX_STABILIZATION_ITERATIONS} ---")
        print(f"  Current SvO2: {current_svo2*100:.1f}%, Target: {TARGET_SVO2*100:.0f}%, "
              f"Tidal Volume: {current_vt:.0f} mL")

        # Check for convergence and adjust VT if needed
        current_vt, convergence_achieved = adjust_vt_for_target_svo2(
            pulse, ventilator, current_vt, TARGET_SVO2, current_svo2
        )

        if convergence_achieved:
            print(f"\n  *** Convergence achieved at SvO2 = {current_svo2*100:.1f}% ***")
            break

        # Run simulation to allow system to respond to VT change
        pulse.advance_time_s(STABILIZATION_STEP_TIME_S)
        results = pulse.pull_data()
        current_svo2 = results[idx['SvO2']]

    if not convergence_achieved:
        print(f"\n  WARNING: Did not converge after {MAX_STABILIZATION_ITERATIONS} iterations")
        print(f"  Final SvO2: {current_svo2*100:.1f}%, Final Tidal Volume: {current_vt:.0f} mL")

    # Final stabilization period
    print(f"\n  Running final stabilization period ({STABILIZATION_TIME_MIN} minutes)...")
    pulse.advance_time_s(STABILIZATION_TIME_MIN * 60)
    results = pulse.pull_data()

    print("\n--- Post-Stabilization Values (Pre-ECMO) ---")
    print(f"  Final Tidal Volume: {current_vt:.0f} mL")
    print(f"  SvO2: {results[idx['SvO2']]*100:.1f}%")
    data_req_mgr.to_console(results)

    # ===== Run ECMO Sequence with Data Recording =====
    # Manually write CSV for ECMO sequence
    print("\n=== Starting ECMO Transient Analysis Sequence ===")
    print(f"Recording data to: {csv_path}")
    print(f"Recording data every {DATA_LOGGING_INTERVAL_S} second(s)")

    # Calculate expected total duration for verification
    expected_duration = sum(seq[2] for seq in ECMO_SEQUENCE)
    print(f"Expected total ECMO sequence duration: {expected_duration}s")

    # Open CSV file for manual writing (using context manager for safety)
    with open(csv_path, 'w', newline='') as csv_file:
        csv_writer = csv.writer(csv_file)

        # Write header row using data request string representations
        header = ['Time(s)']
        for dr in data_requests:
            header.append(str(dr))  # SEDataRequest.__repr__ generates the column name
        csv_writer.writerow(header)

        total_time = 0

        for seq_num, (blood_flow, sweep_flow, duration, fio2) in enumerate(ECMO_SEQUENCE, 1):
            print(f"\n--- Sequence {seq_num}/{len(ECMO_SEQUENCE)}: Blood Flow = {blood_flow} L/min, "
                  f"Sweep = {sweep_flow} L/min, Duration = {duration}s ---")

            # Update ECMO settings
            ecmo_settings.get_pump_flow().set_value(blood_flow, VolumePerTimeUnit.L_Per_min)
            ecmo_settings.get_sweep_gas_flow().set_value(sweep_flow, VolumePerTimeUnit.L_Per_min)
            ecmo_settings.get_fraction_of_inspired_oxygen().set_value(fio2)
            pulse.process_action(ecmo_config)

            # Run for the specified duration, logging data at intervals
            elapsed = 0
            while elapsed < duration:
                pulse.advance_time_s(DATA_LOGGING_INTERVAL_S)
                elapsed += DATA_LOGGING_INTERVAL_S
                total_time += DATA_LOGGING_INTERVAL_S

                # Pull data and write to CSV manually
                results = pulse.pull_data()
                csv_writer.writerow(results)

                # Print progress every 60 seconds
                if elapsed % 60 == 0:
                    print(f"  Time: {total_time}s | SvO2: {results[idx['SvO2']]*100:.1f}% | "
                          f"PaO2: {results[idx['PaO2']]:.1f} mmHg | "
                          f"PaCO2: {results[idx['PaCO2']]:.1f} mmHg | "
                          f"pH: {results[idx['ArterialPH']]:.2f}")

            # Flush after each sequence to ensure data is written
            csv_file.flush()

    print(f"\n=== Simulation Complete ===")
    print(f"Total simulation time: {total_time} seconds")
    print(f"Data saved to: {csv_path}")

    # Final data pull
    results = pulse.pull_data()
    print("\n--- Final Values ---")
    data_req_mgr.to_console(results)

    # Clean up
    pulse.clear()

    # Note: Stabilization CSV kept for debugging at: stabilization_csv_path
    print(f"Stabilization data saved to: {stabilization_csv_path}")

    return {
        'csv_path': csv_path,
        'stabilization_csv_path': stabilization_csv_path,
        'blood_volume_mL': blood_volume_mL,
        'label': label
    }


def generate_plots(csv_path, filename_prefix="", skip_transient=True):
    """
    Generate plots from the simulation CSV data.

    Plots:
        1. All O2 Saturations (SvO2, Inlet SO2, Outlet SO2, SaO2)
        2. All O2 Partial Pressures (PvO2, Inlet PO2, Outlet PO2, PaO2)
        3. All CO2 Partial Pressures (PvCO2, Inlet PCO2, Outlet PCO2, PaCO2, Exhaust PCO2)
        4. All pH (Venous, Inlet, Outlet, Arterial)
        5. All Bicarbonates (Venous, Inlet, Outlet, Arterial)
        6. ECMO Settings (Blood Flow, Sweep Flow)

    Args:
        csv_path: Path to the CSV file with simulation results
        filename_prefix: Prefix to add to output filenames (e.g., "Stabilization_")
        skip_transient: Whether to skip initial transient period for y-axis limits
    """
    print(f"\n=== Generating Plots from {csv_path} ===")

    # Load data (use low_memory=False to avoid mixed type warnings)
    # Note: CSV only contains ECMO sequence data (stabilization is not recorded)
    df = pd.read_csv(csv_path, low_memory=False)

    # Reset time to start from 0 (simulation time includes stabilization period)
    start_time = df['Time(s)'].iloc[0]
    df['Time(s)'] = df['Time(s)'] - start_time
    time = df['Time(s)']

    print(f"Loaded {len(df)} data points from ECMO sequence (time offset: {start_time:.0f}s).")

    # Convert all numeric columns to proper numeric types (handles mixed types from ECMO probes)
    for col in df.columns:
        if col != 'Time(s)':
            df[col] = pd.to_numeric(df[col], errors='coerce')

    # Create figure directory
    fig_dir = os.path.dirname(csv_path)

    # Define column name mappings (Pulse CSV format)
    col_map = {
        # Mixed Venous
        'SvO2': 'VenaCava-Oxygen-Saturation',
        'PvO2': 'VenaCava-Oxygen-PartialPressure(mmHg)',
        'PvCO2': 'VenaCava-CarbonDioxide-PartialPressure(mmHg)',
        'VenousBicarb': 'VenaCava-Bicarbonate-Molarity(mmol/L)',
        'VenousPH': 'VenaCava-PH',
        # Oxygenator Inlet
        'InletSO2': 'ExtracorporealMembraneOxygenationDevice-InletOxygenSaturation',
        'InletPO2': 'ExtracorporealMembraneOxygenationDeviceInletProbe-Oxygen-PartialPressure(mmHg)',
        'InletPCO2': 'ExtracorporealMembraneOxygenationDeviceInletProbe-CarbonDioxide-PartialPressure(mmHg)',
        'InletBicarb': 'ExtracorporealMembraneOxygenationDeviceInletProbe-Bicarbonate-Molarity(mmol/L)',
        'InletPH': 'ExtracorporealMembraneOxygenationDeviceInletProbe-PH',
        # Oxygenator Outlet
        'OutletSO2': 'ExtracorporealMembraneOxygenationDevice-OutletOxygenSaturation',
        'OutletPO2': 'ExtracorporealMembraneOxygenationDeviceOutletProbe-Oxygen-PartialPressure(mmHg)',
        'OutletPCO2': 'ExtracorporealMembraneOxygenationDeviceOutletProbe-CarbonDioxide-PartialPressure(mmHg)',
        'OutletBicarb': 'ExtracorporealMembraneOxygenationDeviceOutletProbe-Bicarbonate-Molarity(mmol/L)',
        'OutletPH': 'ExtracorporealMembraneOxygenationDeviceOutletProbe-PH',
        # Arterial
        'SaO2': 'Aorta-Oxygen-Saturation',
        'PaO2': 'Aorta-Oxygen-PartialPressure(mmHg)',
        'PaCO2': 'Aorta-CarbonDioxide-PartialPressure(mmHg)',
        'ArterialBicarb': 'Aorta-Bicarbonate-Molarity(mmol/L)',
        'ArterialPH': 'Aorta-PH',
        # Exhaust Gas
        'ExhaustCO2Frac': 'ExtracorporealMembraneOxygenationDeviceOxygenatorGas-CarbonDioxide-VolumeFraction',
        'ExhaustCO2': 'ExtracorporealMembraneOxygenationDeviceOxygenatorGas-CarbonDioxide-PartialPressure(mmHg)',
        # ECMO Settings
        'BloodFlow': 'ExtracorporealMembraneOxygenationDevice-BloodFlow(L/min)',
        'SweepFlow': 'ExtracorporealMembraneOxygenationDevice-SweepGasFlow(L/min)',
        # Vitals
        'HR': 'HeartRate(1/min)',
        'MAP': 'MeanArterialPressure(mmHg)',
        'RR': 'RespirationRate(1/min)',
        'Vt': 'TidalVolume(mL)',
    }

    # Helper to safely get column data (ensures numeric type)
    def get_col(key):
        col_name = col_map.get(key, key)
        if col_name in df.columns:
            data = pd.to_numeric(df[col_name], errors='coerce')
            # Return None if all values are NaN
            if data.isna().all():
                print(f"Warning: Column '{col_name}' contains no valid numeric data")
                return None
            return data
        print(f"Warning: Column '{col_name}' not found in data")
        return None

    # Define colors for consistent use across plots
    colors = {
        'venous': 'blue',
        'inlet': 'green',
        'outlet': 'red',
        'arterial': 'purple',
        'exhaust': 'brown',
        'blood_flow': 'blue',
        'sweep_flow': 'orange',
    }

    # Time to skip for axis limit calculation (seconds) - excludes initial ECMO startup transients
    TRANSIENT_SKIP_TIME = 30 if skip_transient else 0  # Skip first 30 seconds of data for y-axis limits

    def get_robust_ylim(data_series_list, margin_fraction=0.1, percentile_low=1, percentile_high=99):
        """
        Calculate robust y-axis limits from multiple data series, excluding initial transients.

        Args:
            data_series_list: List of pandas Series (can include None values)
            margin_fraction: Fraction of range to add as margin (default 10%)
            percentile_low: Lower percentile for robust min (default 1st)
            percentile_high: Upper percentile for robust max (default 99th)

        Returns:
            tuple: (ymin, ymax) or None if no valid data
        """
        # Filter out None series and get data after transient period
        valid_data = []
        for series in data_series_list:
            if series is not None:
                # Skip initial transient period if configured
                if TRANSIENT_SKIP_TIME > 0:
                    mask = time >= TRANSIENT_SKIP_TIME
                    filtered = series[mask].dropna()
                else:
                    filtered = series.dropna()
                if len(filtered) > 0:
                    valid_data.append(filtered)

        if not valid_data:
            return None

        # Combine all valid data
        combined = pd.concat(valid_data)

        # Calculate percentile-based limits
        ymin = np.percentile(combined, percentile_low)
        ymax = np.percentile(combined, percentile_high)

        # Add margin
        data_range = ymax - ymin
        if data_range > 0:
            margin = data_range * margin_fraction
            ymin -= margin
            ymax += margin
        else:
            # If range is 0, add small absolute margin
            ymin -= 0.1
            ymax += 0.1

        return (ymin, ymax)

    # Title prefix for plots
    title_prefix = filename_prefix.replace('_', ' ').strip() + ' - ' if filename_prefix else ''

    # ========== Plot 1: All O2 Saturations ==========
    fig1, ax1 = plt.subplots(figsize=(14, 6))
    fig1.suptitle(f'{title_prefix}Oxygen Saturations', fontsize=14, fontweight='bold')

    svo2 = get_col('SvO2')
    inlet_so2 = get_col('InletSO2')
    outlet_so2 = get_col('OutletSO2')
    sao2 = get_col('SaO2')

    if svo2 is not None:
        ax1.plot(time, svo2 * 100, color=colors['venous'], linewidth=1.5, label='SvO2 (Mixed Venous)')
    if inlet_so2 is not None:
        ax1.plot(time, inlet_so2 * 100, color=colors['inlet'], linewidth=1.5, label='Inlet SO2 (ECMO)')
    if outlet_so2 is not None:
        ax1.plot(time, outlet_so2 * 100, color=colors['outlet'], linewidth=1.5, label='Outlet SO2 (ECMO)')
    if sao2 is not None:
        ax1.plot(time, sao2 * 100, color=colors['arterial'], linewidth=1.5, label='SaO2 (Arterial)')

    ax1.set_ylabel('Oxygen Saturation (%)', fontsize=11)
    ax1.set_xlabel('Time (s)', fontsize=11)
    # Scale saturation data to percentage for limit calculation
    sat_data_pct = [s * 100 if s is not None else None for s in [svo2, inlet_so2, outlet_so2, sao2]]
    ylim = get_robust_ylim(sat_data_pct)
    if ylim:
        ax1.set_ylim(ylim)
    ax1.legend(loc='center left', bbox_to_anchor=(1.02, 0.5))
    ax1.grid(True, alpha=0.3)

    plt.tight_layout()
    fig1.savefig(os.path.join(fig_dir, f'{filename_prefix}Plot1_O2_Saturations.png'), dpi=300, bbox_inches='tight')
    print(f"Saved {filename_prefix}Plot 1: O2 Saturations")

    # ========== Plot 2: All O2 Partial Pressures ==========
    fig2, ax2 = plt.subplots(figsize=(14, 6))
    fig2.suptitle(f'{title_prefix}Oxygen Partial Pressures', fontsize=14, fontweight='bold')

    pvo2 = get_col('PvO2')
    inlet_po2 = get_col('InletPO2')
    outlet_po2 = get_col('OutletPO2')
    pao2 = get_col('PaO2')

    if pvo2 is not None:
        ax2.plot(time, pvo2, color=colors['venous'], linewidth=1.5, label='PvO2 (Mixed Venous)')
    if inlet_po2 is not None:
        ax2.plot(time, inlet_po2, color=colors['inlet'], linewidth=1.5, label='Inlet PO2 (ECMO)')
    if outlet_po2 is not None:
        ax2.plot(time, outlet_po2, color=colors['outlet'], linewidth=1.5, label='Outlet PO2 (ECMO)')
    if pao2 is not None:
        ax2.plot(time, pao2, color=colors['arterial'], linewidth=1.5, label='PaO2 (Arterial)')

    ax2.set_ylabel('PO2 (mmHg)', fontsize=11)
    ax2.set_xlabel('Time (s)', fontsize=11)
    ylim = get_robust_ylim([pvo2, inlet_po2, outlet_po2, pao2])
    if ylim:
        ax2.set_ylim(ylim)
    ax2.legend(loc='center left', bbox_to_anchor=(1.02, 0.5))
    ax2.grid(True, alpha=0.3)

    plt.tight_layout()
    fig2.savefig(os.path.join(fig_dir, f'{filename_prefix}Plot2_O2_PartialPressures.png'), dpi=300, bbox_inches='tight')
    print(f"Saved {filename_prefix}Plot 2: O2 Partial Pressures")

    # ========== Plot 3: All CO2 Partial Pressures ==========
    fig3, ax3 = plt.subplots(figsize=(14, 6))
    fig3.suptitle(f'{title_prefix}Carbon Dioxide Partial Pressures', fontsize=14, fontweight='bold')

    pvco2 = get_col('PvCO2')
    inlet_pco2 = get_col('InletPCO2')
    outlet_pco2 = get_col('OutletPCO2')
    paco2 = get_col('PaCO2')
    exhaust_co2 = get_col('ExhaustCO2')

    if pvco2 is not None:
        ax3.plot(time, pvco2, color=colors['venous'], linewidth=1.5, label='PvCO2 (Mixed Venous)')
    if inlet_pco2 is not None:
        ax3.plot(time, inlet_pco2, color=colors['inlet'], linewidth=1.5, label='Inlet PCO2 (ECMO)')
    if outlet_pco2 is not None:
        ax3.plot(time, outlet_pco2, color=colors['outlet'], linewidth=1.5, label='Outlet PCO2 (ECMO)')
    if paco2 is not None:
        ax3.plot(time, paco2, color=colors['arterial'], linewidth=1.5, label='PaCO2 (Arterial)')
    if exhaust_co2 is not None:
        ax3.plot(time, exhaust_co2, color=colors['exhaust'], linewidth=1.5, label='Exhaust PCO2 (Gas)')

    ax3.set_ylabel('PCO2 (mmHg)', fontsize=11)
    ax3.set_xlabel('Time (s)', fontsize=11)
    ylim = get_robust_ylim([pvco2, inlet_pco2, outlet_pco2, paco2, exhaust_co2])
    if ylim:
        ax3.set_ylim(ylim)
    ax3.legend(loc='center left', bbox_to_anchor=(1.02, 0.5))
    ax3.grid(True, alpha=0.3)

    plt.tight_layout()
    fig3.savefig(os.path.join(fig_dir, f'{filename_prefix}Plot3_CO2_PartialPressures.png'), dpi=300, bbox_inches='tight')
    print(f"Saved {filename_prefix}Plot 3: CO2 Partial Pressures")

    # ========== Plot 4: All pH values ==========
    fig4, ax4 = plt.subplots(figsize=(14, 6))
    fig4.suptitle(f'{title_prefix}Blood pH by Compartment', fontsize=14, fontweight='bold')

    venous_ph = get_col('VenousPH')
    inlet_ph = get_col('InletPH')
    outlet_ph = get_col('OutletPH')
    arterial_ph = get_col('ArterialPH')

    if venous_ph is not None:
        ax4.plot(time, venous_ph, color=colors['venous'], linewidth=1.5, label='Venous pH (Vena Cava)')
    if inlet_ph is not None:
        ax4.plot(time, inlet_ph, color=colors['inlet'], linewidth=1.5, label='Inlet pH (ECMO)')
    if outlet_ph is not None:
        ax4.plot(time, outlet_ph, color=colors['outlet'], linewidth=1.5, label='Outlet pH (ECMO)')
    if arterial_ph is not None:
        ax4.plot(time, arterial_ph, color=colors['arterial'], linewidth=1.5, label='Arterial pH (Aorta)')

    ax4.set_ylabel('pH', fontsize=11)
    ax4.set_xlabel('Time (s)', fontsize=11)
    ylim = get_robust_ylim([venous_ph, inlet_ph, outlet_ph, arterial_ph])
    if ylim:
        ax4.set_ylim(ylim)
    ax4.legend(loc='center left', bbox_to_anchor=(1.02, 0.5))
    ax4.grid(True, alpha=0.3)

    plt.tight_layout()
    fig4.savefig(os.path.join(fig_dir, f'{filename_prefix}Plot4_pH.png'), dpi=300, bbox_inches='tight')
    print(f"Saved {filename_prefix}Plot 4: pH Values")

    # ========== Plot 5: All Bicarbonates ==========
    fig5, ax5 = plt.subplots(figsize=(14, 6))
    fig5.suptitle(f'{title_prefix}Bicarbonate Concentrations', fontsize=14, fontweight='bold')

    venous_bicarb = get_col('VenousBicarb')
    inlet_bicarb = get_col('InletBicarb')
    outlet_bicarb = get_col('OutletBicarb')
    arterial_bicarb = get_col('ArterialBicarb')

    if venous_bicarb is not None:
        ax5.plot(time, venous_bicarb, color=colors['venous'], linewidth=1.5, label='Venous HCO3- (Vena Cava)')
    if inlet_bicarb is not None:
        ax5.plot(time, inlet_bicarb, color=colors['inlet'], linewidth=1.5, label='Inlet HCO3- (ECMO)')
    if outlet_bicarb is not None:
        ax5.plot(time, outlet_bicarb, color=colors['outlet'], linewidth=1.5, label='Outlet HCO3- (ECMO)')
    if arterial_bicarb is not None:
        ax5.plot(time, arterial_bicarb, color=colors['arterial'], linewidth=1.5, label='Arterial HCO3-')

    ax5.set_ylabel('Bicarbonate (mmol/L)', fontsize=11)
    ax5.set_xlabel('Time (s)', fontsize=11)
    ylim = get_robust_ylim([venous_bicarb, inlet_bicarb, outlet_bicarb, arterial_bicarb])
    if ylim:
        ax5.set_ylim(ylim)
    ax5.legend(loc='center left', bbox_to_anchor=(1.02, 0.5))
    ax5.grid(True, alpha=0.3)

    plt.tight_layout()
    fig5.savefig(os.path.join(fig_dir, f'{filename_prefix}Plot5_Bicarbonates.png'), dpi=300, bbox_inches='tight')
    print(f"Saved {filename_prefix}Plot 5: Bicarbonates")

    # ========== Plot 6: ECMO Settings ==========
    fig6, ax6 = plt.subplots(figsize=(14, 6))
    fig6.suptitle(f'{title_prefix}ECMO Settings', fontsize=14, fontweight='bold')

    blood_flow = get_col('BloodFlow')
    sweep_flow = get_col('SweepFlow')

    if blood_flow is not None:
        ax6.plot(time, blood_flow, color=colors['blood_flow'], linewidth=2, label='Blood Flow (L/min)')
    if sweep_flow is not None:
        ax6.plot(time, sweep_flow, color=colors['sweep_flow'], linewidth=2, label='Sweep Gas Flow (L/min)')

    ax6.set_ylabel('Flow Rate (L/min)', fontsize=11)
    ax6.set_xlabel('Time (s)', fontsize=11)
    ylim = get_robust_ylim([blood_flow, sweep_flow])
    if ylim:
        # Ensure y-axis starts at 0 for flow rates
        ax6.set_ylim(0, ylim[1])
    ax6.legend(loc='center left', bbox_to_anchor=(1.02, 0.5))
    ax6.grid(True, alpha=0.3)

    plt.tight_layout()
    fig6.savefig(os.path.join(fig_dir, f'{filename_prefix}Plot6_ECMO_Settings.png'), dpi=300, bbox_inches='tight')
    print(f"Saved {filename_prefix}Plot 6: ECMO Settings")

    # ========== Plot 7: Overview ==========
    fig7, axes7 = plt.subplots(3, 2, figsize=(18, 12))  # Wider figure for external legends
    fig7.suptitle(f'{title_prefix}ECMO Transient Analysis - Overview', fontsize=16, fontweight='bold')
    # Adjust subplot spacing to make room for legends on the right
    fig7.subplots_adjust(right=0.85, hspace=0.3, wspace=0.35)

    # Row 1, Col 1: O2 Saturations
    ax = axes7[0, 0]
    if svo2 is not None:
        ax.plot(time, svo2 * 100, color=colors['venous'], linewidth=1.5, label='SvO2')
    if inlet_so2 is not None:
        ax.plot(time, inlet_so2 * 100, color=colors['inlet'], linewidth=1.5, label='Inlet SO2')
    if outlet_so2 is not None:
        ax.plot(time, outlet_so2 * 100, color=colors['outlet'], linewidth=1.5, label='Outlet SO2')
    if sao2 is not None:
        ax.plot(time, sao2 * 100, color=colors['arterial'], linewidth=1.5, label='SaO2')
    ax.set_ylabel('O2 Saturation (%)')
    ylim = get_robust_ylim(sat_data_pct)  # Reuse scaled saturation data from Plot 1
    if ylim:
        ax.set_ylim(ylim)
    ax.set_title('Oxygen Saturations')
    ax.legend(loc='center left', bbox_to_anchor=(1.02, 0.5), fontsize=8)
    ax.grid(True, alpha=0.3)

    # Row 1, Col 2: O2 Partial Pressures
    ax = axes7[0, 1]
    if pvo2 is not None:
        ax.plot(time, pvo2, color=colors['venous'], linewidth=1.5, label='PvO2')
    if inlet_po2 is not None:
        ax.plot(time, inlet_po2, color=colors['inlet'], linewidth=1.5, label='Inlet PO2')
    if outlet_po2 is not None:
        ax.plot(time, outlet_po2, color=colors['outlet'], linewidth=1.5, label='Outlet PO2')
    if pao2 is not None:
        ax.plot(time, pao2, color=colors['arterial'], linewidth=1.5, label='PaO2')
    ax.set_ylabel('PO2 (mmHg)')
    ylim = get_robust_ylim([pvo2, inlet_po2, outlet_po2, pao2])
    if ylim:
        ax.set_ylim(ylim)
    ax.set_title('Oxygen Partial Pressures')
    ax.legend(loc='center left', bbox_to_anchor=(1.02, 0.5), fontsize=8)
    ax.grid(True, alpha=0.3)

    # Row 2, Col 1: CO2 Partial Pressures
    ax = axes7[1, 0]
    if pvco2 is not None:
        ax.plot(time, pvco2, color=colors['venous'], linewidth=1.5, label='PvCO2')
    if inlet_pco2 is not None:
        ax.plot(time, inlet_pco2, color=colors['inlet'], linewidth=1.5, label='Inlet PCO2')
    if outlet_pco2 is not None:
        ax.plot(time, outlet_pco2, color=colors['outlet'], linewidth=1.5, label='Outlet PCO2')
    if paco2 is not None:
        ax.plot(time, paco2, color=colors['arterial'], linewidth=1.5, label='PaCO2')
    if exhaust_co2 is not None:
        ax.plot(time, exhaust_co2, color=colors['exhaust'], linewidth=1.5, label='Exhaust PCO2')
    ax.set_ylabel('PCO2 (mmHg)')
    ylim = get_robust_ylim([pvco2, inlet_pco2, outlet_pco2, paco2, exhaust_co2])
    if ylim:
        ax.set_ylim(ylim)
    ax.set_title('CO2 Partial Pressures')
    ax.legend(loc='center left', bbox_to_anchor=(1.02, 0.5), fontsize=8)
    ax.grid(True, alpha=0.3)

    # Row 2, Col 2: pH Values
    ax = axes7[1, 1]
    if venous_ph is not None:
        ax.plot(time, venous_ph, color=colors['venous'], linewidth=1.5, label='Venous')
    if inlet_ph is not None:
        ax.plot(time, inlet_ph, color=colors['inlet'], linewidth=1.5, label='Inlet')
    if outlet_ph is not None:
        ax.plot(time, outlet_ph, color=colors['outlet'], linewidth=1.5, label='Outlet')
    if arterial_ph is not None:
        ax.plot(time, arterial_ph, color=colors['arterial'], linewidth=1.5, label='Arterial')
    ax.set_ylabel('pH')
    ylim = get_robust_ylim([venous_ph, inlet_ph, outlet_ph, arterial_ph])
    if ylim:
        ax.set_ylim(ylim)
    ax.set_title('Blood pH by Compartment')
    ax.legend(loc='center left', bbox_to_anchor=(1.02, 0.5), fontsize=8)
    ax.grid(True, alpha=0.3)

    # Row 3, Col 1: Bicarbonates
    ax = axes7[2, 0]
    if venous_bicarb is not None:
        ax.plot(time, venous_bicarb, color=colors['venous'], linewidth=1.5, label='Venous')
    if inlet_bicarb is not None:
        ax.plot(time, inlet_bicarb, color=colors['inlet'], linewidth=1.5, label='Inlet')
    if outlet_bicarb is not None:
        ax.plot(time, outlet_bicarb, color=colors['outlet'], linewidth=1.5, label='Outlet')
    if arterial_bicarb is not None:
        ax.plot(time, arterial_bicarb, color=colors['arterial'], linewidth=1.5, label='Arterial')
    ax.set_ylabel('HCO3- (mmol/L)')
    ax.set_xlabel('Time (s)')
    ylim = get_robust_ylim([venous_bicarb, inlet_bicarb, outlet_bicarb, arterial_bicarb])
    if ylim:
        ax.set_ylim(ylim)
    ax.set_title('Bicarbonates')
    ax.legend(loc='center left', bbox_to_anchor=(1.02, 0.5), fontsize=8)
    ax.grid(True, alpha=0.3)

    # Row 3, Col 2: ECMO Settings
    ax = axes7[2, 1]
    if blood_flow is not None:
        ax.plot(time, blood_flow, color=colors['blood_flow'], linewidth=1.5, label='Blood Flow')
    if sweep_flow is not None:
        ax.plot(time, sweep_flow, color=colors['sweep_flow'], linewidth=1.5, label='Sweep Flow')
    ax.set_ylabel('Flow (L/min)')
    ax.set_xlabel('Time (s)')
    ylim = get_robust_ylim([blood_flow, sweep_flow])
    if ylim:
        ax.set_ylim(0, ylim[1])  # Start at 0 for flow rates
    ax.set_title('ECMO Settings')
    ax.legend(loc='center left', bbox_to_anchor=(1.02, 0.5), fontsize=8)
    ax.grid(True, alpha=0.3)

    # Note: Using subplots_adjust instead of tight_layout for external legends
    fig7.savefig(os.path.join(fig_dir, f'{filename_prefix}Plot7_Overview.png'), dpi=300, bbox_inches='tight')
    print(f"Saved {filename_prefix}Plot 7: Overview")

    # ========== Plot 8: Heart Rate and Mean Arterial Pressure (dual y-axes) ==========
    fig8, ax8_hr = plt.subplots(figsize=(14, 6))
    fig8.suptitle(f'{title_prefix}Heart Rate and Mean Arterial Pressure', fontsize=14, fontweight='bold')

    hr = get_col('HR')
    map_data = get_col('MAP')

    color_hr = 'blue'
    color_map = 'red'

    if hr is not None:
        ax8_hr.plot(time, hr, color=color_hr, linewidth=1.5, label='Heart Rate')
        ax8_hr.set_ylabel('Heart Rate (bpm)', color=color_hr, fontsize=11)
        ax8_hr.tick_params(axis='y', labelcolor=color_hr)
        ylim = get_robust_ylim([hr])
        if ylim:
            ax8_hr.set_ylim(0, ylim[1] * 1.1)

    ax8_hr.set_xlabel('Time (s)', fontsize=11)
    ax8_hr.grid(True, alpha=0.3)

    # Create second y-axis for MAP
    ax8_map = ax8_hr.twinx()
    if map_data is not None:
        ax8_map.plot(time, map_data, color=color_map, linewidth=1.5, label='MAP')
        ax8_map.set_ylabel('Mean Arterial Pressure (mmHg)', color=color_map, fontsize=11)
        ax8_map.tick_params(axis='y', labelcolor=color_map)
        ylim = get_robust_ylim([map_data])
        if ylim:
            ax8_map.set_ylim(0, ylim[1] * 1.1)

    # Combined legend
    lines1, labels1 = ax8_hr.get_legend_handles_labels()
    lines2, labels2 = ax8_map.get_legend_handles_labels()
    ax8_hr.legend(lines1 + lines2, labels1 + labels2, loc='upper right')

    plt.tight_layout()
    fig8.savefig(os.path.join(fig_dir, f'{filename_prefix}Plot8_HR_MAP.png'), dpi=300, bbox_inches='tight')
    print(f"Saved {filename_prefix}Plot 8: HR and MAP")

    # ========== Plot 9: Respiration Rate and Tidal Volume (dual y-axes) ==========
    fig9, ax9_rr = plt.subplots(figsize=(14, 6))
    fig9.suptitle(f'{title_prefix}Respiration Rate and Tidal Volume', fontsize=14, fontweight='bold')

    rr = get_col('RR')
    vt = get_col('Vt')

    color_rr = 'blue'
    color_vt = 'red'

    if rr is not None:
        ax9_rr.plot(time, rr, color=color_rr, linewidth=1.5, label='Respiration Rate')
        ax9_rr.set_ylabel('Respiration Rate (breaths/min)', color=color_rr, fontsize=11)
        ax9_rr.tick_params(axis='y', labelcolor=color_rr)
        ylim = get_robust_ylim([rr])
        if ylim:
            ax9_rr.set_ylim(0, ylim[1] * 1.1)

    ax9_rr.set_xlabel('Time (s)', fontsize=11)
    ax9_rr.grid(True, alpha=0.3)

    # Create second y-axis for Tidal Volume
    ax9_vt = ax9_rr.twinx()
    if vt is not None:
        ax9_vt.plot(time, vt, color=color_vt, linewidth=1.5, label='Tidal Volume')
        ax9_vt.set_ylabel('Tidal Volume (mL)', color=color_vt, fontsize=11)
        ax9_vt.tick_params(axis='y', labelcolor=color_vt)
        ylim = get_robust_ylim([vt])
        if ylim:
            ax9_vt.set_ylim(0, ylim[1] * 1.1)

    # Combined legend
    lines1, labels1 = ax9_rr.get_legend_handles_labels()
    lines2, labels2 = ax9_vt.get_legend_handles_labels()
    ax9_rr.legend(lines1 + lines2, labels1 + labels2, loc='upper right')

    plt.tight_layout()
    fig9.savefig(os.path.join(fig_dir, f'{filename_prefix}Plot9_RR_Vt.png'), dpi=300, bbox_inches='tight')
    print(f"Saved {filename_prefix}Plot 9: RR and Tidal Volume")

    print(f"\nAll {filename_prefix}plots saved to: {fig_dir}")


def generate_svo2_comparison_plot(results_list, title, filename, label_key='label'):
    """
    Generate a comparison plot of SvO2 results from multiple simulations.

    Args:
        results_list: List of result dicts from run_ecmo_transient_simulation
                     Each dict should have 'csv_path', 'label', and optionally 'blood_volume_mL'
        title: Title for the plot
        filename: Output filename (without path)
        label_key: Key to use for legend labels ('label' or 'blood_volume_label')
    """
    print(f"\n=== Generating SvO2 Comparison Plot: {title} ===")

    fig, ax = plt.subplots(figsize=(14, 8))
    fig.suptitle(title, fontsize=14, fontweight='bold')

    # Define a color palette for the lines
    colors = plt.cm.tab10.colors

    # Column name for SvO2 in the CSV
    svo2_col = 'VenaCava-Oxygen-Saturation'

    for i, result in enumerate(results_list):
        csv_path = result['csv_path']
        label = result.get(label_key, result.get('label', f'Run {i+1}'))

        if not os.path.exists(csv_path):
            print(f"Warning: CSV file not found: {csv_path}")
            continue

        df = pd.read_csv(csv_path, low_memory=False)

        # Reset time to start from 0
        start_time = df['Time(s)'].iloc[0]
        time = df['Time(s)'] - start_time

        # Get SvO2 data
        if svo2_col in df.columns:
            svo2 = pd.to_numeric(df[svo2_col], errors='coerce') * 100  # Convert to percentage
            color = colors[i % len(colors)]
            ax.plot(time, svo2, linewidth=1.5, label=label, color=color)
        else:
            print(f"Warning: SvO2 column not found in {csv_path}")

    ax.set_xlabel('Time (s)', fontsize=11)
    ax.set_ylabel('SvO2 (%)', fontsize=11)
    ax.legend(loc='center left', bbox_to_anchor=(1.02, 0.5))
    ax.grid(True, alpha=0.3)

    plt.tight_layout()
    output_path = os.path.join(OUTPUT_DIR, filename)
    fig.savefig(output_path, dpi=300, bbox_inches='tight')
    print(f"Saved comparison plot: {output_path}")

    return output_path


def run_ards_severity_study():
    """
    Run ECMO simulation for each ARDS severity level and generate comparison plot.

    Returns:
        List of result dicts from each simulation
    """
    print("\n" + "=" * 70)
    print("ARDS SEVERITY STUDY")
    print("=" * 70)

    results = []
    for ards_config in ARDS_SEVERITY_CONFIGS:
        severity = ards_config["severity"]
        name = ards_config["name"]
        label = ards_config["label"]
        output_prefix = f"ARDS_{name.replace(' ', '_')}_"

        print(f"\n--- Running simulation for {name} (severity={severity}) ---")

        result = run_ecmo_transient_simulation(
            patient_size_config=None,
            ards_severity=severity,
            output_prefix=output_prefix
        )

        if result is not None:
            result['label'] = label
            results.append(result)

            # Generate individual plots for this run
            if result['csv_path'] and os.path.exists(result['csv_path']):
                generate_plots(result['csv_path'], filename_prefix=output_prefix, skip_transient=True)
        else:
            print(f"Warning: Simulation failed for {name}")

    # Generate comparison plot
    if results:
        generate_svo2_comparison_plot(
            results,
            title="SvO2 Comparison - ARDS Severity Levels",
            filename="ARDS_SvO2_Comparison.png",
            label_key='label'
        )

    return results


def run_patient_size_study():
    """
    Run ECMO simulation for each patient size and generate comparison plot with blood volume labels.

    Returns:
        List of result dicts from each simulation
    """
    print("\n" + "=" * 70)
    print("PATIENT SIZE STUDY")
    print("=" * 70)

    results = []
    for patient_config in PATIENT_SIZE_CONFIGS:
        name = patient_config["name"]
        label = patient_config["label"]
        output_prefix = f"PatientSize_{name}_"

        print(f"\n--- Running simulation for {label} ---")

        result = run_ecmo_transient_simulation(
            patient_size_config=patient_config,
            ards_severity=None,
            output_prefix=output_prefix
        )

        if result is not None:
            # Create label with blood volume
            blood_vol = result.get('blood_volume_mL')
            if blood_vol is not None:
                result['blood_volume_label'] = f"{label} ({blood_vol:.0f} mL)"
            else:
                result['blood_volume_label'] = label
            results.append(result)

            # Generate individual plots for this run
            if result['csv_path'] and os.path.exists(result['csv_path']):
                generate_plots(result['csv_path'], filename_prefix=output_prefix, skip_transient=True)
        else:
            print(f"Warning: Simulation failed for {label}")

    # Generate comparison plot with blood volume labels
    if results:
        generate_svo2_comparison_plot(
            results,
            title="SvO2 Comparison - Patient Sizes (by Blood Volume)",
            filename="PatientSize_SvO2_Comparison.png",
            label_key='blood_volume_label'
        )

    return results


def main():
    """
    Main entry point for the ECMO Transient Analysis.

    Runs the studies selected by the configuration flags:
    - RUN_HEALTHY_PATIENT: Healthy patient
    - RUN_ARDS_SEVERITY_STUDY: Step through ARDS severities
    - RUN_PATIENT_SIZE_STUDY: Step through patient sizes
    """
    print("=" * 70)
    print("ECMO TRANSIENT ANALYSIS FOR PUBLICATION")
    print("=" * 70)

    # Report which studies will be run
    print("\nStudies to run:")
    if RUN_HEALTHY_PATIENT:
        print("  - Healthy Patient")
    if RUN_ARDS_SEVERITY_STUDY:
        print("  - ARDS Severity Study (mild, moderate, severe)")
    if RUN_PATIENT_SIZE_STUDY:
        print("  - Patient Size Study (small woman, standard male, large man)")

    if not (RUN_HEALTHY_PATIENT or RUN_ARDS_SEVERITY_STUDY or RUN_PATIENT_SIZE_STUDY):
        print("\nNo studies selected. Set at least one RUN_* flag to True.")
        return

    # ===== Run Healthy Patient Study =====
    if RUN_HEALTHY_PATIENT:
        print("\n" + "=" * 70)
        print("HEALTHY PATIENT STUDY")
        print("=" * 70)

        result = run_ecmo_transient_simulation()

        if result is None:
            print("Healthy patient simulation failed.")
        else:
            csv_path = result['csv_path']
            stabilization_csv_path = result['stabilization_csv_path']

            # Generate plots for ECMO sequence data
            if csv_path and os.path.exists(csv_path):
                generate_plots(csv_path, filename_prefix="", skip_transient=True)
            else:
                print("ECMO sequence CSV file not created.")

            # Generate plots for stabilization data (for debugging)
            if stabilization_csv_path and os.path.exists(stabilization_csv_path):
                print("\n" + "=" * 70)
                print("GENERATING STABILIZATION PLOTS FOR DEBUGGING")
                print("=" * 70)
                generate_plots(stabilization_csv_path, filename_prefix="Stabilization_", skip_transient=False)
            else:
                print("Stabilization CSV file not found.")

    # ===== Run ARDS Severity Study =====
    if RUN_ARDS_SEVERITY_STUDY:
        run_ards_severity_study()

    # ===== Run Patient Size Study =====
    if RUN_PATIENT_SIZE_STUDY:
        run_patient_size_study()

    # ===== Summary =====
    print("\n" + "=" * 70)
    print("ALL STUDIES COMPLETE")
    print("=" * 70)
    print(f"Results saved to: {OUTPUT_DIR}")

    # Show all plots at the end
    plt.show()


if __name__ == "__main__":
    main()
