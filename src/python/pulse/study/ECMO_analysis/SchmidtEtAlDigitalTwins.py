# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

"""
Schmidt et al. Digital Twins - ECMO Model Validation Script

This script creates digital twins of the 10 patients from Schmidt et al. (2013)
"Blood oxygenation and decarboxylation determinants during venovenous ECMO
for respiratory failure in adults"
(DOI: 10.1007/s00134-012-2785-8, Intensive Care Med 39:838-846)

Protocol from the publication (3 stages, 10 min stabilization between each setting):

1. ECMO Flow Reduction Trial (Fig 1):
   - ECMO flow decreased from 100% → 80% → 60% → 40% of max
   - Flow values: 5.8 → 4.6 → 3.5 → 2.4 L/min
   - FiO2ECMO = 100%, Sweep gas = 10 L/min (kept at maximum)
   - Measured at: Right atrium, Pulmonary artery, Peripheral artery
   - Metrics: PO2, SO2, PCO2

2. FiO2ECMO Reduction Trial (Fig E2 - supplementary):
   - FiO2ECMO reduced from 100% → 90% → 80% → 70% → 60% → 50% → 40%
   - ECMO flow and sweep gas at maximum
   - TODO: Not yet digitized for comparison

3. Sweep Gas Flow Reduction Trial (Fig 3):
   - Sweep gas lowered: 10 → 8 → 6 → 4 → 2 L/min
   - ECMO flow and FiO2ECMO at maximum
   - Measured: PaO2, PaCO2, sPAP (systolic pulmonary arterial pressure)

Steps:
1. Load patient data and create stabilized states with ARDS and ECMO
2. Run the Schmidt et al. protocols to generate comparison data
3. Compare simulated results with digitized publication data
"""

import csv
import os
import pandas as pd
import numpy as np
import matplotlib.pyplot as plt
from pathlib import Path

from pulse.engine.PulseEngine import PulseEngine, version, hash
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
    VolumePerTimeUnit, VolumePerTimePressureUnit, VolumePerTimeAreaUnit, AmountPerVolumeUnit

# ================================================================================================
# STEP SELECTION - Set these to True/False to run individual steps
# ================================================================================================
RUN_STEP_1_CREATE_STATES = True    # Create patient states with ARDS and ECMO
RUN_STEP_2_RUN_PROTOCOLS = True    # Run pump flow and sweep gas protocols
RUN_STEP_3_COMPARE_RESULTS = True  # Compare results with digitized data

# ================================================================================================
# CONFIGURATION SETTINGS
# ================================================================================================

# Output directories
OUTPUT_DIR = "./test_results/study/SchmidtEtAl_DigitalTwins"
STATES_DIR = "./test_results/study/SchmidtEtAl_DigitalTwins/states"
RESULTS_DIR = "./test_results/study/SchmidtEtAl_DigitalTwins/results"

# Data file paths (relative to script location)
SCRIPT_DIR = Path(__file__).parent
PATIENT_DATA_FILE = SCRIPT_DIR / "ShmidtEtAl_CombinedTables.csv"
DIGITIZED_PUMP_FLOW_FILE = SCRIPT_DIR / "ShmidtEtAl_DigitizedPumpFlow.csv"
DIGITIZED_SWEEP_GAS_FILE = SCRIPT_DIR / "ShmidtEtAl_DigitizedSweepGasFlow.csv"

# ARDS Settings
# The publication doesn't specify exact ARDS severity, so we tune this to match
# clinical observations (PaO2/FiO2 ratio indicates severe ARDS)
ARDS_SEVERITY_DEFAULT = 0.6  # Starting severity, may need tuning per patient

# ECMO Membrane Settings (based on Martine Hexamer and typical oxygenator specs)
# Diffusing capacity source = Martine Hexamer
ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY = 0.7  # mL/min/mmHg
ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY = 25.0  # mL/min/mmHg
ECMO_SUPPLY_PRESSURE = 0.0  # mmHg

# Cannulation locations for VV-ECMO (femoral-jugular as per F-J in the paper)
ECMO_INLET_LOCATION = eExtracorporealMembraneOxygenationDevice_CannulationLocation.InferiorVenaCava
ECMO_OUTLET_LOCATION = eExtracorporealMembraneOxygenationDevice_CannulationLocation.RightAtrium

# Ventilator settings defaults (will be overridden by patient data)
VENTILATOR_FLOW = 60.0  # L/min
INSPIRATORY_PERIOD = 0.9  # s

# Stabilization settings
STABILIZATION_TIME_S = 600  # Seconds to stabilize after applying ARDS/ECMO
TARGET_SVO2 = 0.80  # Target SvO2 for stabilization
SVO2_TOLERANCE = 0.05  # Acceptable SvO2 range
MAX_ARDS_ADJUSTMENT_ITERATIONS = 10

# Protocol timing settings (from Schmidt et al. - 10 min stabilization at each setting)
STABILIZATION_TIME_PER_SETTING_S = 600  # 10 minutes per setting change

# Pump flow levels from the study
# Paper: "ECMO flow was gradually decreased from 100 to 80 to 60, and finally to 40%"
# The digitized CSV uses these specific values: 5.8, 4.6, 3.5, 2.4 L/min
# These correspond to approximately 100%, 79%, 60%, 41% of max
PUMP_FLOW_MAX = 5.8  # L/min (baseline maximum from study: 5.8 ± 0.8 L/min)
PUMP_FLOW_LEVELS = [5.8, 4.6, 3.5, 2.4]  # L/min (values from digitized data)
PUMP_FLOW_PERCENTAGES = [100, 70, 50, 40]  # Percentages as labeled in digitized CSV

# Sweep gas flow levels from the study (L/min)
# Paper: "sweep gas flow was gradually lowered to 10, 8, 6, 4, and finally to 2 L/min"
SWEEP_GAS_LEVELS = [10.0, 8.0, 6.0, 4.0, 2.0]  # L/min

# FiO2ECMO levels from the study (for FiO2 reduction trial - Fig E2)
# Paper: "FiO2ECMO was gradually reduced from 100 to 90, 80, 70, 60, 50, and finally to 40%"
FIO2_ECMO_LEVELS = [1.0, 0.9, 0.8, 0.7, 0.6, 0.5, 0.4]  # Fraction (100% to 40%)

# Maximum sweep gas flow used during pump flow study
SWEEP_GAS_MAX = 10.0  # L/min - kept at maximum during pump flow study

# Data logging interval
DATA_LOGGING_INTERVAL_S = 1  # seconds


def setup_data_requests():
    """
    Define all data requests needed for the analysis.

    Returns:
        tuple: (data_requests list, data_request_indexes dict)
    """
    data_requests = [
        # ===== Mixed Venous (Right Atrium) =====
        SEDataRequest.create_liquid_compartment_substance_request(
            "RightHeart", "Oxygen", "Saturation"),
        SEDataRequest.create_liquid_compartment_substance_request(
            "RightHeart", "Oxygen", "PartialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_liquid_compartment_substance_request(
            "RightHeart", "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg),

        # ===== Pulmonary Artery =====
        SEDataRequest.create_liquid_compartment_substance_request(
            "PulmonaryArteries", "Oxygen", "Saturation"),
        SEDataRequest.create_liquid_compartment_substance_request(
            "PulmonaryArteries", "Oxygen", "PartialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_liquid_compartment_substance_request(
            "PulmonaryArteries", "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg),

        # ===== Peripheral Artery (Aorta) =====
        SEDataRequest.create_liquid_compartment_substance_request(
            "Aorta", "Oxygen", "Saturation"),
        SEDataRequest.create_liquid_compartment_substance_request(
            "Aorta", "Oxygen", "PartialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_liquid_compartment_substance_request(
            "Aorta", "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg),

        # ===== ECMO Device Parameters =====
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
            "BloodFlow", unit=VolumePerTimeUnit.L_Per_min),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request(
            "SweepGasFlow", unit=VolumePerTimeUnit.L_Per_min),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("InletOxygenSaturation"),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("OutletOxygenSaturation"),

        # ===== Pulmonary pressures =====
        SEDataRequest.create_physiology_request("PulmonarySystolicArterialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("PulmonaryDiastolicArterialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("PulmonaryMeanArterialPressure", unit=PressureUnit.mmHg),

        # ===== Additional Vitals =====
        SEDataRequest.create_physiology_request("HeartRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("OxygenSaturation"),  # SpO2
        SEDataRequest.create_physiology_request("MeanArterialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("CardiacOutput", unit=VolumePerTimeUnit.L_Per_min),
        SEDataRequest.create_physiology_request("CardiacIndex", unit=VolumePerTimeAreaUnit.L_Per_min_m2),
    ]

    # Index mapping (0 is always Time in results array)
    data_request_indexes = {
        'RA_SO2': 1,      # Right Atrium SO2
        'RA_PO2': 2,      # Right Atrium PO2
        'RA_PCO2': 3,     # Right Atrium PCO2
        'PA_SO2': 4,      # Pulmonary Artery SO2
        'PA_PO2': 5,      # Pulmonary Artery PO2
        'PA_PCO2': 6,     # Pulmonary Artery PCO2
        'Art_SO2': 7,     # Peripheral Artery SO2 (Aorta)
        'Art_PO2': 8,     # Peripheral Artery PO2 (PaO2)
        'Art_PCO2': 9,    # Peripheral Artery PCO2 (PaCO2)
        'ECMO_BloodFlow': 10,
        'ECMO_SweepFlow': 11,
        'ECMO_InletSO2': 12,
        'ECMO_OutletSO2': 13,
        'SPAP': 14,       # Systolic Pulmonary Artery Pressure
        'DPAP': 15,       # Diastolic Pulmonary Artery Pressure
        'MPAP': 16,       # Mean Pulmonary Artery Pressure
        'HR': 17,
        'SpO2': 18,
        'MAP': 19,
        'CO': 20,
        'CI': 21,         # Cardiac Index
    }

    return data_requests, data_request_indexes


def load_patient_data():
    """
    Load patient data from the Schmidt et al. combined tables CSV.

    Returns:
        list: List of dictionaries, each containing patient parameters
    """
    print(f"\n=== Loading Patient Data from {PATIENT_DATA_FILE} ===")

    if not PATIENT_DATA_FILE.exists():
        print(f"ERROR: Patient data file not found: {PATIENT_DATA_FILE}")
        return []

    df = pd.read_csv(PATIENT_DATA_FILE)

    patients = []
    for idx, row in df.iterrows():
        # Skip the summary row (contains "Median")
        patient_id = str(row['Patient'])
        if 'Median' in patient_id or 'IQR' in patient_id:
            continue

        # Parse sex
        sex = eSex.Male if row['Sex'] == 'M' else eSex.Female

        # Parse ECMO configuration (F-J = Femoral-Jugular, F-SC = Femoral-Subclavian)
        ecmo_config = row.get('ECMO setting', 'F-J')

        patient = {
            'id': int(patient_id),
            'sex': sex,
            'age_years': float(row['Age (years)']),
            'height_cm': float(row['Height (cm)']),
            'weight_kg': float(row['Weight (kg)']),
            'bmi': float(row['BMI (kg/m2)']),
            'saps_ii': float(row['SAPS II']),
            'sofa': float(row['SOFA score']),
            'cause_ards': row['Cause of ARDS'],
            'ecmo_days': float(row['ECMO (days)']),
            'outcome': row['Outcome'],
            'ecmo_setting': ecmo_config,
            'ecmo_flow_lpm': float(row['ECMO flow (L/min)']),
            'pump_speed_rpm': float(row['Pump speed (rpm)']),
            'vt_ml': float(row['VT (mL)']),
            'peep_cmh2o': float(row['PEEP (cmH2O)']),
            'pplat_cmh2o': float(row['Pplat (cmH2O)']),
            'rr_per_min': float(row['RR (/min)']),
            'fio2_pct': float(row['FiO2 (%)']),
            'cardiac_index': float(row['Cardiac index (L/min/m2)']),
            'sao2_pct': float(row['SaO2 (%)']),
            'hb_gdl': float(row['Hb (g/dL)']),
            'lactate': float(row['Lactate (mmol/L)']),
        }

        patients.append(patient)
        print(f"  Patient {patient['id']}: {patient['sex'].name}, Age={patient['age_years']:.0f}, "
              f"Weight={patient['weight_kg']:.0f}kg, ECMO={patient['ecmo_flow_lpm']:.1f}L/min")

    print(f"  Loaded {len(patients)} patients")
    return patients


def create_patient_state(patient, data_requests, idx):
    """
    Create a stabilized patient state with ARDS and ECMO.

    Args:
        patient: Dict with patient parameters
        data_requests: List of data requests
        idx: Data request index mapping

    Returns:
        dict: Contains 'state_file' path and 'comparison' data, or None if failed
    """
    patient_id = patient['id']
    print(f"\n=== Creating State for Patient {patient_id} ===")

    # Create output directories
    os.makedirs(STATES_DIR, exist_ok=True)

    # Initialize engine
    pulse = PulseEngine()
    log_file = os.path.join(OUTPUT_DIR, f"Patient{patient_id}_StateCreation.log")
    pulse.set_log_filename(log_file)
    pulse.log_to_console(True)

    # Setup data request manager
    data_req_mgr = SEDataRequestManager(data_requests)
    stab_csv = os.path.join(OUTPUT_DIR, f"Patient{patient_id}_Stabilization.csv")
    data_req_mgr.set_results_filename(stab_csv)

    # Create patient configuration
    patient_config = SEPatientConfiguration()
    patient_config.set_data_root_dir("./")

    p = patient_config.get_patient()
    p.set_name(f"SchmidtEtAl_Patient{patient_id}")
    p.set_sex(patient['sex'])
    p.get_age().set_value(patient['age_years'], TimeUnit.yr)
    p.get_weight().set_value(patient['weight_kg'], MassUnit.kg)
    p.get_height().set_value(patient['height_cm'], LengthUnit.cm)

    # Initialize engine
    print(f"  Initializing patient: {patient['sex'].name}, Age={patient['age_years']:.0f}yr, {patient['weight_kg']:.0f}kg, {patient['height_cm']:.0f}cm")
    if not pulse.initialize_engine(patient_config, data_req_mgr):
        print(f"  ERROR: Failed to initialize engine for Patient {patient_id}")
        return None

    # Apply apnea (patient needs mechanical ventilation)
    dyspnea = SEDyspnea()
    dyspnea.get_tidal_volume_severity().set_value(1.0)
    pulse.process_action(dyspnea)

    # Intubate patient
    intubation = SEIntubation()
    intubation.set_type(eIntubationType.Tracheal)
    pulse.process_action(intubation)

    # Configure mechanical ventilator with patient-specific settings
    print(f"  Setting up ventilator: VT={patient['vt_ml']:.0f}mL, PEEP={patient['peep_cmh2o']:.0f}cmH2O, "
          f"RR={patient['rr_per_min']:.0f}/min, FiO2={patient['fio2_pct']:.0f}%")

    ventilator = SEMechanicalVentilatorVolumeControl()
    ventilator.set_connection(eSwitch.On)
    ventilator.set_mode(eMechanicalVentilator_VolumeControlMode.ContinuousMandatoryVentilation)
    ventilator.set_inspiration_waveform(eDriverWaveform.Square)
    ventilator.get_inspiratory_period().set_value(INSPIRATORY_PERIOD, TimeUnit.s)
    ventilator.get_flow().set_value(VENTILATOR_FLOW, VolumePerTimeUnit.L_Per_min)
    ventilator.get_tidal_volume().set_value(patient['vt_ml'], VolumeUnit.mL)
    ventilator.get_fraction_inspired_oxygen().set_value(patient['fio2_pct'] / 100.0)
    ventilator.get_positive_end_expired_pressure().set_value(patient['peep_cmh2o'], PressureUnit.cmH2O)
    ventilator.get_respiration_rate().set_value(patient['rr_per_min'], FrequencyUnit.Per_min)
    pulse.process_action(ventilator)

    # Configure ECMO with patient-specific settings
    print(f"  Setting up ECMO: Flow={patient['ecmo_flow_lpm']:.1f}L/min")

    ecmo_config = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    ecmo_settings = ecmo_config.get_settings()
    ecmo_settings.set_inlet_location(ECMO_INLET_LOCATION)
    ecmo_settings.set_outlet_location(ECMO_OUTLET_LOCATION)
    ecmo_settings.get_pump_flow().set_value(patient['ecmo_flow_lpm'], VolumePerTimeUnit.L_Per_min)
    ecmo_settings.get_fraction_of_inspired_oxygen().set_value(1.0)  # 100% O2 for ECMO
    ecmo_settings.get_oxygen_membrane_diffusing_capacity().set_value(
        ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_carbon_dioxide_membrane_diffusing_capacity().set_value(
        ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_supply_pressure().set_value(ECMO_SUPPLY_PRESSURE, PressureUnit.mmHg)
    # Set sweep gas to a nominal value (will be varied in the protocol)
    ecmo_settings.get_sweep_gas_flow().set_value(6.0, VolumePerTimeUnit.L_Per_min)
    pulse.process_action(ecmo_config)

    # Apply ARDS - Tune severity to match patient's clinical status
    # Higher severity for lower SaO2 values
    # The patients have SaO2 values from 93-100%, indicating they're on ECMO support
    # We need to simulate the underlying severe ARDS that required ECMO
    ards_severity = ARDS_SEVERITY_DEFAULT

    print(f"  Applying ARDS: Severity={ards_severity:.2f}")
    ards = SEAcuteRespiratoryDistressSyndromeExacerbation()
    ards.get_severity(eLungCompartment.LeftLung).set_value(ards_severity)
    ards.get_severity(eLungCompartment.RightLung).set_value(ards_severity)
    pulse.process_action(ards)

    # Stabilize
    print(f"  Stabilizing patient ({STABILIZATION_TIME_S}s)...")
    adv_stable = SEAdvanceUntilStable()
    pulse.process_action(adv_stable)
    pulse.advance_time_s(STABILIZATION_TIME_S)

    # Check stabilized values
    results = pulse.pull_data()
    final_sao2 = results[idx['Art_SO2']] * 100
    final_pao2 = results[idx['Art_PO2']]
    final_paco2 = results[idx['Art_PCO2']]
    final_hr = results[idx['HR']]
    final_map = results[idx['MAP']]
    final_co = results[idx['CO']]
    final_spap = results[idx['SPAP']]
    final_svo2 = results[idx['RA_SO2']] * 100  # Mixed venous O2 sat
    final_ci = results[idx['CI']]

    print(f"  Final values: SaO2={final_sao2:.1f}%, PaO2={final_pao2:.1f}mmHg, "
          f"PaCO2={final_paco2:.1f}mmHg, HR={final_hr:.0f}bpm")
    print(f"  Target SaO2={patient['sao2_pct']:.1f}%")

    # Save state
    state_file = os.path.join(STATES_DIR, f"Patient{patient_id}_ARDS_ECMO.json")
    print(f"  Saving state to: {state_file}")
    pulse.serialize_to_file(state_file)

    pulse.clear()

    # Return comparison data
    comparison = {
        'patient_id': patient_id,
        'target': {
            'SaO2 (%)': patient['sao2_pct'],
            'Cardiac Index (L/min/m2)': patient['cardiac_index'],
            'Hb (g/dL)': patient['hb_gdl'],
            'ECMO Flow (L/min)': patient['ecmo_flow_lpm'],
            'VT (mL)': patient['vt_ml'],
            'PEEP (cmH2O)': patient['peep_cmh2o'],
            'RR (/min)': patient['rr_per_min'],
            'FiO2 (%)': patient['fio2_pct'],
        },
        'simulated': {
            'SaO2 (%)': final_sao2,
            'Cardiac Index (L/min/m2)': final_ci,
            'PaO2 (mmHg)': final_pao2,
            'PaCO2 (mmHg)': final_paco2,
            'SvO2 (%)': final_svo2,
            'HR (bpm)': final_hr,
            'MAP (mmHg)': final_map,
            'CO (L/min)': final_co,
            'sPAP (mmHg)': final_spap,
        }
    }

    return {'state_file': state_file, 'comparison': comparison}


def run_pump_flow_protocol(patient, state_file, data_requests, idx):
    """
    Run the pump flow protocol for a single patient.
    Varies ECMO blood flow at 100%, 70%, 50%, 40% while maintaining sweep gas.

    Args:
        patient: Dict with patient parameters
        state_file: Path to the patient's stabilized state
        data_requests: List of data requests
        idx: Data request index mapping

    Returns:
        dict: Results at each flow level
    """
    patient_id = patient['id']
    print(f"\n=== Running Pump Flow Protocol for Patient {patient_id} ===")

    if not os.path.exists(state_file):
        print(f"  ERROR: State file not found: {state_file}")
        return None

    # Initialize engine
    pulse = PulseEngine()
    log_file = os.path.join(OUTPUT_DIR, f"Patient{patient_id}_PumpFlowProtocol.log")
    pulse.set_log_filename(log_file)
    pulse.log_to_console(False)

    # Setup data request manager
    data_req_mgr = SEDataRequestManager(data_requests)
    csv_file = os.path.join(RESULTS_DIR, f"Patient{patient_id}_PumpFlowProtocol.csv")
    data_req_mgr.set_results_filename(csv_file)

    # Load state
    if not pulse.serialize_from_file(state_file, data_req_mgr):
        print(f"  ERROR: Failed to load state for Patient {patient_id}")
        return None

    # Configure ECMO for protocol
    # Per Schmidt et al.: FiO2ECMO = 100%, sweep gas = 10 L/min (maximum) during pump flow study
    ecmo_config = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    ecmo_settings = ecmo_config.get_settings()
    ecmo_settings.set_inlet_location(ECMO_INLET_LOCATION)
    ecmo_settings.set_outlet_location(ECMO_OUTLET_LOCATION)
    ecmo_settings.get_fraction_of_inspired_oxygen().set_value(1.0)  # 100% O2
    ecmo_settings.get_oxygen_membrane_diffusing_capacity().set_value(
        ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_carbon_dioxide_membrane_diffusing_capacity().set_value(
        ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_supply_pressure().set_value(ECMO_SUPPLY_PRESSURE, PressureUnit.mmHg)
    # Set sweep gas to MAXIMUM (10 L/min) for pump flow study per protocol
    ecmo_settings.get_sweep_gas_flow().set_value(SWEEP_GAS_MAX, VolumePerTimeUnit.L_Per_min)

    results = {
        'patient_id': patient_id,
        'flow_levels': [],
        'flow_percentages': [],
        'right_atrium': {'PO2': [], 'SO2': [], 'PCO2': []},
        'pulmonary_artery': {'PO2': [], 'SO2': [], 'PCO2': []},
        'peripheral_artery': {'PO2': [], 'SO2': [], 'PCO2': []},
    }

    # Run through flow levels (100%, 80%, 60%, 40% of max)
    for i, flow in enumerate(PUMP_FLOW_LEVELS):
        pct = PUMP_FLOW_PERCENTAGES[i]
        print(f"  Flow = {flow:.2f} L/min ({pct}% of max)...")

        ecmo_settings.get_pump_flow().set_value(flow, VolumePerTimeUnit.L_Per_min)
        pulse.process_action(ecmo_config)

        # Let stabilize (10 min per Schmidt et al. protocol)
        pulse.advance_time_s(STABILIZATION_TIME_PER_SETTING_S)

        # Record results
        data = pulse.pull_data()

        results['flow_levels'].append(flow)
        results['flow_percentages'].append(pct)

        # Right Atrium
        results['right_atrium']['PO2'].append(data[idx['RA_PO2']])
        results['right_atrium']['SO2'].append(data[idx['RA_SO2']] * 100)  # Convert to %
        results['right_atrium']['PCO2'].append(data[idx['RA_PCO2']])

        # Pulmonary Artery
        results['pulmonary_artery']['PO2'].append(data[idx['PA_PO2']])
        results['pulmonary_artery']['SO2'].append(data[idx['PA_SO2']] * 100)
        results['pulmonary_artery']['PCO2'].append(data[idx['PA_PCO2']])

        # Peripheral Artery
        results['peripheral_artery']['PO2'].append(data[idx['Art_PO2']])
        results['peripheral_artery']['SO2'].append(data[idx['Art_SO2']] * 100)
        results['peripheral_artery']['PCO2'].append(data[idx['Art_PCO2']])

        print(f"    RA: PO2={data[idx['RA_PO2']]:.1f}, SO2={data[idx['RA_SO2']]*100:.1f}%")
        print(f"    PA: PO2={data[idx['PA_PO2']]:.1f}, SO2={data[idx['PA_SO2']]*100:.1f}%")
        print(f"    Art: PO2={data[idx['Art_PO2']]:.1f}, SO2={data[idx['Art_SO2']]*100:.1f}%")

    pulse.clear()
    return results


def run_sweep_gas_protocol(patient, state_file, data_requests, idx):
    """
    Run the sweep gas flow protocol for a single patient.
    Varies sweep gas flow at 10, 8, 6, 4, 2 L/min while maintaining blood flow.

    Args:
        patient: Dict with patient parameters
        state_file: Path to the patient's stabilized state
        data_requests: List of data requests
        idx: Data request index mapping

    Returns:
        dict: Results at each sweep gas level
    """
    patient_id = patient['id']
    print(f"\n=== Running Sweep Gas Protocol for Patient {patient_id} ===")

    if not os.path.exists(state_file):
        print(f"  ERROR: State file not found: {state_file}")
        return None

    # Initialize engine
    pulse = PulseEngine()
    log_file = os.path.join(OUTPUT_DIR, f"Patient{patient_id}_SweepGasProtocol.log")
    pulse.set_log_filename(log_file)
    pulse.log_to_console(False)

    # Setup data request manager
    data_req_mgr = SEDataRequestManager(data_requests)
    csv_file = os.path.join(RESULTS_DIR, f"Patient{patient_id}_SweepGasProtocol.csv")
    data_req_mgr.set_results_filename(csv_file)

    # Load state
    if not pulse.serialize_from_file(state_file, data_req_mgr):
        print(f"  ERROR: Failed to load state for Patient {patient_id}")
        return None

    # Configure ECMO for protocol
    # Per Schmidt et al.: ECMO flow and FiO2ECMO at maximum during sweep gas study
    ecmo_config = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    ecmo_settings = ecmo_config.get_settings()
    ecmo_settings.set_inlet_location(ECMO_INLET_LOCATION)
    ecmo_settings.set_outlet_location(ECMO_OUTLET_LOCATION)
    # Use maximum flow (5.8 L/min baseline from study)
    ecmo_settings.get_pump_flow().set_value(PUMP_FLOW_MAX, VolumePerTimeUnit.L_Per_min)
    ecmo_settings.get_fraction_of_inspired_oxygen().set_value(1.0)  # 100% O2
    ecmo_settings.get_oxygen_membrane_diffusing_capacity().set_value(
        ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_carbon_dioxide_membrane_diffusing_capacity().set_value(
        ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_supply_pressure().set_value(ECMO_SUPPLY_PRESSURE, PressureUnit.mmHg)

    results = {
        'patient_id': patient_id,
        'sweep_levels': [],
        'PaO2': [],
        'PaCO2': [],
        'SPAP': [],
    }

    # Run through sweep gas levels (10, 8, 6, 4, 2 L/min)
    for sweep in SWEEP_GAS_LEVELS:
        print(f"  Sweep Gas = {sweep:.1f} L/min...")

        ecmo_settings.get_sweep_gas_flow().set_value(sweep, VolumePerTimeUnit.L_Per_min)
        pulse.process_action(ecmo_config)

        # Let stabilize (10 min per Schmidt et al. protocol)
        pulse.advance_time_s(STABILIZATION_TIME_PER_SETTING_S)

        # Record results
        data = pulse.pull_data()

        results['sweep_levels'].append(sweep)
        results['PaO2'].append(data[idx['Art_PO2']])
        results['PaCO2'].append(data[idx['Art_PCO2']])
        results['SPAP'].append(data[idx['SPAP']])

        print(f"    PaO2={data[idx['Art_PO2']]:.1f}mmHg, PaCO2={data[idx['Art_PCO2']]:.1f}mmHg, "
              f"SPAP={data[idx['SPAP']]:.1f}mmHg")

    pulse.clear()
    return results


def step_1_create_patient_states():
    """
    Step 1: Create stabilized patient states with ARDS and ECMO.
    """
    print("\n" + "=" * 70)
    print("STEP 1: CREATE PATIENT STATES")
    print("=" * 70)

    os.makedirs(OUTPUT_DIR, exist_ok=True)
    os.makedirs(STATES_DIR, exist_ok=True)

    # Load patient data
    patients = load_patient_data()
    if not patients:
        return []

    # Setup data requests
    data_requests, idx = setup_data_requests()

    # Create state for each patient
    state_files = []
    comparisons = []
    for patient in patients:
        result = create_patient_state(patient, data_requests, idx)
        if result:
            state_files.append({
                'patient_id': patient['id'],
                'state_file': result['state_file'],
                'patient': patient
            })
            comparisons.append(result['comparison'])

    print(f"\nCreated {len(state_files)} patient states")

    # Print comparison table
    if comparisons:
        print_comparison_table(comparisons)
        save_comparison_table(comparisons)

    return state_files


def print_comparison_table(comparisons):
    """
    Print a formatted comparison table of target vs simulated values.

    Args:
        comparisons: List of comparison dicts from create_patient_state
    """
    print("\n" + "=" * 100)
    print("COMPARISON TABLE: TARGET (GROUND-TRUTH) vs SIMULATED VALUES")
    print("=" * 100)

    # ===== SaO2 Comparison =====
    print("\n--- Arterial Oxygen Saturation (SaO2) ---")
    print(f"{'Patient':<10} {'Target (%)':<15} {'Simulated (%)':<15} {'Diff (%)':<15} {'Error (%)':<15}")
    print("-" * 70)
    sao2_errors = []
    for comp in comparisons:
        target = comp['target']['SaO2 (%)']
        simulated = comp['simulated']['SaO2 (%)']
        diff = simulated - target
        error = abs(diff / target) * 100 if target != 0 else 0
        sao2_errors.append(error)
        print(f"{comp['patient_id']:<10} {target:<15.1f} {simulated:<15.1f} {diff:<+15.1f} {error:<15.1f}")
    print("-" * 70)
    print(f"{'Mean':<10} {'':<15} {'':<15} {'':<15} {np.mean(sao2_errors):<15.1f}")

    # ===== Cardiac Index Comparison =====
    print("\n--- Cardiac Index (L/min/m²) ---")
    print(f"{'Patient':<10} {'Target':<15} {'Simulated':<15} {'Diff':<15} {'Error (%)':<15}")
    print("-" * 70)
    ci_errors = []
    for comp in comparisons:
        target = comp['target']['Cardiac Index (L/min/m2)']
        simulated = comp['simulated']['Cardiac Index (L/min/m2)']
        diff = simulated - target
        error = abs(diff / target) * 100 if target != 0 else 0
        ci_errors.append(error)
        print(f"{comp['patient_id']:<10} {target:<15.1f} {simulated:<15.1f} {diff:<+15.1f} {error:<15.1f}")
    print("-" * 70)
    print(f"{'Mean':<10} {'':<15} {'':<15} {'':<15} {np.mean(ci_errors):<15.1f}")

    # ===== Simulated Vitals Summary =====
    print("\n--- Simulated Vitals Summary ---")
    print(f"{'Patient':<10} {'PaO2':<12} {'PaCO2':<12} {'SvO2 (%)':<12} {'HR':<12} {'MAP':<12} {'sPAP':<12}")
    print(f"{'':<10} {'(mmHg)':<12} {'(mmHg)':<12} {'':<12} {'(bpm)':<12} {'(mmHg)':<12} {'(mmHg)':<12}")
    print("-" * 82)
    for comp in comparisons:
        sim = comp['simulated']
        print(f"{comp['patient_id']:<10} "
              f"{sim['PaO2 (mmHg)']:<12.1f} "
              f"{sim['PaCO2 (mmHg)']:<12.1f} "
              f"{sim['SvO2 (%)']:<12.1f} "
              f"{sim['HR (bpm)']:<12.0f} "
              f"{sim['MAP (mmHg)']:<12.1f} "
              f"{sim['sPAP (mmHg)']:<12.1f}")

    # ===== Summary Statistics =====
    print("\n--- Summary Statistics ---")
    pao2_vals = [c['simulated']['PaO2 (mmHg)'] for c in comparisons]
    paco2_vals = [c['simulated']['PaCO2 (mmHg)'] for c in comparisons]
    svo2_vals = [c['simulated']['SvO2 (%)'] for c in comparisons]

    print(f"  SaO2 Mean Error:           {np.mean(sao2_errors):.1f}%")
    print(f"  Cardiac Index Mean Error:  {np.mean(ci_errors):.1f}%")
    print(f"  Simulated PaO2 Range:      {np.min(pao2_vals):.1f} - {np.max(pao2_vals):.1f} mmHg (Median: {np.median(pao2_vals):.1f})")
    print(f"  Simulated PaCO2 Range:     {np.min(paco2_vals):.1f} - {np.max(paco2_vals):.1f} mmHg (Median: {np.median(paco2_vals):.1f})")
    print(f"  Simulated SvO2 Range:      {np.min(svo2_vals):.1f} - {np.max(svo2_vals):.1f}% (Median: {np.median(svo2_vals):.1f})")


def save_comparison_table(comparisons):
    """
    Save comparison table to CSV file.

    Args:
        comparisons: List of comparison dicts from create_patient_state
    """
    csv_path = os.path.join(OUTPUT_DIR, "SchmidtEtAl_StateComparison.csv")
    print(f"\n  Saving comparison table to: {csv_path}")

    header = [
        'Patient',
        'Target SaO2 (%)', 'Simulated SaO2 (%)', 'SaO2 Error (%)',
        'Target CI (L/min/m2)', 'Simulated CI (L/min/m2)', 'CI Error (%)',
        'Target Hb (g/dL)',
        'Simulated PaO2 (mmHg)', 'Simulated PaCO2 (mmHg)', 'Simulated SvO2 (%)',
        'Simulated HR (bpm)', 'Simulated MAP (mmHg)', 'Simulated CO (L/min)', 'Simulated sPAP (mmHg)'
    ]

    rows = []
    for comp in comparisons:
        target = comp['target']
        sim = comp['simulated']

        sao2_error = abs(sim['SaO2 (%)'] - target['SaO2 (%)']) / target['SaO2 (%)'] * 100
        ci_error = abs(sim['Cardiac Index (L/min/m2)'] - target['Cardiac Index (L/min/m2)']) / target['Cardiac Index (L/min/m2)'] * 100

        rows.append([
            comp['patient_id'],
            target['SaO2 (%)'], sim['SaO2 (%)'], sao2_error,
            target['Cardiac Index (L/min/m2)'], sim['Cardiac Index (L/min/m2)'], ci_error,
            target['Hb (g/dL)'],
            sim['PaO2 (mmHg)'], sim['PaCO2 (mmHg)'], sim['SvO2 (%)'],
            sim['HR (bpm)'], sim['MAP (mmHg)'], sim['CO (L/min)'], sim['sPAP (mmHg)']
        ])

    with open(csv_path, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(header)
        writer.writerows(rows)


def step_2_run_protocols():
    """
    Step 2: Run pump flow and sweep gas protocols for all patients.
    """
    print("\n" + "=" * 70)
    print("STEP 2: RUN PROTOCOLS")
    print("=" * 70)

    os.makedirs(RESULTS_DIR, exist_ok=True)

    # Load patient data
    patients = load_patient_data()
    if not patients:
        return None, None

    # Setup data requests
    data_requests, idx = setup_data_requests()

    # Collect results
    pump_flow_results = []
    sweep_gas_results = []

    for patient in patients:
        patient_id = patient['id']
        state_file = os.path.join(STATES_DIR, f"Patient{patient_id}_ARDS_ECMO.json")

        if not os.path.exists(state_file):
            print(f"  WARNING: State file not found for Patient {patient_id}, skipping...")
            continue

        # Run pump flow protocol
        pf_result = run_pump_flow_protocol(patient, state_file, data_requests, idx)
        if pf_result:
            pump_flow_results.append(pf_result)

        # Run sweep gas protocol
        sg_result = run_sweep_gas_protocol(patient, state_file, data_requests, idx)
        if sg_result:
            sweep_gas_results.append(sg_result)

    # Save combined results to CSV
    if pump_flow_results:
        save_pump_flow_results(pump_flow_results)

    if sweep_gas_results:
        save_sweep_gas_results(sweep_gas_results)

    return pump_flow_results, sweep_gas_results


def save_pump_flow_results(results):
    """
    Save pump flow protocol results to CSV.
    """
    csv_path = os.path.join(RESULTS_DIR, "SchmidtEtAl_PumpFlowResults.csv")
    print(f"\n  Saving pump flow results to: {csv_path}")

    # Create header (matches digitized CSV format for easy comparison)
    header = ['Patient', 'ECMO Flow (%)', 'ECMO Flow (L/min)', 'Location',
              'PO2 (mmHg)', 'SO2 (%)', 'PCO2 (mmHg)']

    rows = []
    for result in results:
        patient_id = result['patient_id']
        for i, flow in enumerate(result['flow_levels']):
            pct = result['flow_percentages'][i]
            # Right Atrium
            rows.append([
                patient_id, pct, flow, 'Right Atrium',
                result['right_atrium']['PO2'][i],
                result['right_atrium']['SO2'][i],
                result['right_atrium']['PCO2'][i]
            ])
            # Pulmonary Artery
            rows.append([
                patient_id, pct, flow, 'Pulmonary Artery',
                result['pulmonary_artery']['PO2'][i],
                result['pulmonary_artery']['SO2'][i],
                result['pulmonary_artery']['PCO2'][i]
            ])
            # Peripheral Artery
            rows.append([
                patient_id, pct, flow, 'Peripheral Artery',
                result['peripheral_artery']['PO2'][i],
                result['peripheral_artery']['SO2'][i],
                result['peripheral_artery']['PCO2'][i]
            ])

    with open(csv_path, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(header)
        writer.writerows(rows)


def save_sweep_gas_results(results):
    """
    Save sweep gas protocol results to CSV.
    """
    csv_path = os.path.join(RESULTS_DIR, "SchmidtEtAl_SweepGasFlowResults.csv")
    print(f"  Saving sweep gas results to: {csv_path}")

    header = ['Patient', 'Sweep Gas Flow (L/min)', 'PaO2 (mmHg)', 'PaCO2 (mmHg)', 'SPAP (mmHg)']

    rows = []
    for result in results:
        patient_id = result['patient_id']
        for i, sweep in enumerate(result['sweep_levels']):
            rows.append([
                patient_id, sweep,
                result['PaO2'][i],
                result['PaCO2'][i],
                result['SPAP'][i]
            ])

    with open(csv_path, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(header)
        writer.writerows(rows)


def step_3_compare_results():
    """
    Step 3: Compare simulated results with digitized publication data.
    """
    print("\n" + "=" * 70)
    print("STEP 3: COMPARE RESULTS")
    print("=" * 70)

    # Load simulated results
    pump_flow_csv = os.path.join(RESULTS_DIR, "SchmidtEtAl_PumpFlowResults.csv")
    sweep_gas_csv = os.path.join(RESULTS_DIR, "SchmidtEtAl_SweepGasFlowResults.csv")

    # Check if simulation results exist
    has_pump_flow = os.path.exists(pump_flow_csv)
    has_sweep_gas = os.path.exists(sweep_gas_csv)

    if not has_pump_flow and not has_sweep_gas:
        print("  ERROR: No simulation results found. Run Step 2 first.")
        return

    # Compare pump flow results
    if has_pump_flow:
        compare_pump_flow_results(pump_flow_csv)

    # Compare sweep gas results
    if has_sweep_gas:
        compare_sweep_gas_results(sweep_gas_csv)


def compare_pump_flow_results(sim_csv_path):
    """
    Compare simulated pump flow results with digitized publication data.
    """
    print("\n=== Comparing Pump Flow Results ===")

    # Load simulated data
    sim_df = pd.read_csv(sim_csv_path)

    # Load digitized data
    if not DIGITIZED_PUMP_FLOW_FILE.exists():
        print(f"  WARNING: Digitized pump flow data not found: {DIGITIZED_PUMP_FLOW_FILE}")
        return

    dig_df = pd.read_csv(DIGITIZED_PUMP_FLOW_FILE)

    # Create comparison plots
    fig, axes = plt.subplots(3, 3, figsize=(15, 12))
    fig.suptitle('Pump Flow Study: Simulation vs Schmidt et al. Data', fontsize=14, fontweight='bold')

    locations = ['Right Atrium', 'Pulmonary Artery', 'Peripheral Artery']
    metrics = ['PO2', 'SO2', 'PCO2']
    metric_labels = {'PO2': 'PO₂ (mmHg)', 'SO2': 'SO₂ (%)', 'PCO2': 'PCO₂ (mmHg)'}

    for i, location in enumerate(locations):
        for j, metric in enumerate(metrics):
            ax = axes[i, j]

            # Get digitized data for this location/metric
            dig_loc = dig_df[dig_df['Location'] == location].sort_values('ECMO Flow (%)', ascending=False)

            # Box plot statistics from digitized data
            positions = dig_loc['ECMO Flow (%)'].values
            unit = 'mmHg' if metric != 'SO2' else '%'

            q1 = dig_loc[f'{metric} Q1 ({unit})'].values
            median = dig_loc[f'{metric} Median ({unit})'].values
            q3 = dig_loc[f'{metric} Q3 ({unit})'].values
            min_val = dig_loc[f'{metric} Min ({unit})'].values
            max_val = dig_loc[f'{metric} Max ({unit})'].values

            # Create box plots from digitized statistics
            for k, pos in enumerate(positions):
                bp_data = [[min_val[k], q1[k], median[k], q3[k], max_val[k]]]
                bp = ax.boxplot(bp_data, positions=[pos], widths=5,
                               patch_artist=True, whis=[0, 100])
                bp['boxes'][0].set_facecolor('lightblue')
                bp['boxes'][0].set_alpha(0.7)

            # Get simulated data for this location/metric
            sim_loc = sim_df[sim_df['Location'] == location]

            # Calculate statistics per flow level using percentage column
            sim_positions = []
            sim_medians = []
            sim_q1 = []
            sim_q3 = []

            for flow_pct in PUMP_FLOW_PERCENTAGES:
                flow_data = sim_loc[sim_loc['ECMO Flow (%)'] == flow_pct]
                if len(flow_data) > 0:
                    col_name = f'{metric} ({"mmHg" if metric != "SO2" else "%"})'
                    values = flow_data[col_name].values
                    sim_positions.append(flow_pct)
                    sim_medians.append(np.median(values))
                    sim_q1.append(np.percentile(values, 25))
                    sim_q3.append(np.percentile(values, 75))

            # Plot simulated results
            if sim_positions:
                ax.plot(sim_positions, sim_medians, 'ro-', markersize=8, linewidth=2, label='Simulation')
                ax.fill_between(sim_positions, sim_q1, sim_q3, alpha=0.2, color='red')

            ax.set_xlabel('ECMO Flow (%)' if i == 2 else '')
            ax.set_ylabel(metric_labels[metric] if j == 0 else '')
            ax.set_title(f'{location} - {metric}' if i == 0 else '')
            ax.set_xlim(110, 30)  # Reversed x-axis
            ax.grid(True, alpha=0.3)

            if i == 0 and j == 0:
                ax.legend(loc='best')

    plt.tight_layout()
    output_path = os.path.join(RESULTS_DIR, "PumpFlowComparison.png")
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    print(f"  Saved comparison plot: {output_path}")

    # Print numerical comparison
    print("\n  Numerical Comparison (Simulation Median vs Publication Median):")
    for location in locations:
        print(f"\n  {location}:")
        for metric in metrics:
            dig_loc = dig_df[dig_df['Location'] == location].sort_values('ECMO Flow (%)', ascending=False)
            sim_loc = sim_df[sim_df['Location'] == location]

            unit = 'mmHg' if metric != 'SO2' else '%'
            col_name = f'{metric} ({unit})'

            print(f"    {metric}:")
            for i, flow_pct in enumerate(PUMP_FLOW_PERCENTAGES):
                flow_lpm = PUMP_FLOW_LEVELS[i]
                pub_median = dig_loc[dig_loc['ECMO Flow (%)'] == flow_pct][f'{metric} Median ({unit})'].values
                sim_data = sim_loc[sim_loc['ECMO Flow (%)'] == flow_pct][col_name].values

                if len(pub_median) > 0 and len(sim_data) > 0:
                    sim_median = np.median(sim_data)
                    diff = sim_median - pub_median[0]
                    print(f"      {flow_pct}% ({flow_lpm:.1f} L/min): Pub={pub_median[0]:.1f}, Sim={sim_median:.1f}, Diff={diff:+.1f}")


def compare_sweep_gas_results(sim_csv_path):
    """
    Compare simulated sweep gas results with digitized publication data.
    """
    print("\n=== Comparing Sweep Gas Flow Results ===")

    # Load simulated data
    sim_df = pd.read_csv(sim_csv_path)

    # Load digitized data
    if not DIGITIZED_SWEEP_GAS_FILE.exists():
        print(f"  WARNING: Digitized sweep gas data not found: {DIGITIZED_SWEEP_GAS_FILE}")
        return

    dig_df = pd.read_csv(DIGITIZED_SWEEP_GAS_FILE)

    # Create comparison plots
    fig, axes = plt.subplots(1, 3, figsize=(15, 5))
    fig.suptitle('Sweep Gas Flow Study: Simulation vs Schmidt et al. Data', fontsize=14, fontweight='bold')

    metrics = ['PaO2', 'PaCO2', 'SPAP']
    metric_labels = {'PaO2': 'PaO₂ (mmHg)', 'PaCO2': 'PaCO₂ (mmHg)', 'SPAP': 'sPAP (mmHg)'}

    for i, metric in enumerate(metrics):
        ax = axes[i]

        # Get digitized data
        positions = dig_df['Sweep Gas Flow (L/min)'].values
        q1 = dig_df[f'{metric} Q1 (mmHg)'].values
        median = dig_df[f'{metric} Median (mmHg)'].values
        q3 = dig_df[f'{metric} Q3 (mmHg)'].values
        min_val = dig_df[f'{metric} Min (mmHg)'].values
        max_val = dig_df[f'{metric} Max (mmHg)'].values

        # Create box plots from digitized statistics
        for k, pos in enumerate(positions):
            bp_data = [[min_val[k], q1[k], median[k], q3[k], max_val[k]]]
            bp = ax.boxplot(bp_data, positions=[pos], widths=0.8,
                           patch_artist=True, whis=[0, 100])
            bp['boxes'][0].set_facecolor('lightblue')
            bp['boxes'][0].set_alpha(0.7)

        # Calculate simulated statistics per sweep level
        sim_positions = []
        sim_medians = []
        sim_q1 = []
        sim_q3 = []

        for sweep in SWEEP_GAS_LEVELS:
            sweep_data = sim_df[sim_df['Sweep Gas Flow (L/min)'] == sweep]
            if len(sweep_data) > 0:
                values = sweep_data[f'{metric} (mmHg)'].values
                sim_positions.append(sweep)
                sim_medians.append(np.median(values))
                sim_q1.append(np.percentile(values, 25))
                sim_q3.append(np.percentile(values, 75))

        # Plot simulated results
        if sim_positions:
            ax.plot(sim_positions, sim_medians, 'ro-', markersize=8, linewidth=2, label='Simulation')
            ax.fill_between(sim_positions, sim_q1, sim_q3, alpha=0.2, color='red')

        ax.set_xlabel('Sweep Gas Flow (L/min)')
        ax.set_ylabel(metric_labels[metric])
        ax.set_xlim(12, 0)  # Reversed x-axis
        ax.grid(True, alpha=0.3)

        if i == 0:
            ax.legend(loc='best')

    plt.tight_layout()
    output_path = os.path.join(RESULTS_DIR, "SweepGasFlowComparison.png")
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    print(f"  Saved comparison plot: {output_path}")

    # Print numerical comparison
    print("\n  Numerical Comparison (Simulation Median vs Publication Median):")
    for metric in metrics:
        print(f"\n  {metric}:")
        for sweep in SWEEP_GAS_LEVELS:
            pub_median = dig_df[dig_df['Sweep Gas Flow (L/min)'] == sweep][f'{metric} Median (mmHg)'].values
            sim_data = sim_df[sim_df['Sweep Gas Flow (L/min)'] == sweep][f'{metric} (mmHg)'].values

            if len(pub_median) > 0 and len(sim_data) > 0:
                sim_median = np.median(sim_data)
                diff = sim_median - pub_median[0]
                print(f"    {sweep:.0f} L/min: Pub={pub_median[0]:.1f}, Sim={sim_median:.1f}, Diff={diff:+.1f}")


def main():
    """
    Main entry point for the Schmidt et al. Digital Twins analysis.
    """
    print("=" * 70)
    print("SCHMIDT ET AL. DIGITAL TWINS - ECMO MODEL VALIDATION")
    print("=" * 70)
    print(f"Using Pulse Version {version()}-{hash()}")

    # Report which steps will be run
    print("\nSteps to run:")
    if RUN_STEP_1_CREATE_STATES:
        print("  1. Create patient states with ARDS and ECMO")
    if RUN_STEP_2_RUN_PROTOCOLS:
        print("  2. Run pump flow and sweep gas protocols")
    if RUN_STEP_3_COMPARE_RESULTS:
        print("  3. Compare results with publication data")

    if not (RUN_STEP_1_CREATE_STATES or RUN_STEP_2_RUN_PROTOCOLS or RUN_STEP_3_COMPARE_RESULTS):
        print("\nNo steps selected. Set at least one RUN_STEP_* flag to True.")
        return

    # Step 1: Create patient states
    if RUN_STEP_1_CREATE_STATES:
        step_1_create_patient_states()

    # Step 2: Run protocols
    if RUN_STEP_2_RUN_PROTOCOLS:
        step_2_run_protocols()

    # Step 3: Compare results
    if RUN_STEP_3_COMPARE_RESULTS:
        step_3_compare_results()

    # Summary
    print("\n" + "=" * 70)
    print("ANALYSIS COMPLETE")
    print("=" * 70)
    print(f"Results saved to: {OUTPUT_DIR}")

    # Show plots
    plt.show()


if __name__ == "__main__":
    main()
