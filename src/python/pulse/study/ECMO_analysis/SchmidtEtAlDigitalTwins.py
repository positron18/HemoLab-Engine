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
   - ECMO flow decreased from 100% -> 80% -> 60% -> 40% of max
   - Flow values: 5.8 -> 4.6 -> 3.5 -> 2.4 L/min
   - FdO2 = 100%, Sweep gas = 10 L/min (kept at maximum)
   - Measured at: Right atrium, Pulmonary artery, Peripheral artery
   - Metrics: PO2, SO2, PCO2

2. FdO2 Reduction Trial (Fig E2 - supplementary):
   - FdO2 reduced from 100% -> 90% -> 80% -> 70% -> 60% -> 50% -> 40%
   - ECMO flow and sweep gas at maximum
   - Measured at: Right atrium, Pulmonary artery, Peripheral artery
   - Metrics: PO2, SO2, PCO2

3. Sweep Gas Flow Reduction Trial (Fig 3):
   - Sweep gas lowered: 10 -> 8 -> 6 -> 4 -> 2 L/min
   - ECMO flow and FdO2 at maximum
   - Measured: PaO2, PaCO2, sPAP (systolic pulmonary arterial pressure)

Steps:
1. Load patient data and create stabilized states with ARDS and ECMO
2. Run the Schmidt et al. protocols to generate comparison data
3. Compare simulated results with digitized publication data
"""

import csv
import multiprocessing
import os
import pandas as pd
import numpy as np
import matplotlib.pyplot as plt
from pathlib import Path
from plottable import Table, ColumnDefinition

from pulse.engine.PulseEngine import PulseEngine, version, git_hash
from pulse.cdm.engine import SEDataRequestManager, SEDataRequest, SEAdvanceUntilStable
from pulse.cdm.patient import SEPatient, SEPatientConfiguration, eSex
from pulse.cdm.patient_actions import SEDyspnea, SEIntubation, eIntubationType, \
    SEAcuteRespiratoryDistressSyndromeExacerbation, SERespiratoryMechanicsConfiguration, \
    SERespiratoryMechanicsModification, SEAcuteAnemia, SEPulmonaryShuntExacerbation
from pulse.cdm.physiology import eLungCompartment
from pulse.cdm.mechanical_ventilator import eSwitch, eDriverWaveform
from pulse.cdm.mechanical_ventilator_actions import SEMechanicalVentilatorVolumeControl, \
    eMechanicalVentilator_VolumeControlMode
from pulse.cdm.extracorporeal_membrane_oxygenation_device import \
    eExtracorporealMembraneOxygenationDevice_CannulationLocation
from pulse.cdm.extracorporeal_membrane_oxygenation_device_actions import \
    SEExtracorporealMembraneOxygenationDeviceConfiguration
from pulse.cdm.scalars import AreaUnit, FrequencyUnit, LengthUnit, MassUnit, MassPerVolumeUnit, PressureUnit, \
    TimeUnit, VolumeUnit, VolumePerTimeUnit, VolumePerTimePressureUnit, VolumePerTimeAreaUnit, \
    VolumePerPressureUnit, AmountPerVolumeUnit, PressureTimePerVolumeUnit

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
DIGITIZED_FIO2_FILE = SCRIPT_DIR / "ShmidtEtAl_DigitizedFiO2.csv"

# Oxygen content calculation method
# When True: Use publication formulas: CaO2 = 1.36*Hb*SaO2 + 0.0031*PaO2, DO2 = CO*CaO2*10
# When False: Use Pulse engine's direct ArterialOxygenContent and OxygenDelivery outputs
USE_PUBLICATION_O2_FORMULAS = True

# ARDS Settings
# The publication doesn't specify exact ARDS severity, so we tune this to match
# clinical observations (PaO2/FiO2 ratio indicates severe ARDS)
ARDS_SEVERITY_DEFAULT = 0.9  # Starting severity, may need tuning per patient

# ECMO Circuit Settings (Quadrox PLS oxygenator + RotaFlow pump)
# Cannulation locations for VV-ECMO (femoral-jugular / femoral-subclavian in paper: drain IVC, return RA)
ECMO_INLET_LOCATION = eExtracorporealMembraneOxygenationDevice_CannulationLocation.InferiorVenaCava
ECMO_OUTLET_LOCATION = eExtracorporealMembraneOxygenationDevice_CannulationLocation.RightAtrium

# Oxygenator diffusing capacities (Quadrox PLS specs)
ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY = 0.53  # mL/min/mmHg
ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY = 14.0  # mL/min/mmHg
ECMO_SUPPLY_PRESSURE = 0.0  # mmHg

# Circuit volumes (mL)
ECMO_PUMP_VOLUME = 32  # RotaFlow pump volume
ECMO_OXYGENATOR_LIQUID_VOLUME = 250  # Quadrox PLS liquid volume
ECMO_OXYGENATOR_GAS_VOLUME = 215  # Quadrox PLS gas volume
ECMO_INFUSER_VOLUME = 0.01  # mL (No infuser)
ECMO_DRAINAGE_CANNULA_VOLUME = 18  # mL
ECMO_RETURN_CANNULA_VOLUME = 4  # mL
ECMO_DRAINAGE_LIMB_VOLUME = 71  # mL
ECMO_RETURN_LIMB_VOLUME = 71  # mL
ECMO_INLET_PROBE_VOLUME = 5  # mL
ECMO_OUTLET_PROBE_VOLUME = 5  # mL

# Circuit resistances (mmHg-min/L)
ECMO_DRAINAGE_CANNULA_RESISTANCE = 8.0
ECMO_RETURN_CANNULA_RESISTANCE = 22.0
ECMO_DRAINAGE_LIMB_RESISTANCE = 1.5
ECMO_RETURN_LIMB_RESISTANCE = 1.5
ECMO_OXYGENATOR_RESISTANCE = 10.0

# Ventilator I:E ratio for calculating inspiratory period and flow
VENTILATOR_IE_RATIO = 2.0  # I:E ratio of 1:2 (typical for ARDS lung-protective ventilation)

# Protocol timing settings (from Schmidt et al. - 10 min stabilization at each setting)
STABILIZATION_TIME_PER_SETTING_S = 600  # 10 minutes per setting change

# Pump flow levels from the study (Schmidt et al.)
# Paper: "ECMO flow was gradually decreased from 100 to 80 to 60, and finally to 40%"
# Each patient uses their own baseline flow from Table 1 (mean 5.8 +/- 0.8 L/min)
PUMP_FLOW_PERCENTAGES = [100, 80, 60, 40]  # Percentages as specified in the paper

# Sweep gas flow levels from the study (L/min)
# Paper: "sweep gas flow was gradually lowered to 10, 8, 6, 4, and finally to 2 L/min"
SWEEP_GAS_LEVELS = [10.0, 8.0, 6.0, 4.0, 2.0]  # L/min

# FdO2 levels from the study (for FdO2 reduction trial - Fig E2)
# Paper: "FdO2 was gradually reduced from 100 to 90, 80, 70, 60, 50, and finally to 40%"
FIO2_ECMO_LEVELS = [1.0, 0.9, 0.8, 0.7, 0.6, 0.5, 0.4]  # Fraction (100% to 40%)

# Maximum sweep gas flow used during pump flow study
SWEEP_GAS_MAX = 10.0  # L/min - kept at maximum during pump flow study

# Data logging interval
DATA_LOGGING_INTERVAL_S = 1  # seconds


def configure_ecmo_circuit(ecmo_settings):
    """
    Configure all ECMO circuit parameters (volumes and resistances).
    This sets up the Quadrox PLS oxygenator + RotaFlow pump circuit.

    Args:
        ecmo_settings: SEExtracorporealMembraneOxygenationDeviceSettings object
    """
    # Cannulation locations
    ecmo_settings.set_inlet_location(ECMO_INLET_LOCATION)
    ecmo_settings.set_outlet_location(ECMO_OUTLET_LOCATION)

    # Oxygenator diffusing capacities
    ecmo_settings.get_oxygen_membrane_diffusing_capacity().set_value(
        ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_carbon_dioxide_membrane_diffusing_capacity().set_value(
        ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_supply_pressure().set_value(ECMO_SUPPLY_PRESSURE, PressureUnit.mmHg)

    # Circuit volumes
    ecmo_settings.get_pump_volume().set_value(ECMO_PUMP_VOLUME, VolumeUnit.mL)
    ecmo_settings.get_oxygenator_liquid_volume().set_value(ECMO_OXYGENATOR_LIQUID_VOLUME, VolumeUnit.mL)
    ecmo_settings.get_oxygenator_gas_volume().set_value(ECMO_OXYGENATOR_GAS_VOLUME, VolumeUnit.mL)
    ecmo_settings.get_infuser_volume().set_value(ECMO_INFUSER_VOLUME, VolumeUnit.mL)
    ecmo_settings.get_drainage_cannula_volume().set_value(ECMO_DRAINAGE_CANNULA_VOLUME, VolumeUnit.mL)
    ecmo_settings.get_return_cannula_volume().set_value(ECMO_RETURN_CANNULA_VOLUME, VolumeUnit.mL)
    ecmo_settings.get_drainage_limb_volume().set_value(ECMO_DRAINAGE_LIMB_VOLUME, VolumeUnit.mL)
    ecmo_settings.get_return_limb_volume().set_value(ECMO_RETURN_LIMB_VOLUME, VolumeUnit.mL)
    ecmo_settings.get_inlet_probe_volume().set_value(ECMO_INLET_PROBE_VOLUME, VolumeUnit.mL)
    ecmo_settings.get_outlet_probe_volume().set_value(ECMO_OUTLET_PROBE_VOLUME, VolumeUnit.mL)

    # Circuit resistances
    ecmo_settings.get_drainage_cannula_resistance().set_value(
        ECMO_DRAINAGE_CANNULA_RESISTANCE, PressureTimePerVolumeUnit.mmHg_min_Per_L)
    ecmo_settings.get_return_cannula_resistance().set_value(
        ECMO_RETURN_CANNULA_RESISTANCE, PressureTimePerVolumeUnit.mmHg_min_Per_L)
    ecmo_settings.get_drainage_limb_resistance().set_value(
        ECMO_DRAINAGE_LIMB_RESISTANCE, PressureTimePerVolumeUnit.mmHg_min_Per_L)
    ecmo_settings.get_return_limb_resistance().set_value(
        ECMO_RETURN_LIMB_RESISTANCE, PressureTimePerVolumeUnit.mmHg_min_Per_L)
    ecmo_settings.get_oxygenator_resistance().set_value(
        ECMO_OXYGENATOR_RESISTANCE, PressureTimePerVolumeUnit.mmHg_min_Per_L)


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

        # ===== Oxygenator Gas Exhaust (gas circuit outflow) =====
        SEDataRequest.create_gas_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceOxygenatorGas", "CarbonDioxide", "VolumeFraction"),
        SEDataRequest.create_gas_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceOxygenatorGas", "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg),

        # ===== Pulmonary pressures =====
        SEDataRequest.create_physiology_request("PulmonarySystolicArterialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("PulmonaryDiastolicArterialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("PulmonaryMeanArterialPressure", unit=PressureUnit.mmHg),

        # ===== Cardiovascular Vitals =====
        SEDataRequest.create_physiology_request("HeartRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("OxygenSaturation"),  # SpO2
        SEDataRequest.create_physiology_request("MeanArterialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("CardiacOutput", unit=VolumePerTimeUnit.L_Per_min),
        SEDataRequest.create_physiology_request("CardiacIndex", unit=VolumePerTimeAreaUnit.L_Per_min_m2),
        SEDataRequest.create_patient_request("SkinSurfaceArea", unit=AreaUnit.m2),

        # ===== Blood Chemistry =====
        SEDataRequest.create_physiology_request("ArterialOxygenContent"),  # CaO2 (unitless, multiply by 100 for mL O2/dL)
        SEDataRequest.create_physiology_request("MixedVenousOxygenContent"),  # CvO2 (unitless, multiply by 100 for mL O2/dL)
        SEDataRequest.create_physiology_request("OxygenDelivery", unit=VolumePerTimeUnit.mL_Per_min),  # DO2
        SEDataRequest.create_physiology_request("Hematocrit"),
        SEDataRequest.create_physiology_request("BloodPH"),
        SEDataRequest.create_substance_request(
            "Hemoglobin", "BloodConcentration", unit=MassPerVolumeUnit.g_Per_dL),

        # ===== Lactate (Compartment Substances) =====
        SEDataRequest.create_liquid_compartment_substance_request(
            "Aorta", "Lactate", "Molarity", unit=AmountPerVolumeUnit.mmol_Per_L),

        # ===== Respiratory (Physiology) =====
        SEDataRequest.create_physiology_request("TidalVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("HorowitzIndex", unit=PressureUnit.mmHg),  # P/F Ratio
        SEDataRequest.create_physiology_request("EndTidalCarbonDioxidePressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("TotalPulmonaryVentilation", unit=VolumePerTimeUnit.L_Per_min),  # Minute ventilation
        SEDataRequest.create_physiology_request("TotalRespiratoryModelCompliance", unit=VolumePerPressureUnit.mL_Per_cmH2O),
        SEDataRequest.create_physiology_request("PhysiologicShuntFraction"),  # Qs/Qt

        # ===== Mechanical Ventilator Outputs =====
        SEDataRequest.create_mechanical_ventilator_request("TidalVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_mechanical_ventilator_request("RespirationRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_mechanical_ventilator_request("ExtrinsicPositiveEndExpiratoryPressure", unit=PressureUnit.cmH2O),
        SEDataRequest.create_mechanical_ventilator_request("TotalPositiveEndExpiratoryPressure", unit=PressureUnit.cmH2O),
        SEDataRequest.create_mechanical_ventilator_request("PeakInspiratoryPressure", unit=PressureUnit.cmH2O),
        SEDataRequest.create_mechanical_ventilator_request("PlateauPressure", unit=PressureUnit.cmH2O),
        SEDataRequest.create_mechanical_ventilator_request("MeanAirwayPressure", unit=PressureUnit.cmH2O),
        SEDataRequest.create_mechanical_ventilator_request("InspiratoryExpiratoryRatio"),
        SEDataRequest.create_mechanical_ventilator_request("TotalPulmonaryVentilation", unit=VolumePerTimeUnit.L_Per_min),
        SEDataRequest.create_mechanical_ventilator_request("EndTidalCarbonDioxidePressure", unit=PressureUnit.mmHg),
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
        'ECMO_ExhaustCO2Frac': 14,  # Oxygenator gas exhaust CO2 volume fraction (unitless)
        'ECMO_ExhaustCO2': 15,      # Oxygenator gas exhaust CO2 partial pressure (mmHg)
        'SPAP': 16,       # Systolic Pulmonary Artery Pressure
        'DPAP': 17,       # Diastolic Pulmonary Artery Pressure
        'MPAP': 18,       # Mean Pulmonary Artery Pressure
        'HR': 19,
        'SpO2': 20,
        'MAP': 21,
        'CO': 22,
        'CI': 23,         # Cardiac Index
        'BSA': 24,        # Body Surface Area (m2)
        'CaO2': 25,       # Arterial Oxygen Content (mL O2/dL)
        'CvO2': 26,       # Mixed Venous Oxygen Content (mL O2/dL)
        'DO2': 27,        # Oxygen Delivery (mL/min)
        'Hct': 28,        # Hematocrit
        'pH': 29,         # Blood pH
        'Hb': 30,         # Hemoglobin (g/dL)
        'Lactate': 31,    # Lactate (mmol/L)
        'VT': 32,         # Tidal Volume (mL) - physiology
        'RR': 33,         # Respiration Rate (/min) - physiology
        'PFRatio': 34,    # Horowitz Index / P/F Ratio (mmHg)
        'ETCO2': 35,      # End-Tidal CO2 (mmHg) - physiology
        'MinuteVent': 36, # Minute Ventilation (L/min) - physiology
        'RespCompliance': 37,  # Respiratory Compliance (mL/cmH2O)
        'ShuntFraction': 38,  # Physiologic Shunt Fraction (Qs/Qt)
        # Mechanical Ventilator outputs
        'MV_VT': 39,      # Ventilator Tidal Volume (mL)
        'MV_RR': 40,      # Ventilator Respiration Rate (/min)
        'MV_PEEP': 41,    # Ventilator Extrinsic PEEP (cmH2O)
        'MV_TotalPEEP': 42,  # Ventilator Total PEEP (cmH2O)
        'MV_PIP': 43,     # Ventilator Peak Inspiratory Pressure (cmH2O)
        'MV_Pplat': 44,   # Ventilator Plateau Pressure (cmH2O)
        'MV_MeanPaw': 45, # Ventilator Mean Airway Pressure (cmH2O)
        'MV_IE': 46,      # Ventilator I:E Ratio
        'MV_MinuteVent': 47,  # Ventilator Minute Ventilation (L/min)
        'MV_ETCO2': 48,   # Ventilator End-Tidal CO2 (mmHg)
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
            'cao2pa_mlo2dl': float(row['CaO2PA (mLO2/dL)']),  # Pulmonary artery O2 content
            'cao2_mlo2dl': float(row['CaO2 (mLO2/dL)']),  # Arterial O2 content
            'do2_mlminm2': float(row['DO2 (ml/min/m2)']),  # Oxygen delivery (indexed)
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
    patient_config.disable_bounds(True) # Allow out of bounds patients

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

    # Stabilize
    print(f"  Run for 10s to ensure initialization...")
    pulse.advance_time_s(10)

    # Apply acute anemia to match target hemoglobin
    # Get baseline Hb from the engine and calculate reduction factor
    target_hb = patient['hb_gdl']
    engine_data = pulse.pull_data()
    baseline_hb = engine_data[idx['Hb']]
    if target_hb < baseline_hb:
        anemia_reduction = 1.0 - (target_hb / baseline_hb)
        print(f"  Applying acute anemia: Target Hb={target_hb:.1f}g/dL, Baseline={baseline_hb:.1f}g/dL, Reduction={anemia_reduction:.2f}")
        anemia = SEAcuteAnemia()
        anemia.get_reduction_factor().set_value(anemia_reduction)
        pulse.process_action(anemia)
    else:
        print(f"  No anemia needed: Target Hb={target_hb:.1f}g/dL >= Baseline={baseline_hb:.1f}g/dL")

    # Apply apnea (patient needs mechanical ventilation)
    dyspnea = SEDyspnea()
    dyspnea.get_tidal_volume_severity().set_value(1.0)
    pulse.process_action(dyspnea)

    # Intubate patient
    intubation = SEIntubation()
    intubation.set_type(eIntubationType.Tracheal)
    pulse.process_action(intubation)

    # Configure mechanical ventilator with patient-specific settings
    # Calculate appropriate inspiratory period and flow based on RR and VT
    breath_period_s = 60.0 / patient['rr_per_min']  # Total breath cycle time (s)
    inspiratory_period_s = breath_period_s / (1.0 + VENTILATOR_IE_RATIO)  # Inspiratory time (s)

    # Calculate flow to deliver VT during the inspiratory period
    # Flow (L/min) = VT (mL) / inspiratory_period (s) * 60 / 1000
    ventilator_flow_lpm = (patient['vt_ml'] / inspiratory_period_s) * 60.0 / 1000.0
    # Give it a little extra flow to make sure to achieve VT
    ventilator_flow_lpm += 0.5

    print(f"  Setting up ventilator: VT={patient['vt_ml']:.0f}mL, PEEP={patient['peep_cmh2o']:.0f}cmH2O, "
          f"RR={patient['rr_per_min']:.0f}/min, FiO2={patient['fio2_pct']:.0f}%")
    print(f"    Calculated: I:E=1:{VENTILATOR_IE_RATIO:.0f}, Ti={inspiratory_period_s:.2f}s, Flow={ventilator_flow_lpm:.1f}L/min")

    ventilator = SEMechanicalVentilatorVolumeControl()
    ventilator.set_connection(eSwitch.On)
    ventilator.set_mode(eMechanicalVentilator_VolumeControlMode.ContinuousMandatoryVentilation)
    ventilator.set_inspiration_waveform(eDriverWaveform.Square)
    ventilator.get_inspiratory_period().set_value(inspiratory_period_s, TimeUnit.s)
    ventilator.get_flow().set_value(ventilator_flow_lpm, VolumePerTimeUnit.L_Per_min)
    ventilator.get_tidal_volume().set_value(patient['vt_ml'], VolumeUnit.mL)
    ventilator.get_fraction_inspired_oxygen().set_value(patient['fio2_pct'] / 100.0)
    ventilator.get_positive_end_expired_pressure().set_value(patient['peep_cmh2o'], PressureUnit.cmH2O)
    ventilator.get_respiration_rate().set_value(patient['rr_per_min'], FrequencyUnit.Per_min)
    pulse.process_action(ventilator)

    # Configure ECMO with patient-specific settings
    print(f"  Setting up ECMO: Flow={patient['ecmo_flow_lpm']:.1f}L/min")

    ecmo_config = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    ecmo_settings = ecmo_config.get_settings()
    configure_ecmo_circuit(ecmo_settings)
    ecmo_settings.get_pump_flow().set_value(patient['ecmo_flow_lpm'], VolumePerTimeUnit.L_Per_min)
    ecmo_settings.get_fraction_of_inspired_oxygen().set_value(1.0)  # 100% O2 for ECMO
    # Set sweep gas to a nominal value (will be varied in the protocol)
    ecmo_settings.get_sweep_gas_flow().set_value(6.0, VolumePerTimeUnit.L_Per_min)
    pulse.process_action(ecmo_config)

    # Apply ARDS
    # Higher severity for lower SaO2 values
    # The patients have SaO2 values from 93-100%, indicating they're on ECMO support
    # We need to simulate the underlying severe ARDS that required ECMO
    ards_severity = ARDS_SEVERITY_DEFAULT

    print(f"  Applying ARDS: Severity={ards_severity:.2f}")
    ards = SEAcuteRespiratoryDistressSyndromeExacerbation()
    ards.get_severity(eLungCompartment.LeftLung).set_value(ards_severity)
    ards.get_severity(eLungCompartment.RightLung).set_value(ards_severity)
    pulse.process_action(ards)

    # Increase alveolar dead space
    # resp_mod = SERespiratoryMechanicsModification()
    # modifiers = resp_mod.get_modifiers()
    # modifiers.get_volume_increment(eLungCompartment.LeftLung).set_value(100.0, VolumeUnit.mL)
    # modifiers.get_volume_increment(eLungCompartment.RightLung).set_value(100.0, VolumeUnit.mL)
    # pulse.process_action(resp_mod)

    # Apply increased pulmonary shunting (common in severe ARDS)
    # Compute physiologic shunt fraction (Qs/Qt) from patient O2 content data
    fio2_fraction = patient['fio2_pct'] / 100.0  # Convert % to fraction
    hb = patient['hb_gdl']
    cao2 = patient['cao2_mlo2dl']  # Arterial O2 content
    cvo2 = patient['cao2pa_mlo2dl']  # Pulmonary artery O2 content (mixed venous)
    paco2 = 33.0  # mmHg, assumed if not provided

    # Estimate alveolar PO2: PAO2 = FiO2 * (Patm - PH2O) - PaCO2/RQ
    pao2 = fio2_fraction * (760 - 47) - paco2 / 0.8

    # Compute ideal end-capillary O2 content (assuming 100% saturation)
    # CcO2 = 1.34 * Hb * SaO2 + 0.0031 * PO2, with SaO2 = 1.0
    cco2 = 1.34 * hb + 0.0031 * pao2

    # Compute shunt fraction: Qs/Qt = (CcO2 - CaO2) / (CcO2 - CvO2)
    denominator = cco2 - cvo2
    if abs(denominator) < 0.01:  # CaO2PA ~= CcO2, treat as Qs/Qt ~= 1
        shunt_fraction = 1.0
    else:
        shunt_fraction = (cco2 - cao2) / denominator
        # Clamp to [0, 1]
        shunt_fraction = max(0.0, min(1.0, shunt_fraction))

    # Severity = shunt_fraction
    shunt_severity = shunt_fraction
    print(f"  Applying pulmonary shunt: Qs/Qt={shunt_fraction:.2f}, Severity={shunt_severity:.2f}")
    shunt = SEPulmonaryShuntExacerbation()
    shunt.get_severity().set_value(shunt_severity)
    pulse.process_action(shunt)

    # Set respiratory compliance based on patient's ventilator data
    # Static Compliance = VT / (Pplat - PEEP)
    driving_pressure = patient['pplat_cmh2o'] - patient['peep_cmh2o']
    if driving_pressure > 0:
        total_compliance_mL_Per_cmH2O = patient['vt_ml'] / driving_pressure
        # Each lung side gets half of the total compliance
        side_compliance_mL_Per_cmH2O = total_compliance_mL_Per_cmH2O / 2.0

        print(f"  Setting respiratory compliance: Total={total_compliance_mL_Per_cmH2O:.1f} mL/cmH2O "
              f"(VT={patient['vt_ml']:.0f}mL, Pplat={patient['pplat_cmh2o']:.0f}cmH2O, "
              f"PEEP={patient['peep_cmh2o']:.0f}cmH2O, deltaP={driving_pressure:.0f}cmH2O)")

        resp_config = SERespiratoryMechanicsConfiguration()
        resp_mechanics = resp_config.get_settings()
        resp_mechanics.set_active(eSwitch.On)

        # Set left lung compliance curve (constant compliance across all volumes)
        left_curve = resp_mechanics.get_left_compliance_curve()
        left_segment = left_curve.add_constant_segment()
        left_segment.get_begin_volume().set_value(float("-inf"), VolumeUnit.mL)
        left_segment.get_end_volume().set_value(float("inf"), VolumeUnit.mL)
        left_segment.get_compliance().set_value(side_compliance_mL_Per_cmH2O, VolumePerPressureUnit.mL_Per_cmH2O)

        # Set right lung compliance curve (constant compliance across all volumes)
        right_curve = resp_mechanics.get_right_compliance_curve()
        right_segment = right_curve.add_constant_segment()
        right_segment.get_begin_volume().set_value(float("-inf"), VolumeUnit.mL)
        right_segment.get_end_volume().set_value(float("inf"), VolumeUnit.mL)
        right_segment.get_compliance().set_value(side_compliance_mL_Per_cmH2O, VolumePerPressureUnit.mL_Per_cmH2O)

        pulse.process_action(resp_config)
    else:
        print(f"  WARNING: Cannot calculate compliance - driving pressure <= 0 "
              f"(Pplat={patient['pplat_cmh2o']:.0f}, PEEP={patient['peep_cmh2o']:.0f})")

    # Stabilize
    print(f"  Advance until homeostasis is achieved...")
    adv_stable = SEAdvanceUntilStable()
    pulse.process_action(adv_stable)

    # Stabilize
    print(f"  Run for 10s to ensure updated outputs...")
    pulse.advance_time_s(10)

    # Check stabilized values
    results = pulse.pull_data()

    # Cardiovascular
    final_sao2 = results[idx['Art_SO2']] * 100
    final_pao2 = results[idx['Art_PO2']]
    final_paco2 = results[idx['Art_PCO2']]
    final_hr = results[idx['HR']]
    final_map = results[idx['MAP']]
    final_co = results[idx['CO']]
    final_ci = results[idx['CI']]
    final_spap = results[idx['SPAP']]
    final_svo2 = results[idx['RA_SO2']] * 100  # Mixed venous O2 sat

    # Blood Chemistry
    final_hct = results[idx['Hct']] * 100  # Hematocrit (as %)
    final_ph = results[idx['pH']]      # Blood pH
    final_hb = results[idx['Hb']]      # Hemoglobin (g/dL)
    final_bsa = results[idx['BSA']]    # Body surface area (m2)
    final_lactate = results[idx['Lactate']]  # Lactate (mmol/L)

    # Oxygen content and delivery - choose calculation method
    if USE_PUBLICATION_O2_FORMULAS:
        # Publication formula: CaO2 = 1.36*Hb*SaO2 + 0.0031*PaO2 (mL O2/dL)
        # where SaO2 is fraction (0-1), Hb in g/dL, PaO2 in mmHg
        final_cao2 = 1.36 * final_hb * (final_sao2 / 100.0) + 0.0031 * final_pao2
        # Publication formula: DO2 = CO*CaO2*10 (mL/min)
        # where CO in L/min, CaO2 in mL O2/dL
        final_do2 = final_co * final_cao2 * 10
        # For CvO2, use same formula with mixed venous values
        final_cvo2 = 1.36 * final_hb * (final_svo2 / 100.0) + 0.0031 * results[idx['RA_PO2']]
    else:
        # Use Pulse engine's direct outputs
        # Note: ArterialOxygenContent and MixedVenousOxygenContent are stored as unitless fractions
        # (multiplied by 0.01 internally), so we multiply by 100 to get mL O2/dL
        final_cao2 = results[idx['CaO2']] * 100  # Arterial O2 content (mL O2/dL)
        final_cvo2 = results[idx['CvO2']] * 100  # Mixed venous O2 content (mL O2/dL)
        final_do2 = results[idx['DO2']]    # Oxygen delivery (mL/min)

    # Respiratory (physiology)
    final_vt = results[idx['VT']]      # Tidal volume (mL)
    final_rr = results[idx['RR']]      # Respiration rate (/min)
    final_pf_ratio = results[idx['PFRatio']]  # P/F ratio (mmHg)
    final_etco2 = results[idx['ETCO2']]  # End-tidal CO2 (mmHg)
    final_minute_vent = results[idx['MinuteVent']]  # Minute ventilation (L/min)
    final_resp_compliance = results[idx['RespCompliance']]  # Respiratory compliance (mL/cmH2O)
    final_shunt_fraction = results[idx['ShuntFraction']]  # Physiologic shunt fraction (Qs/Qt)

    # Mechanical Ventilator outputs
    mv_vt = results[idx['MV_VT']]          # Ventilator VT (mL)
    mv_rr = results[idx['MV_RR']]          # Ventilator RR (/min)
    mv_peep = results[idx['MV_PEEP']]      # Ventilator extrinsic PEEP (cmH2O)
    mv_total_peep = results[idx['MV_TotalPEEP']]  # Ventilator total PEEP (cmH2O)
    mv_pip = results[idx['MV_PIP']]        # Ventilator PIP (cmH2O)
    mv_pplat = results[idx['MV_Pplat']]    # Ventilator Pplat (cmH2O)
    mv_mean_paw = results[idx['MV_MeanPaw']]  # Ventilator mean airway pressure (cmH2O)
    mv_ie = results[idx['MV_IE']]          # Ventilator I:E ratio
    mv_minute_vent = results[idx['MV_MinuteVent']]  # Ventilator minute ventilation (L/min)
    mv_etco2 = results[idx['MV_ETCO2']]    # Ventilator ETCO2 (mmHg)

    # ECMO outputs
    ecmo_blood_flow = results[idx['ECMO_BloodFlow']]  # ECMO blood flow (L/min)
    ecmo_sweep_flow = results[idx['ECMO_SweepFlow']]  # ECMO sweep gas flow (L/min)

    # Calculate DO2 index (indexed by body surface area)
    final_do2_idx = final_do2 / final_bsa  # mL/min/m2

    # Calculate target compliance from patient data
    target_driving_pressure = patient['pplat_cmh2o'] - patient['peep_cmh2o']
    target_compliance = patient['vt_ml'] / target_driving_pressure if target_driving_pressure > 0 else 0

    print(f"  Final values: SaO2={final_sao2:.1f}%, PaO2={final_pao2:.1f}mmHg, "
          f"PaCO2={final_paco2:.1f}mmHg, HR={final_hr:.0f}bpm")
    print(f"  Target SaO2={patient['sao2_pct']:.1f}%, CI={patient['cardiac_index']:.1f}L/min/m2, "
          f"Hb={patient['hb_gdl']:.1f}g/dL")
    print(f"  Ventilator outputs: VT={mv_vt:.0f}mL, RR={mv_rr:.0f}/min, PEEP={mv_peep:.0f}cmH2O, "
          f"PIP={mv_pip:.0f}cmH2O, Pplat={mv_pplat:.0f}cmH2O")
    print(f"  Respiratory compliance: Target={target_compliance:.1f}mL/cmH2O, "
          f"Simulated={final_resp_compliance:.1f}mL/cmH2O")
    o2_method = "publication formula" if USE_PUBLICATION_O2_FORMULAS else "Pulse direct"
    print(f"  O2 content ({o2_method}): CaO2={final_cao2:.1f}mL/dL, DO2={final_do2:.0f}mL/min, "
          f"DO2i={final_do2_idx:.0f}mL/min/m2")

    # Save state
    state_file = os.path.join(STATES_DIR, f"Patient{patient_id}_ARDS_ECMO.json")
    print(f"  Saving state to: {state_file}")
    pulse.serialize_to_file(state_file)

    pulse.clear()

    # Return comparison data
    comparison = {
        'patient_id': patient_id,
        'target': {
            # Patient demographics (not compared, just displayed)
            'Sex': 'M' if patient['sex'] == eSex.Male else 'F',
            'Age (years)': patient['age_years'],
            'Height (cm)': patient['height_cm'],
            'Weight (kg)': patient['weight_kg'],
            # Ventilator settings from patient data
            'VT (mL)': patient['vt_ml'],
            'RR (/min)': patient['rr_per_min'],
            'PEEP (cmH2O)': patient['peep_cmh2o'],
            'Pplat (cmH2O)': patient['pplat_cmh2o'],
            'FiO2 (%)': patient['fio2_pct'],
            # Calculated respiratory compliance: C = VT / (Pplat - PEEP)
            'Resp Compliance (mL/cmH2O)': target_compliance,
            # Calculated shunt fraction (Qs/Qt) from O2 content data
            'Shunt Fraction': shunt_fraction,
            # ECMO settings from patient data
            'ECMO Flow (L/min)': patient['ecmo_flow_lpm'],
            'ECMO Sweep Gas Flow (L/min)': 6.0,  # Initial sweep gas setting
            'ECMO FdO2 (%)': 100.0,  # ECMO oxygenator FdO2 (100% per protocol)
            # Measured outcomes to compare
            'SaO2 (%)': patient['sao2_pct'],
            'Cardiac Index (L/min/m2)': patient['cardiac_index'],
            'Hb (g/dL)': patient['hb_gdl'],
            'CaO2 (mL O2/dL)': patient['cao2_mlo2dl'],
            'CaO2PA (mL O2/dL)': patient['cao2pa_mlo2dl'],
            'DO2 (mL/min/m2)': patient['do2_mlminm2'],
            'Lactate (mmol/L)': patient['lactate'],
        },
        'simulated': {
            # Cardiovascular
            'SaO2 (%)': final_sao2,
            'Cardiac Index (L/min/m2)': final_ci,
            'CO (L/min)': final_co,
            'HR (bpm)': final_hr,
            'MAP (mmHg)': final_map,
            'sPAP (mmHg)': final_spap,
            # Blood Chemistry
            'Hb (g/dL)': final_hb,
            'CaO2 (mL O2/dL)': final_cao2,
            'CvO2 (mL O2/dL)': final_cvo2,
            'DO2 (mL/min/m2)': final_do2_idx,
            'Hematocrit (%)': final_hct,
            'Blood pH': final_ph,
            'Lactate (mmol/L)': final_lactate,
            # Respiratory (physiology)
            'PaO2 (mmHg)': final_pao2,
            'PaCO2 (mmHg)': final_paco2,
            'SvO2 (%)': final_svo2,
            'VT (mL)': final_vt,
            'RR (/min)': final_rr,
            'P/F Ratio (mmHg)': final_pf_ratio,
            'ETCO2 (mmHg)': final_etco2,
            'Minute Ventilation (L/min)': final_minute_vent,
            'Resp Compliance (mL/cmH2O)': final_resp_compliance,
            'Shunt Fraction': final_shunt_fraction,
            # Mechanical Ventilator outputs
            'MV VT (mL)': mv_vt,
            'MV RR (/min)': mv_rr,
            'MV PEEP (cmH2O)': mv_peep,
            'MV Total PEEP (cmH2O)': mv_total_peep,
            'MV PIP (cmH2O)': mv_pip,
            'MV Pplat (cmH2O)': mv_pplat,
            'MV Mean Paw (cmH2O)': mv_mean_paw,
            'MV I:E Ratio': mv_ie,
            'MV Minute Vent (L/min)': mv_minute_vent,
            'MV ETCO2 (mmHg)': mv_etco2,
            'MV FiO2 (%)': patient['fio2_pct'],  # FiO2 is set as input, so matches target
            # ECMO outputs
            'ECMO Flow (L/min)': ecmo_blood_flow,
            'ECMO Sweep Gas Flow (L/min)': ecmo_sweep_flow,
            'ECMO FdO2 (%)': 100.0,  # ECMO FdO2 is always 100% per protocol
        }
    }

    return {'state_file': state_file, 'comparison': comparison}


def run_pump_flow_protocol(patient, state_file, data_requests, idx):
    """
    Run the pump flow protocol for a single patient.
    Varies ECMO blood flow at 100%, 80%, 60%, 40% of patient's baseline while maintaining sweep gas.

    Args:
        patient: Dict with patient parameters (includes ecmo_flow_lpm as baseline)
        state_file: Path to the patient's stabilized state
        data_requests: List of data requests
        idx: Data request index mapping

    Returns:
        dict: Results at each flow level
    """
    patient_id = patient['id']
    baseline_flow = patient['ecmo_flow_lpm']  # Use patient's individual baseline flow

    print(f"\n=== Running Pump Flow Protocol for Patient {patient_id} ===")
    print(f"  Patient baseline ECMO flow: {baseline_flow:.1f} L/min")
    print(f"  Protocol: Step down to {PUMP_FLOW_PERCENTAGES}% of baseline")

    if not os.path.exists(state_file):
        print(f"  ERROR: State file not found: {state_file}")
        return None

    # Calculate flow levels for this patient
    flow_levels = [baseline_flow * pct / 100.0 for pct in PUMP_FLOW_PERCENTAGES]
    print(f"  Flow levels: {[f'{f:.2f}' for f in flow_levels]} L/min")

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
    # Per Schmidt et al.: FdO2 = 100%, sweep gas = 10 L/min (maximum) during pump flow study
    ecmo_config = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    ecmo_settings = ecmo_config.get_settings()
    configure_ecmo_circuit(ecmo_settings)
    ecmo_settings.get_fraction_of_inspired_oxygen().set_value(1.0)  # 100% O2
    # Set sweep gas to MAXIMUM (10 L/min) for pump flow study per protocol
    ecmo_settings.get_sweep_gas_flow().set_value(SWEEP_GAS_MAX, VolumePerTimeUnit.L_Per_min)

    # Explicitly set baseline ECMO blood flow before starting protocol
    print(f"\n  Setting baseline ECMO blood flow to {baseline_flow:.1f} L/min...")
    ecmo_settings.get_pump_flow().set_value(baseline_flow, VolumePerTimeUnit.L_Per_min)
    pulse.process_action(ecmo_config)

    # Brief stabilization at baseline
    pulse.advance_time_s(STABILIZATION_TIME_PER_SETTING_S)
    baseline_data = pulse.pull_data()
    actual_baseline_flow = baseline_data[idx['ECMO_BloodFlow']]
    print(f"  Actual ECMO blood flow at baseline: {actual_baseline_flow:.2f} L/min (target: {baseline_flow:.1f} L/min)")

    results = {
        'patient_id': patient_id,
        'baseline_flow': baseline_flow,
        'flow_levels': [],
        'flow_percentages': [],
        'right_atrium': {'PO2': [], 'SO2': [], 'PCO2': []},
        'pulmonary_artery': {'PO2': [], 'SO2': [], 'PCO2': []},
        'peripheral_artery': {'PO2': [], 'SO2': [], 'PCO2': []},
    }

    # Run through flow levels (100%, 80%, 60%, 40% of patient's baseline)
    print(f"\n  Starting pump flow step-down protocol...")
    for pct, target_flow in zip(PUMP_FLOW_PERCENTAGES, flow_levels):
        print(f"\n  Setting ECMO flow to {pct}% of baseline ({target_flow:.2f} L/min)...")

        ecmo_settings.get_pump_flow().set_value(target_flow, VolumePerTimeUnit.L_Per_min)
        pulse.process_action(ecmo_config)

        # Let stabilize (10 min per Schmidt et al. protocol)
        pulse.advance_time_s(STABILIZATION_TIME_PER_SETTING_S)

        # Record results
        data = pulse.pull_data()

        # Log actual achieved ECMO flow
        actual_flow = data[idx['ECMO_BloodFlow']]
        flow_diff = actual_flow - target_flow
        print(f"    Achieved ECMO flow: {actual_flow:.2f} L/min (target: {target_flow:.2f}, diff: {flow_diff:+.2f})")

        results['flow_levels'].append(actual_flow)  # Store actual achieved flow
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

        print(f"    RA:  PO2={data[idx['RA_PO2']]:.1f} mmHg, SO2={data[idx['RA_SO2']]*100:.1f}%, PCO2={data[idx['RA_PCO2']]:.1f} mmHg")
        print(f"    PA:  PO2={data[idx['PA_PO2']]:.1f} mmHg, SO2={data[idx['PA_SO2']]*100:.1f}%, PCO2={data[idx['PA_PCO2']]:.1f} mmHg")
        print(f"    Art: PO2={data[idx['Art_PO2']]:.1f} mmHg, SO2={data[idx['Art_SO2']]*100:.1f}%, PCO2={data[idx['Art_PCO2']]:.1f} mmHg")

    pulse.clear()
    return results


def run_sweep_gas_protocol(patient, state_file, data_requests, idx):
    """
    Run the sweep gas flow protocol for a single patient.
    Varies sweep gas flow at 10, 8, 6, 4, 2 L/min while maintaining blood flow at patient's baseline.

    Args:
        patient: Dict with patient parameters (includes ecmo_flow_lpm as baseline)
        state_file: Path to the patient's stabilized state
        data_requests: List of data requests
        idx: Data request index mapping

    Returns:
        dict: Results at each sweep gas level
    """
    patient_id = patient['id']
    baseline_flow = patient['ecmo_flow_lpm']  # Use patient's individual baseline flow
    baseline_sweep_gas = SWEEP_GAS_LEVELS[0]  # Use initial baseline sweep gas flow

    print(f"\n=== Running Sweep Gas Protocol for Patient {patient_id} ===")
    print(f"  ECMO blood flow held at patient baseline: {baseline_flow:.1f} L/min")
    print(f"  Protocol: Sweep gas step down from {SWEEP_GAS_LEVELS[0]:.0f} to {SWEEP_GAS_LEVELS[-1]:.0f} L/min")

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
    # Per Schmidt et al.: ECMO flow and FdO2 at maximum during sweep gas study
    ecmo_config = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    ecmo_settings = ecmo_config.get_settings()
    configure_ecmo_circuit(ecmo_settings)
    # Use patient's baseline flow
    ecmo_settings.get_pump_flow().set_value(baseline_flow, VolumePerTimeUnit.L_Per_min)
    ecmo_settings.get_fraction_of_inspired_oxygen().set_value(1.0)  # 100% O2

    # Explicitly set baseline ECMO sweep gas flow before starting protocol
    print(f"\n  Setting baseline ECMO sweep gas flow to {baseline_sweep_gas:.1f} L/min...")
    ecmo_settings.get_sweep_gas_flow().set_value(baseline_sweep_gas, VolumePerTimeUnit.L_Per_min)
    pulse.process_action(ecmo_config)

    # Brief stabilization at baseline
    pulse.advance_time_s(STABILIZATION_TIME_PER_SETTING_S)
    baseline_data = pulse.pull_data()
    actual_baseline_sweep_gas_flow = baseline_data[idx['ECMO_SweepFlow']]
    print(f"  Actual ECMO sweep gas flow at baseline: {actual_baseline_sweep_gas_flow:.2f} L/min (target: {baseline_sweep_gas:.1f} L/min)")

    results = {
        'patient_id': patient_id,
        'baseline_flow': baseline_flow,
        'sweep_levels': [],
        'PaO2': [],
        'PaCO2': [],
        'SPAP': [],
        'ExhaustCO2': [],       # Oxygenator gas outlet CO2 partial pressure (mmHg)
        'ExhaustCO2Frac': [],   # Oxygenator gas outlet CO2 volume fraction (unitless)
    }

    # Run through sweep gas levels (10, 8, 6, 4, 2 L/min)
    print(f"\n  Starting sweep gas step-down protocol...")
    for sweep in SWEEP_GAS_LEVELS:
        print(f"\n  Setting sweep gas flow to {sweep:.1f} L/min...")

        ecmo_settings.get_sweep_gas_flow().set_value(sweep, VolumePerTimeUnit.L_Per_min)
        pulse.process_action(ecmo_config)

        # Let stabilize (10 min per Schmidt et al. protocol)
        pulse.advance_time_s(STABILIZATION_TIME_PER_SETTING_S)

        # Record results
        data = pulse.pull_data()

        # Log actual achieved flows
        actual_blood_flow = data[idx['ECMO_BloodFlow']]
        actual_sweep_flow = data[idx['ECMO_SweepFlow']]
        print(f"    Achieved ECMO blood flow: {actual_blood_flow:.2f} L/min (target: {baseline_flow:.1f})")
        print(f"    Achieved sweep gas flow: {actual_sweep_flow:.2f} L/min (target: {sweep:.1f})")

        results['sweep_levels'].append(sweep)
        results['PaO2'].append(data[idx['Art_PO2']])
        results['PaCO2'].append(data[idx['Art_PCO2']])
        results['SPAP'].append(data[idx['SPAP']])
        results['ExhaustCO2'].append(data[idx['ECMO_ExhaustCO2']])
        results['ExhaustCO2Frac'].append(data[idx['ECMO_ExhaustCO2Frac']])

        print(f"    PaO2={data[idx['Art_PO2']]:.1f} mmHg, PaCO2={data[idx['Art_PCO2']]:.1f} mmHg, "
              f"SPAP={data[idx['SPAP']]:.1f} mmHg")
        print(f"    Oxygenator exhaust CO2: {data[idx['ECMO_ExhaustCO2']]:.2f} mmHg "
              f"({data[idx['ECMO_ExhaustCO2Frac']]*100:.2f}% vol frac)")

    pulse.clear()
    return results


def run_fio2_protocol(patient, state_file, data_requests, idx):
    """
    Run the FdO2 reduction protocol for a single patient.
    Varies FdO2 from 100% down to 40% while maintaining blood flow and sweep gas at maximum.

    Args:
        patient: Dict with patient parameters (includes ecmo_flow_lpm as baseline)
        state_file: Path to the patient's stabilized state
        data_requests: List of data requests
        idx: Data request index mapping

    Returns:
        dict: Results at each FiO2 level
    """
    patient_id = patient['id']
    baseline_flow = patient['ecmo_flow_lpm']  # Use patient's individual baseline flow

    print(f"\n=== Running FiO2 Protocol for Patient {patient_id} ===")
    print(f"  ECMO blood flow held at patient baseline: {baseline_flow:.1f} L/min")
    print(f"  Sweep gas flow held at maximum: {SWEEP_GAS_MAX:.0f} L/min")
    print(f"  Protocol: FdO2 step down from 100% to 40%")

    if not os.path.exists(state_file):
        print(f"  ERROR: State file not found: {state_file}")
        return None

    # Initialize engine
    pulse = PulseEngine()
    log_file = os.path.join(OUTPUT_DIR, f"Patient{patient_id}_FiO2Protocol.log")
    pulse.set_log_filename(log_file)
    pulse.log_to_console(False)

    # Setup data request manager
    data_req_mgr = SEDataRequestManager(data_requests)
    csv_file = os.path.join(RESULTS_DIR, f"Patient{patient_id}_FiO2Protocol.csv")
    data_req_mgr.set_results_filename(csv_file)

    # Load state
    if not pulse.serialize_from_file(state_file, data_req_mgr):
        print(f"  ERROR: Failed to load state for Patient {patient_id}")
        return None

    # Configure ECMO for protocol
    # Per Schmidt et al.: ECMO flow and sweep gas at maximum during FdO2 reduction study
    ecmo_config = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    ecmo_settings = ecmo_config.get_settings()
    configure_ecmo_circuit(ecmo_settings)
    ecmo_settings.get_pump_flow().set_value(baseline_flow, VolumePerTimeUnit.L_Per_min)
    ecmo_settings.get_sweep_gas_flow().set_value(SWEEP_GAS_MAX, VolumePerTimeUnit.L_Per_min)

    # Explicitly set baseline FdO2 to 100% before starting protocol
    print(f"\n  Setting baseline FdO2 to 100%...")
    ecmo_settings.get_fraction_of_inspired_oxygen().set_value(1.0)
    pulse.process_action(ecmo_config)

    # Brief stabilization at baseline
    pulse.advance_time_s(STABILIZATION_TIME_PER_SETTING_S)
    baseline_data = pulse.pull_data()
    print(f"  Stabilized at baseline FdO2 = 100%")

    results = {
        'patient_id': patient_id,
        'fio2_levels': [],
        'right_atrium': {'PO2': [], 'SO2': [], 'PCO2': []},
        'pulmonary_artery': {'PO2': [], 'SO2': [], 'PCO2': []},
        'peripheral_artery': {'PO2': [], 'SO2': [], 'PCO2': []},
    }

    # Run through FiO2 levels (100%, 90%, 80%, 70%, 60%, 50%, 40%)
    print(f"\n  Starting FdO2 step-down protocol...")
    for fio2 in FIO2_ECMO_LEVELS:
        fio2_pct = int(fio2 * 100)
        print(f"\n  Setting FdO2 to {fio2_pct}%...")

        ecmo_settings.get_fraction_of_inspired_oxygen().set_value(fio2)
        pulse.process_action(ecmo_config)

        # Let stabilize (10 min per Schmidt et al. protocol)
        pulse.advance_time_s(STABILIZATION_TIME_PER_SETTING_S)

        # Record results
        data = pulse.pull_data()

        results['fio2_levels'].append(fio2_pct)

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

        print(f"    RA:  PO2={data[idx['RA_PO2']]:.1f} mmHg, SO2={data[idx['RA_SO2']]*100:.1f}%, PCO2={data[idx['RA_PCO2']]:.1f} mmHg")
        print(f"    PA:  PO2={data[idx['PA_PO2']]:.1f} mmHg, SO2={data[idx['PA_SO2']]*100:.1f}%, PCO2={data[idx['PA_PCO2']]:.1f} mmHg")
        print(f"    Art: PO2={data[idx['Art_PO2']]:.1f} mmHg, SO2={data[idx['Art_SO2']]*100:.1f}%, PCO2={data[idx['Art_PCO2']]:.1f} mmHg")

    pulse.clear()
    return results


def _create_patient_state_wrapper(args):
    """Wrapper for create_patient_state to work with multiprocessing.Pool.map"""
    patient, data_requests, idx = args
    return create_patient_state(patient, data_requests, idx)


def step_1_create_patient_states():
    """
    Step 1: Create stabilized patient states with ARDS and ECMO.
    Uses multiprocessing to create patient states in parallel.
    """
    print("\n" + "=" * 70)
    print("STEP 1: CREATE PATIENT STATES")
    print("=" * 70)

    os.makedirs(OUTPUT_DIR, exist_ok=True)
    os.makedirs(STATES_DIR, exist_ok=True)
    os.makedirs(RESULTS_DIR, exist_ok=True)

    # Load patient data
    patients = load_patient_data()
    if not patients:
        return []

    # Setup data requests
    data_requests, idx = setup_data_requests()

    # Determine number of processes to use
    num_cpus = multiprocessing.cpu_count()
    num_processes = max(1, num_cpus - 1)  # Leave one CPU free
    num_processes = min(num_processes, len(patients))  # Don't use more processes than patients
    print(f"  Using {num_processes} of {num_cpus} available CPUs for parallel processing")

    # Create argument tuples for each patient
    args_list = [(patient, data_requests, idx) for patient in patients]

    # Create patient states in parallel
    with multiprocessing.Pool(processes=num_processes) as pool:
        results = pool.map(_create_patient_state_wrapper, args_list)

    # Process results
    state_files = []
    comparisons = []
    for patient, result in zip(patients, results):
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
    Print 4 formatted comparison tables of target vs simulated values:
    1. Ventilator Settings
    2. ECMO Settings
    3. Patient Settings
    4. Patient Outcomes

    Args:
        comparisons: List of comparison dicts from create_patient_state
    """
    # Helper function for comparison rows with numeric values
    def print_comparison_section(title, target_key, sim_key):
        print(f"\n--- {title} ---")
        print(f"{'Patient':<10} {'Target':<15} {'Simulated':<15} {'Diff':<15} {'Error (%)':<15}")
        print("-" * 70)
        errors = []
        for comp in comparisons:
            target = comp['target'].get(target_key)
            simulated = comp['simulated'].get(sim_key)
            if target is not None and simulated is not None:
                diff = simulated - target
                error = abs(diff / target) * 100 if target != 0 else 0
                errors.append(error)
                print(f"{comp['patient_id']:<10} {target:<15.1f} {simulated:<15.1f} {diff:<+15.1f} {error:<15.1f}")
            else:
                print(f"{comp['patient_id']:<10} {'N/A':<15} {'N/A':<15} {'N/A':<15} {'N/A':<15}")
        print("-" * 70)
        if errors:
            print(f"{'Mean':<10} {'':<15} {'':<15} {'':<15} {np.mean(errors):<15.1f}")
        return errors

    all_errors = {}

    # =========================================================================
    # TABLE 1: VENTILATOR SETTINGS
    # =========================================================================
    print("\n" + "=" * 110)
    print("TABLE 1: VENTILATOR SETTINGS - Target vs Simulated")
    print("=" * 110)

    all_errors['VT'] = print_comparison_section(
        "Tidal Volume - VT (mL)", 'VT (mL)', 'MV VT (mL)')

    all_errors['RR'] = print_comparison_section(
        "Respiration Rate - RR (/min)", 'RR (/min)', 'MV RR (/min)')

    all_errors['PEEP'] = print_comparison_section(
        "PEEP (cmH2O)", 'PEEP (cmH2O)', 'MV PEEP (cmH2O)')

    all_errors['FiO2'] = print_comparison_section(
        "FiO2 (%)", 'FiO2 (%)', 'MV FiO2 (%)')

    all_errors['Pplat'] = print_comparison_section(
        "Plateau Pressure - Pplat (cmH2O)", 'Pplat (cmH2O)', 'MV Pplat (cmH2O)')

    # =========================================================================
    # TABLE 2: ECMO SETTINGS
    # =========================================================================
    print("\n" + "=" * 110)
    print("TABLE 2: ECMO SETTINGS - Target vs Simulated")
    print("=" * 110)

    all_errors['ECMO Flow'] = print_comparison_section(
        "ECMO Blood Flow (L/min)", 'ECMO Flow (L/min)', 'ECMO Flow (L/min)')

    all_errors['ECMO Sweep'] = print_comparison_section(
        "ECMO Sweep Gas Flow (L/min)", 'ECMO Sweep Gas Flow (L/min)', 'ECMO Sweep Gas Flow (L/min)')

    all_errors['ECMO FdO2'] = print_comparison_section(
        "ECMO FdO2 (%)", 'ECMO FdO2 (%)', 'ECMO FdO2 (%)')

    # =========================================================================
    # TABLE 3: PATIENT SETTINGS
    # =========================================================================
    print("\n" + "=" * 110)
    print("TABLE 3: PATIENT SETTINGS - Target vs Simulated")
    print("=" * 110)

    # Patient demographics (display only, no error calculation)
    print("\n--- Patient Demographics (Reference Only) ---")
    print(f"{'Patient':<10} {'Sex':<8} {'Age (yr)':<12} {'Height (cm)':<14} {'Weight (kg)':<14}")
    print("-" * 58)
    for comp in comparisons:
        target = comp['target']
        print(f"{comp['patient_id']:<10} "
              f"{target['Sex']:<8} "
              f"{target['Age (years)']:<12.0f} "
              f"{target['Height (cm)']:<14.0f} "
              f"{target['Weight (kg)']:<14.0f}")

    all_errors['Compliance'] = print_comparison_section(
        "Respiratory Compliance - Compl (mL/cmH2O)", 'Resp Compliance (mL/cmH2O)', 'Resp Compliance (mL/cmH2O)')

    # Shunt fraction (Qs/Qt) - display as percentage
    print("\n--- Shunt Fraction - Qs/Qt (%) ---")
    print(f"{'Patient':<10} {'Target':<15} {'Simulated':<15} {'Diff':<15} {'Error (%)':<15}")
    print("-" * 70)
    shunt_errors = []
    for comp in comparisons:
        target = comp['target'].get('Shunt Fraction')
        simulated = comp['simulated'].get('Shunt Fraction')
        if target is not None and simulated is not None:
            # Convert to percentage for display
            target_pct = target * 100
            sim_pct = simulated * 100
            diff = sim_pct - target_pct
            error = abs(diff / target_pct) * 100 if target_pct != 0 else 0
            shunt_errors.append(error)
            print(f"{comp['patient_id']:<10} {target_pct:<15.1f} {sim_pct:<15.1f} {diff:<+15.1f} {error:<15.1f}")
        else:
            print(f"{comp['patient_id']:<10} {'N/A':<15} {'N/A':<15} {'N/A':<15} {'N/A':<15}")
    print("-" * 70)
    if shunt_errors:
        print(f"{'Mean':<10} {'':<15} {'':<15} {'':<15} {np.mean(shunt_errors):<15.1f}")
    all_errors['Qs/Qt'] = shunt_errors

    all_errors['Hb'] = print_comparison_section(
        "Hemoglobin - Hb (g/dL)", 'Hb (g/dL)', 'Hb (g/dL)')

    # =========================================================================
    # TABLE 4: PATIENT OUTCOMES
    # =========================================================================
    print("\n" + "=" * 110)
    print("TABLE 4: PATIENT OUTCOMES - Target vs Simulated")
    print("=" * 110)

    all_errors['SaO2'] = print_comparison_section(
        "Arterial Oxygen Saturation - SaO2 (%)", 'SaO2 (%)', 'SaO2 (%)')

    all_errors['CI'] = print_comparison_section(
        "Cardiac Index - CI (L/min/m2)", 'Cardiac Index (L/min/m2)', 'Cardiac Index (L/min/m2)')

    all_errors['CaO2'] = print_comparison_section(
        "Arterial Oxygen Content - CaO2 (mL O2/dL)", 'CaO2 (mL O2/dL)', 'CaO2 (mL O2/dL)')

    # CaO2PA (pulmonary artery) vs CvO2 (mixed venous - similar location)
    print("\n--- Mixed Venous O2 Content - CvO2 (mL O2/dL) ---")
    print(f"{'Patient':<10} {'Target':<15} {'Simulated':<15} {'Diff':<15} {'Error (%)':<15}")
    print("-" * 70)
    cvo2_errors = []
    for comp in comparisons:
        target = comp['target'].get('CaO2PA (mL O2/dL)')
        simulated = comp['simulated'].get('CvO2 (mL O2/dL)')
        if target is not None and simulated is not None:
            diff = simulated - target
            error = abs(diff / target) * 100 if target != 0 else 0
            cvo2_errors.append(error)
            print(f"{comp['patient_id']:<10} {target:<15.1f} {simulated:<15.1f} {diff:<+15.1f} {error:<15.1f}")
    print("-" * 70)
    if cvo2_errors:
        print(f"{'Mean':<10} {'':<15} {'':<15} {'':<15} {np.mean(cvo2_errors):<15.1f}")
    all_errors['CvO2'] = cvo2_errors

    all_errors['DO2'] = print_comparison_section(
        "Oxygen Delivery - DO2 (mL/min/m2)", 'DO2 (mL/min/m2)', 'DO2 (mL/min/m2)')

    all_errors['Lactate'] = print_comparison_section(
        "Lactate (mmol/L)", 'Lactate (mmol/L)', 'Lactate (mmol/L)')

    # =========================================================================
    # SUMMARY STATISTICS
    # =========================================================================
    print("\n" + "=" * 110)
    print("SUMMARY STATISTICS")
    print("=" * 110)

    print(f"\n{'Metric':<20} {'Mean Error (%)':<20} {'Median Error (%)':<20} {'Max Error (%)':<20}")
    print("-" * 80)
    for name, errors in all_errors.items():
        if errors:
            print(f"{name:<20} {np.mean(errors):<20.1f} {np.median(errors):<20.1f} {np.max(errors):<20.1f}")
        else:
            print(f"{name:<20} {'N/A':<20} {'N/A':<20} {'N/A':<20}")

    # Simulated value ranges
    print("\n--- Simulated Value Ranges ---")
    pao2_vals = [c['simulated']['PaO2 (mmHg)'] for c in comparisons]
    paco2_vals = [c['simulated']['PaCO2 (mmHg)'] for c in comparisons]
    svo2_vals = [c['simulated']['SvO2 (%)'] for c in comparisons]
    pf_vals = [c['simulated']['P/F Ratio (mmHg)'] for c in comparisons]

    print(f"  PaO2:      {np.min(pao2_vals):.1f} - {np.max(pao2_vals):.1f} mmHg (Median: {np.median(pao2_vals):.1f})")
    print(f"  PaCO2:     {np.min(paco2_vals):.1f} - {np.max(paco2_vals):.1f} mmHg (Median: {np.median(paco2_vals):.1f})")
    print(f"  SvO2:      {np.min(svo2_vals):.1f} - {np.max(svo2_vals):.1f}% (Median: {np.median(svo2_vals):.1f})")
    print(f"  P/F Ratio: {np.min(pf_vals):.1f} - {np.max(pf_vals):.1f} mmHg (Median: {np.median(pf_vals):.1f})")


def save_comparison_table(comparisons):
    """
    Save 4 comparison tables to separate CSV files:
    1. Ventilator Settings
    2. ECMO Settings
    3. Patient Settings
    4. Patient Outcomes

    Args:
        comparisons: List of comparison dicts from create_patient_state
    """
    os.makedirs(RESULTS_DIR, exist_ok=True)

    def calc_error(target, simulated):
        """Calculate percentage error, handling zero and None values.
        Positive when simulated > target, negative when simulated < target."""
        if target is None or simulated is None or target == 0:
            return None
        return (simulated - target) / target * 100

    # =========================================================================
    # TABLE 1: VENTILATOR SETTINGS
    # =========================================================================
    csv_path_vent = os.path.join(RESULTS_DIR, "SchmidtEtAl_VentilatorSettings.csv")
    print(f"\n  Saving ventilator settings table to: {csv_path_vent}")

    header_vent = [
        'Patient',
        'Target VT (mL)', 'Simulated VT (mL)', 'VT Error (%)',
        'Target RR (/min)', 'Simulated RR (/min)', 'RR Error (%)',
        'Target PEEP (cmH2O)', 'Simulated PEEP (cmH2O)', 'PEEP Error (%)',
        'Target FiO2 (%)', 'Simulated FiO2 (%)', 'FiO2 Error (%)',
        'Target Pplat (cmH2O)', 'Simulated Pplat (cmH2O)', 'Pplat Error (%)',
    ]

    rows_vent = []
    for comp in comparisons:
        target = comp['target']
        sim = comp['simulated']
        rows_vent.append([
            comp['patient_id'],
            target['VT (mL)'], sim['MV VT (mL)'], calc_error(target['VT (mL)'], sim['MV VT (mL)']),
            target['RR (/min)'], sim['MV RR (/min)'], calc_error(target['RR (/min)'], sim['MV RR (/min)']),
            target['PEEP (cmH2O)'], sim['MV PEEP (cmH2O)'], calc_error(target['PEEP (cmH2O)'], sim['MV PEEP (cmH2O)']),
            target['FiO2 (%)'], sim['MV FiO2 (%)'], calc_error(target['FiO2 (%)'], sim['MV FiO2 (%)']),
            target['Pplat (cmH2O)'], sim['MV Pplat (cmH2O)'], calc_error(target['Pplat (cmH2O)'], sim['MV Pplat (cmH2O)']),
        ])

    with open(csv_path_vent, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(header_vent)
        writer.writerows(rows_vent)

    # =========================================================================
    # TABLE 2: ECMO SETTINGS
    # =========================================================================
    csv_path_ecmo = os.path.join(RESULTS_DIR, "SchmidtEtAl_ECMOSettings.csv")
    print(f"  Saving ECMO settings table to: {csv_path_ecmo}")

    header_ecmo = [
        'Patient',
        'Target ECMO Flow (L/min)', 'Simulated ECMO Flow (L/min)', 'ECMO Flow Error (%)',
        'Target Sweep Gas (L/min)', 'Simulated Sweep Gas (L/min)', 'Sweep Gas Error (%)',
        'Target FdO2 (%)', 'Simulated FdO2 (%)', 'FdO2 Error (%)',
    ]

    rows_ecmo = []
    for comp in comparisons:
        target = comp['target']
        sim = comp['simulated']
        rows_ecmo.append([
            comp['patient_id'],
            target['ECMO Flow (L/min)'], sim['ECMO Flow (L/min)'], calc_error(target['ECMO Flow (L/min)'], sim['ECMO Flow (L/min)']),
            target['ECMO Sweep Gas Flow (L/min)'], sim['ECMO Sweep Gas Flow (L/min)'], calc_error(target['ECMO Sweep Gas Flow (L/min)'], sim['ECMO Sweep Gas Flow (L/min)']),
            target['ECMO FdO2 (%)'], sim['ECMO FdO2 (%)'], calc_error(target['ECMO FdO2 (%)'], sim['ECMO FdO2 (%)']),
        ])

    with open(csv_path_ecmo, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(header_ecmo)
        writer.writerows(rows_ecmo)

    # =========================================================================
    # TABLE 3: PATIENT SETTINGS
    # =========================================================================
    csv_path_patient = os.path.join(RESULTS_DIR, "SchmidtEtAl_PatientSettings.csv")
    print(f"  Saving patient settings table to: {csv_path_patient}")

    header_patient = [
        'Patient',
        'Sex', 'Age (years)', 'Height (cm)', 'Weight (kg)',
        'Target Compl (mL/cmH2O)', 'Simulated Compl (mL/cmH2O)', 'Compl Error (%)',
        'Target Qs/Qt (%)', 'Simulated Qs/Qt (%)', 'Qs/Qt Error (%)',
        'Target Hb (g/dL)', 'Simulated Hb (g/dL)', 'Hb Error (%)',
    ]

    rows_patient = []
    for comp in comparisons:
        target = comp['target']
        sim = comp['simulated']
        # Convert shunt fraction to percentage
        target_shunt_pct = target['Shunt Fraction'] * 100 if target['Shunt Fraction'] is not None else None
        sim_shunt_pct = sim['Shunt Fraction'] * 100 if sim['Shunt Fraction'] is not None else None
        rows_patient.append([
            comp['patient_id'],
            target['Sex'], target['Age (years)'], target['Height (cm)'], target['Weight (kg)'],
            target['Resp Compliance (mL/cmH2O)'], sim['Resp Compliance (mL/cmH2O)'], calc_error(target['Resp Compliance (mL/cmH2O)'], sim['Resp Compliance (mL/cmH2O)']),
            target_shunt_pct, sim_shunt_pct, calc_error(target_shunt_pct, sim_shunt_pct),
            target['Hb (g/dL)'], sim['Hb (g/dL)'], calc_error(target['Hb (g/dL)'], sim['Hb (g/dL)']),
        ])

    with open(csv_path_patient, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(header_patient)
        writer.writerows(rows_patient)

    # =========================================================================
    # TABLE 4: PATIENT OUTCOMES
    # =========================================================================
    csv_path_outcomes = os.path.join(RESULTS_DIR, "SchmidtEtAl_PatientOutcomes.csv")
    print(f"  Saving patient outcomes table to: {csv_path_outcomes}")

    header_outcomes = [
        'Patient',
        'Target SaO2 (%)', 'Simulated SaO2 (%)', 'SaO2 Error (%)',
        'Target CI (L/min/m2)', 'Simulated CI (L/min/m2)', 'CI Error (%)',
        'Target CaO2 (mL O2/dL)', 'Simulated CaO2 (mL O2/dL)', 'CaO2 Error (%)',
        'Target CvO2 (mL O2/dL)', 'Simulated CvO2 (mL O2/dL)', 'CvO2 Error (%)',
        'Target DO2 (mL/min/m2)', 'Simulated DO2 (mL/min/m2)', 'DO2 Error (%)',
        'Target Lactate (mmol/L)', 'Simulated Lactate (mmol/L)', 'Lactate Error (%)',
    ]

    rows_outcomes = []
    for comp in comparisons:
        target = comp['target']
        sim = comp['simulated']
        rows_outcomes.append([
            comp['patient_id'],
            target['SaO2 (%)'], sim['SaO2 (%)'], calc_error(target['SaO2 (%)'], sim['SaO2 (%)']),
            target['Cardiac Index (L/min/m2)'], sim['Cardiac Index (L/min/m2)'], calc_error(target['Cardiac Index (L/min/m2)'], sim['Cardiac Index (L/min/m2)']),
            target['CaO2 (mL O2/dL)'], sim['CaO2 (mL O2/dL)'], calc_error(target['CaO2 (mL O2/dL)'], sim['CaO2 (mL O2/dL)']),
            target['CaO2PA (mL O2/dL)'], sim['CvO2 (mL O2/dL)'], calc_error(target['CaO2PA (mL O2/dL)'], sim['CvO2 (mL O2/dL)']),
            target['DO2 (mL/min/m2)'], sim['DO2 (mL/min/m2)'], calc_error(target['DO2 (mL/min/m2)'], sim['DO2 (mL/min/m2)']),
            target['Lactate (mmol/L)'], sim['Lactate (mmol/L)'], calc_error(target['Lactate (mmol/L)'], sim['Lactate (mmol/L)']),
        ])

    with open(csv_path_outcomes, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(header_outcomes)
        writer.writerows(rows_outcomes)

    # Generate visual comparison table images for each table
    create_comparison_table_images(csv_path_vent, csv_path_ecmo, csv_path_patient, csv_path_outcomes)


def _error_color_func(val):
    """Return background color based on error percentage for plottable."""
    if pd.isna(val) or val is None:
        return 'white'
    val = abs(val)
    if val <= 10:
        return '#90EE90'  # Light green
    elif val <= 30:
        return '#FFFF99'  # Light yellow
    else:
        return '#FF9999'  # Light red


def _create_comparison_table_image(csv_path, title, column_groups, output_filename):
    """
    Create a visual comparison table image using plottable with color-coded error cells.

    Color coding based on absolute error percentage:
    - Green: <= 10%
    - Yellow: <= 30%
    - Red: > 30%

    Args:
        csv_path: Path to the CSV file
        title: Title for the table
        column_groups: List of dicts defining column groups:
            {
                'name': 'VT (mL)',           # Group header name
                'columns': [                  # Columns in this group
                    {'col': 'Target VT (mL)', 'label': 'Tgt', 'width': 0.8},
                    {'col': 'Simulated VT (mL)', 'label': 'Sim', 'width': 0.8},
                    {'col': 'VT Error (%)', 'label': 'Err%', 'width': 0.7, 'is_error': True},
                ]
            }
        output_filename: Name of the output PNG file
    """
    from matplotlib.patches import Patch

    # Read the CSV
    df = pd.read_csv(csv_path)

    # Format Patient column
    df['Patient'] = df['Patient'].apply(lambda x: f'P{int(x)}' if pd.notna(x) and not isinstance(x, str) else str(x))
    df = df.set_index('Patient')

    # Build column definitions for plottable
    col_defs = []

    for group in column_groups:
        group_name = group['name']
        for col_info in group['columns']:
            col_name = col_info['col']
            label = col_info.get('label', col_name)
            width = col_info.get('width', 1.0)
            is_error = col_info.get('is_error', False)
            is_text = col_info.get('is_text', False)

            if is_error:
                # Error column with color coding
                col_defs.append(
                    ColumnDefinition(
                        name=col_name,
                        title=label,
                        group=group_name,
                        width=width,
                        textprops={'ha': 'center', 'fontsize': 8},
                        formatter='{:.1f}'.format,
                        cmap=_error_color_func,
                    )
                )
            elif is_text:
                # Text column (like Sex)
                col_defs.append(
                    ColumnDefinition(
                        name=col_name,
                        title=label,
                        group=group_name,
                        width=width,
                        textprops={'ha': 'center', 'fontsize': 8},
                    )
                )
            else:
                # Numeric column without color coding
                col_defs.append(
                    ColumnDefinition(
                        name=col_name,
                        title=label,
                        group=group_name,
                        width=width,
                        textprops={'ha': 'center', 'fontsize': 8},
                        formatter='{:.1f}'.format,
                    )
                )

    # Select only the columns we need
    cols_to_use = [col_info['col'] for group in column_groups for col_info in group['columns']]
    df_display = df[cols_to_use].copy()

    # Calculate figure size
    n_cols = len(cols_to_use)
    n_rows = len(df_display)
    fig_width = 2 + n_cols * 0.9
    fig_height = 1.5 + n_rows * 0.35

    fig, ax = plt.subplots(figsize=(fig_width, fig_height))

    # Create the table using plottable
    table = Table(
        df_display,
        column_definitions=col_defs,
        row_dividers=True,
        col_label_divider=True,
        footer_divider=True,
        textprops={'fontsize': 8},
        row_divider_kw={'linewidth': 0.5, 'linestyle': '-'},
        col_label_divider_kw={'linewidth': 1, 'linestyle': '-'},
        ax=ax,
    )

    # Title
    fig.suptitle(title, fontsize=11, fontweight='bold', y=0.98)

    # Add color legend
    legend_elements = [
        Patch(facecolor='#90EE90', edgecolor='black', label='Error <=10%'),
        Patch(facecolor='#FFFF99', edgecolor='black', label='Error <=30%'),
        Patch(facecolor='#FF9999', edgecolor='black', label='Error >30%')
    ]
    fig.legend(handles=legend_elements, loc='lower center', ncol=3,
               fontsize=8, frameon=True, bbox_to_anchor=(0.5, 0.02))

    plt.tight_layout(rect=[0, 0.08, 1, 0.95])

    # Save the image
    os.makedirs(RESULTS_DIR, exist_ok=True)
    output_path = os.path.join(RESULTS_DIR, output_filename)
    plt.savefig(output_path, dpi=150, bbox_inches='tight', facecolor='white', edgecolor='none')
    plt.close(fig)
    print(f"  Saved comparison table image: {output_path}")


def create_comparison_table_images(csv_path_vent, csv_path_ecmo, csv_path_patient, csv_path_outcomes):
    """
    Create 4 visual comparison table images with color-coded error cells using plottable.

    Args:
        csv_path_vent: Path to the VentilatorSettings CSV file
        csv_path_ecmo: Path to the ECMOSettings CSV file
        csv_path_patient: Path to the PatientSettings CSV file
        csv_path_outcomes: Path to the PatientOutcomes CSV file
    """
    # Table 1: Ventilator Settings
    vent_groups = [
        {
            'name': 'VT (mL)',
            'columns': [
                {'col': 'Target VT (mL)', 'label': 'Tgt'},
                {'col': 'Simulated VT (mL)', 'label': 'Sim'},
                {'col': 'VT Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'RR (/min)',
            'columns': [
                {'col': 'Target RR (/min)', 'label': 'Tgt'},
                {'col': 'Simulated RR (/min)', 'label': 'Sim'},
                {'col': 'RR Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'PEEP (cmH2O)',
            'columns': [
                {'col': 'Target PEEP (cmH2O)', 'label': 'Tgt'},
                {'col': 'Simulated PEEP (cmH2O)', 'label': 'Sim'},
                {'col': 'PEEP Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'FiO2 (%)',
            'columns': [
                {'col': 'Target FiO2 (%)', 'label': 'Tgt'},
                {'col': 'Simulated FiO2 (%)', 'label': 'Sim'},
                {'col': 'FiO2 Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'Pplat (cmH2O)',
            'columns': [
                {'col': 'Target Pplat (cmH2O)', 'label': 'Tgt'},
                {'col': 'Simulated Pplat (cmH2O)', 'label': 'Sim'},
                {'col': 'Pplat Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
    ]
    _create_comparison_table_image(
        csv_path_vent,
        'Table 1: Ventilator Settings - Target vs Simulated',
        vent_groups,
        'VentilatorSettingsTable.png'
    )

    # Table 2: ECMO Settings
    ecmo_groups = [
        {
            'name': 'ECMO Flow (L/min)',
            'columns': [
                {'col': 'Target ECMO Flow (L/min)', 'label': 'Tgt'},
                {'col': 'Simulated ECMO Flow (L/min)', 'label': 'Sim'},
                {'col': 'ECMO Flow Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'Sweep Gas (L/min)',
            'columns': [
                {'col': 'Target Sweep Gas (L/min)', 'label': 'Tgt'},
                {'col': 'Simulated Sweep Gas (L/min)', 'label': 'Sim'},
                {'col': 'Sweep Gas Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'FdO2 (%)',
            'columns': [
                {'col': 'Target FdO2 (%)', 'label': 'Tgt'},
                {'col': 'Simulated FdO2 (%)', 'label': 'Sim'},
                {'col': 'FdO2 Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
    ]
    _create_comparison_table_image(
        csv_path_ecmo,
        'Table 2: ECMO Settings - Target vs Simulated',
        ecmo_groups,
        'ECMOSettingsTable.png'
    )

    # Table 3: Patient Settings
    patient_groups = [
        {
            'name': 'Demographics',
            'columns': [
                {'col': 'Sex', 'label': 'Sex', 'is_text': True},
                {'col': 'Age (years)', 'label': 'Age'},
                {'col': 'Height (cm)', 'label': 'Ht'},
                {'col': 'Weight (kg)', 'label': 'Wt'},
            ]
        },
        {
            'name': 'Compl (mL/cmH2O)',
            'columns': [
                {'col': 'Target Compl (mL/cmH2O)', 'label': 'Tgt'},
                {'col': 'Simulated Compl (mL/cmH2O)', 'label': 'Sim'},
                {'col': 'Compl Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'Qs/Qt (%)',
            'columns': [
                {'col': 'Target Qs/Qt (%)', 'label': 'Tgt'},
                {'col': 'Simulated Qs/Qt (%)', 'label': 'Sim'},
                {'col': 'Qs/Qt Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'Hb (g/dL)',
            'columns': [
                {'col': 'Target Hb (g/dL)', 'label': 'Tgt'},
                {'col': 'Simulated Hb (g/dL)', 'label': 'Sim'},
                {'col': 'Hb Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
    ]
    _create_comparison_table_image(
        csv_path_patient,
        'Table 3: Patient Settings - Target vs Simulated',
        patient_groups,
        'PatientSettingsTable.png'
    )

    # Table 4: Patient Outcomes
    outcomes_groups = [
        {
            'name': 'SaO2 (%)',
            'columns': [
                {'col': 'Target SaO2 (%)', 'label': 'Tgt'},
                {'col': 'Simulated SaO2 (%)', 'label': 'Sim'},
                {'col': 'SaO2 Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'CI (L/min/m2)',
            'columns': [
                {'col': 'Target CI (L/min/m2)', 'label': 'Tgt'},
                {'col': 'Simulated CI (L/min/m2)', 'label': 'Sim'},
                {'col': 'CI Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'CaO2 (mL/dL)',
            'columns': [
                {'col': 'Target CaO2 (mL O2/dL)', 'label': 'Tgt'},
                {'col': 'Simulated CaO2 (mL O2/dL)', 'label': 'Sim'},
                {'col': 'CaO2 Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'CvO2 (mL/dL)',
            'columns': [
                {'col': 'Target CvO2 (mL O2/dL)', 'label': 'Tgt'},
                {'col': 'Simulated CvO2 (mL O2/dL)', 'label': 'Sim'},
                {'col': 'CvO2 Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'DO2 (mL/min/m2)',
            'columns': [
                {'col': 'Target DO2 (mL/min/m2)', 'label': 'Tgt'},
                {'col': 'Simulated DO2 (mL/min/m2)', 'label': 'Sim'},
                {'col': 'DO2 Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
        {
            'name': 'Lactate (mmol/L)',
            'columns': [
                {'col': 'Target Lactate (mmol/L)', 'label': 'Tgt'},
                {'col': 'Simulated Lactate (mmol/L)', 'label': 'Sim'},
                {'col': 'Lactate Error (%)', 'label': 'Err%', 'is_error': True},
            ]
        },
    ]
    _create_comparison_table_image(
        csv_path_outcomes,
        'Table 4: Patient Outcomes - Target vs Simulated',
        outcomes_groups,
        'PatientOutcomesTable.png'
    )


def _run_protocol_wrapper(args):
    """Wrapper for running a single protocol task with multiprocessing.Pool.map"""
    protocol_type, patient, state_file, data_requests, idx = args
    if protocol_type == 'pump_flow':
        return ('pump_flow', run_pump_flow_protocol(patient, state_file, data_requests, idx))
    elif protocol_type == 'sweep_gas':
        return ('sweep_gas', run_sweep_gas_protocol(patient, state_file, data_requests, idx))
    elif protocol_type == 'fio2':
        return ('fio2', run_fio2_protocol(patient, state_file, data_requests, idx))
    return (protocol_type, None)


def step_2_run_protocols():
    """
    Step 2: Run pump flow, sweep gas, and FiO2 protocols for all patients.
    Uses multiprocessing to run all protocol tasks in parallel.
    """
    print("\n" + "=" * 70)
    print("STEP 2: RUN PROTOCOLS")
    print("=" * 70)

    os.makedirs(RESULTS_DIR, exist_ok=True)

    # Load patient data
    patients = load_patient_data()
    if not patients:
        return None, None, None

    # Setup data requests
    data_requests, idx = setup_data_requests()

    # Build list of all protocol tasks (3 protocols x N patients)
    protocol_tasks = []
    for patient in patients:
        patient_id = patient['id']
        state_file = os.path.join(STATES_DIR, f"Patient{patient_id}_ARDS_ECMO.json")

        if not os.path.exists(state_file):
            print(f"  WARNING: State file not found for Patient {patient_id}, skipping...")
            continue

        # Add all three protocol tasks for this patient
        protocol_tasks.append(('pump_flow', patient, state_file, data_requests, idx))
        protocol_tasks.append(('sweep_gas', patient, state_file, data_requests, idx))
        protocol_tasks.append(('fio2', patient, state_file, data_requests, idx))

    if not protocol_tasks:
        print("  ERROR: No protocol tasks to run")
        return None, None, None

    # Determine number of processes to use
    num_cpus = multiprocessing.cpu_count()
    num_processes = max(1, num_cpus - 1)  # Leave one CPU free
    num_processes = min(num_processes, len(protocol_tasks))  # Don't use more processes than tasks
    print(f"  Running {len(protocol_tasks)} protocol tasks using {num_processes} of {num_cpus} available CPUs")

    # Run all protocol tasks in parallel
    with multiprocessing.Pool(processes=num_processes) as pool:
        results = pool.map(_run_protocol_wrapper, protocol_tasks)

    # Collect results by protocol type
    pump_flow_results = []
    sweep_gas_results = []
    fio2_results = []

    for protocol_type, result in results:
        if result is None:
            continue
        if protocol_type == 'pump_flow':
            pump_flow_results.append(result)
        elif protocol_type == 'sweep_gas':
            sweep_gas_results.append(result)
        elif protocol_type == 'fio2':
            fio2_results.append(result)

    # Save combined results to CSV
    if pump_flow_results:
        save_pump_flow_results(pump_flow_results)

    if sweep_gas_results:
        save_sweep_gas_results(sweep_gas_results)

    if fio2_results:
        save_fio2_results(fio2_results)

    return pump_flow_results, sweep_gas_results, fio2_results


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

    header = ['Patient', 'Sweep Gas Flow (L/min)', 'PaO2 (mmHg)', 'PaCO2 (mmHg)', 'SPAP (mmHg)',
              'Oxygenator Exhaust CO2 (mmHg)', 'Oxygenator Exhaust CO2 Volume Fraction']

    rows = []
    for result in results:
        patient_id = result['patient_id']
        for i, sweep in enumerate(result['sweep_levels']):
            rows.append([
                patient_id, sweep,
                result['PaO2'][i],
                result['PaCO2'][i],
                result['SPAP'][i],
                result['ExhaustCO2'][i],
                result['ExhaustCO2Frac'][i],
            ])

    with open(csv_path, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(header)
        writer.writerows(rows)


def save_fio2_results(results):
    """
    Save FiO2 protocol results to CSV.
    """
    csv_path = os.path.join(RESULTS_DIR, "SchmidtEtAl_FiO2Results.csv")
    print(f"  Saving FiO2 results to: {csv_path}")

    # Create header (matches digitized CSV format for easy comparison)
    header = ['Patient', 'FiO2 (%)', 'Location',
              'PO2 (mmHg)', 'SO2 (%)', 'PCO2 (mmHg)']

    rows = []
    for result in results:
        patient_id = result['patient_id']
        for i, fio2 in enumerate(result['fio2_levels']):
            # Right Atrium
            rows.append([
                patient_id, fio2, 'Right Atrium',
                result['right_atrium']['PO2'][i],
                result['right_atrium']['SO2'][i],
                result['right_atrium']['PCO2'][i]
            ])
            # Pulmonary Artery
            rows.append([
                patient_id, fio2, 'Pulmonary Artery',
                result['pulmonary_artery']['PO2'][i],
                result['pulmonary_artery']['SO2'][i],
                result['pulmonary_artery']['PCO2'][i]
            ])
            # Peripheral Artery
            rows.append([
                patient_id, fio2, 'Peripheral Artery',
                result['peripheral_artery']['PO2'][i],
                result['peripheral_artery']['SO2'][i],
                result['peripheral_artery']['PCO2'][i]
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

    os.makedirs(RESULTS_DIR, exist_ok=True)

    # Load simulated results
    pump_flow_csv = os.path.join(RESULTS_DIR, "SchmidtEtAl_PumpFlowResults.csv")
    sweep_gas_csv = os.path.join(RESULTS_DIR, "SchmidtEtAl_SweepGasFlowResults.csv")
    fio2_csv = os.path.join(RESULTS_DIR, "SchmidtEtAl_FiO2Results.csv")

    # Check if simulation results exist
    has_pump_flow = os.path.exists(pump_flow_csv)
    has_sweep_gas = os.path.exists(sweep_gas_csv)
    has_fio2 = os.path.exists(fio2_csv)

    if not has_pump_flow and not has_sweep_gas and not has_fio2:
        print("  ERROR: No simulation results found. Run Step 2 first.")
        return

    # Compare pump flow results
    if has_pump_flow:
        compare_pump_flow_results(pump_flow_csv)

    # Compare sweep gas results
    if has_sweep_gas:
        compare_sweep_gas_results(sweep_gas_csv)
        plot_sweep_gas_exhaust_co2(sweep_gas_csv)

    # Compare FiO2 results
    if has_fio2:
        compare_fio2_results(fio2_csv)


def compare_pump_flow_results(sim_csv_path):
    """
    Compare simulated pump flow results with digitized publication data.
    Layout: 3x3 grid with rows=metrics (PO2, SO2, PCO2), columns=locations
    X-axis: ECMO Flow as percentage of baseline (decreasing from left to right)
    """
    print("\n=== Comparing Pump Flow Results ===")

    # Load simulated data
    sim_df = pd.read_csv(sim_csv_path)

    # Load digitized data
    if not DIGITIZED_PUMP_FLOW_FILE.exists():
        print(f"  WARNING: Digitized pump flow data not found: {DIGITIZED_PUMP_FLOW_FILE}")
        return

    dig_df = pd.read_csv(DIGITIZED_PUMP_FLOW_FILE)

    # Create comparison plots - rows=metrics, columns=locations
    fig, axes = plt.subplots(3, 3, figsize=(12, 10))
    fig.suptitle('Pump Flow Study: Simulation vs Schmidt et al. Data', fontsize=14, fontweight='bold')

    locations = ['Right Atrium', 'Pulmonary Artery', 'Peripheral Artery']
    metrics = ['PO2', 'SO2', 'PCO2']
    metric_labels = {'PO2': 'PO2 (mmHg)', 'SO2': 'SO2 (%)', 'PCO2': 'PCO2 (mmHg)'}

    for row, metric in enumerate(metrics):
        for col, location in enumerate(locations):
            ax = axes[row, col]

            # Get digitized data for this location/metric
            dig_loc = dig_df[dig_df['Location'] == location].sort_values('ECMO Flow (%)', ascending=False)

            # Box plot statistics from digitized data - use percentages directly
            positions_pct = dig_loc['ECMO Flow (%)'].values
            unit = 'mmHg' if metric != 'SO2' else '%'

            q1 = dig_loc[f'{metric} Q1 ({unit})'].values
            median = dig_loc[f'{metric} Median ({unit})'].values
            q3 = dig_loc[f'{metric} Q3 ({unit})'].values
            min_val = dig_loc[f'{metric} Min ({unit})'].values
            max_val = dig_loc[f'{metric} Max ({unit})'].values

            # Create box plots from digitized statistics (gray boxes)
            for k, pos_pct in enumerate(positions_pct):
                bp_data = [[min_val[k], q1[k], median[k], q3[k], max_val[k]]]
                bp = ax.boxplot(bp_data, positions=[pos_pct], widths=5,
                               patch_artist=True, whis=[0, 100])
                bp['boxes'][0].set_facecolor('lightgray')
                bp['boxes'][0].set_edgecolor('gray')
                bp['medians'][0].set_color('black')
                bp['whiskers'][0].set_color('gray')
                bp['whiskers'][1].set_color('gray')
                bp['caps'][0].set_color('gray')
                bp['caps'][1].set_color('gray')

            # Get simulated data for this location/metric
            sim_loc = sim_df[sim_df['Location'] == location]

            # Calculate statistics per flow percentage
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

            # Plot simulated results (red line with dots and IQR band)
            if sim_positions:
                ax.plot(sim_positions, sim_medians, 'r-o', markersize=6, linewidth=1.5, label='Simulation')
                ax.fill_between(sim_positions, sim_q1, sim_q3, alpha=0.2, color='red')

            # Set x-axis limits and ticks (decreasing from left to right, percentages)
            ax.set_xlim(110, 30)
            ax.set_xticks(PUMP_FLOW_PERCENTAGES)
            ax.set_xticklabels([f'{p}%' for p in PUMP_FLOW_PERCENTAGES])

            # Labels
            if row == 2:
                ax.set_xlabel('ECMO Flow (% of baseline)', fontsize=14)
            if col == 0:
                ax.set_ylabel(metric_labels[metric], fontsize=14)
            if row == 0:
                ax.set_title(location, fontsize=14)

            ax.grid(True, alpha=0.3)

    # Synchronize y-axis limits across each row (same metric)
    for row in range(3):
        y_mins = [axes[row, col].get_ylim()[0] for col in range(3)]
        y_maxs = [axes[row, col].get_ylim()[1] for col in range(3)]
        y_min = min(y_mins)
        y_max = max(y_maxs)
        for col in range(3):
            axes[row, col].set_ylim(y_min, y_max)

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
            for flow_pct in PUMP_FLOW_PERCENTAGES:
                pub_median = dig_loc[dig_loc['ECMO Flow (%)'] == flow_pct][f'{metric} Median ({unit})'].values
                sim_data = sim_loc[sim_loc['ECMO Flow (%)'] == flow_pct][col_name].values

                if len(pub_median) > 0 and len(sim_data) > 0:
                    sim_median = np.median(sim_data)
                    diff = sim_median - pub_median[0]
                    print(f"      {flow_pct}%: Pub={pub_median[0]:.1f}, Sim={sim_median:.1f}, Diff={diff:+.1f}")


def compare_sweep_gas_results(sim_csv_path):
    """
    Compare simulated sweep gas results with digitized publication data.
    Layout: 3x1 vertical with rows=metrics (PaO2, PaCO2, SPAP)
    X-axis: Sweep Gas Flow in L/min (decreasing from left to right)
    """
    print("\n=== Comparing Sweep Gas Flow Results ===")

    # Load simulated data
    sim_df = pd.read_csv(sim_csv_path)

    # Load digitized data
    if not DIGITIZED_SWEEP_GAS_FILE.exists():
        print(f"  WARNING: Digitized sweep gas data not found: {DIGITIZED_SWEEP_GAS_FILE}")
        return

    dig_df = pd.read_csv(DIGITIZED_SWEEP_GAS_FILE)

    # Create comparison plots - vertical 3x1 layout with square subplots
    # Font sizes scaled up to compensate for narrower figure width (5 vs 12 inches)
    fig, axes = plt.subplots(3, 1, figsize=(5, 12))
    fig.suptitle('Sweep Gas Flow Study: Simulation vs Schmidt et al. Data', fontsize=20, fontweight='bold')

    metrics = ['PaO2', 'PaCO2', 'SPAP']
    metric_labels = {'PaO2': 'PaO2 (mmHg)', 'PaCO2': 'PaCO2 (mmHg)', 'SPAP': 'sPAP (mmHg)'}

    for row, metric in enumerate(metrics):
        ax = axes[row]

        # Get digitized data
        positions = dig_df['Sweep Gas Flow (L/min)'].values
        q1 = dig_df[f'{metric} Q1 (mmHg)'].values
        median = dig_df[f'{metric} Median (mmHg)'].values
        q3 = dig_df[f'{metric} Q3 (mmHg)'].values
        min_val = dig_df[f'{metric} Min (mmHg)'].values
        max_val = dig_df[f'{metric} Max (mmHg)'].values

        # Create box plots from digitized statistics (gray boxes)
        for k, pos in enumerate(positions):
            bp_data = [[min_val[k], q1[k], median[k], q3[k], max_val[k]]]
            bp = ax.boxplot(bp_data, positions=[pos], widths=0.8,
                           patch_artist=True, whis=[0, 100])
            bp['boxes'][0].set_facecolor('lightgray')
            bp['boxes'][0].set_edgecolor('gray')
            bp['medians'][0].set_color('black')
            bp['whiskers'][0].set_color('gray')
            bp['whiskers'][1].set_color('gray')
            bp['caps'][0].set_color('gray')
            bp['caps'][1].set_color('gray')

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

        # Plot simulated results (red line with dots and IQR band)
        if sim_positions:
            ax.plot(sim_positions, sim_medians, 'r-o', markersize=6, linewidth=1.5, label='Simulation')
            ax.fill_between(sim_positions, sim_q1, sim_q3, alpha=0.2, color='red')

        # Set x-axis limits and ticks (decreasing from left to right)
        ax.set_xlim(12, 0)
        ax.set_xticks(SWEEP_GAS_LEVELS)
        ax.set_xticklabels([f'{int(v)}' for v in SWEEP_GAS_LEVELS])

        # Labels (scaled up for narrower figure)
        if row == 2:
            ax.set_xlabel('Sweep Gas Flow (L/min)', fontsize=20)
        ax.set_ylabel(metric_labels[metric], fontsize=20)
        ax.tick_params(axis='both', labelsize=14)

        ax.grid(True, alpha=0.3)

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


def plot_sweep_gas_exhaust_co2(sim_csv_path):
    """
    Plot CO2 concentration in the oxygenator gas circuit exhaust across the
    Sweep Gas Reduction Trial. As sweep gas flow decreases, CO2 clearance
    drops and the exhaust CO2 concentration rises.

    Two panels (shared x-axis, sweep gas flow L/min decreasing left-to-right):
      - Top: Exhaust CO2 partial pressure (mmHg)
      - Bottom: Exhaust CO2 volume fraction (%)

    Light colored lines show individual patients; bold red line + IQR band
    shows the cohort median.
    """
    print("\n=== Plotting Oxygenator Gas Exhaust CO2 (Sweep Gas Trial) ===")

    sim_df = pd.read_csv(sim_csv_path)

    if 'Oxygenator Exhaust CO2 (mmHg)' not in sim_df.columns:
        print("  WARNING: Oxygenator exhaust CO2 columns not found in results. "
              "Re-run Step 2 to regenerate sweep gas results with this data.")
        return

    fig, axes = plt.subplots(2, 1, figsize=(7, 9), sharex=True)
    fig.suptitle('Oxygenator Gas Exhaust CO2 vs Sweep Gas Flow',
                 fontsize=14, fontweight='bold')

    series = [
        {
            'ax': axes[0],
            'column': 'Oxygenator Exhaust CO2 (mmHg)',
            'ylabel': 'Exhaust CO2 Partial Pressure (mmHg)',
            'scale': 1.0,
        },
        {
            'ax': axes[1],
            'column': 'Oxygenator Exhaust CO2 Volume Fraction',
            'ylabel': 'Exhaust CO2 Volume Fraction (%)',
            'scale': 100.0,  # fraction -> percent
        },
    ]

    for entry in series:
        ax = entry['ax']

        # Cohort median + IQR band
        sim_positions = []
        sim_medians = []
        sim_q1 = []
        sim_q3 = []
        for sweep in SWEEP_GAS_LEVELS:
            sweep_data = sim_df[sim_df['Sweep Gas Flow (L/min)'] == sweep]
            if len(sweep_data) > 0:
                values = sweep_data[entry['column']].values * entry['scale']
                sim_positions.append(sweep)
                sim_medians.append(np.median(values))
                sim_q1.append(np.percentile(values, 25))
                sim_q3.append(np.percentile(values, 75))

        if sim_positions:
            ax.fill_between(sim_positions, sim_q1, sim_q3, alpha=0.2, color='red',
                            label='IQR')
            ax.plot(sim_positions, sim_medians, 'r-o', markersize=7,
                    linewidth=2.0, label='Median')

        ax.set_xlim(12, 0)
        ax.set_xticks(SWEEP_GAS_LEVELS)
        ax.set_xticklabels([f'{int(v)}' for v in SWEEP_GAS_LEVELS])
        ax.set_ylabel(entry['ylabel'], fontsize=12)
        ax.grid(True, alpha=0.3)
        ax.legend(loc='best', fontsize=10)

    axes[-1].set_xlabel('Sweep Gas Flow (L/min)', fontsize=12)

    plt.tight_layout()
    output_path = os.path.join(RESULTS_DIR, "SweepGasFlow_OxygenatorExhaustCO2.png")
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    plt.close(fig)
    print(f"  Saved exhaust CO2 plot: {output_path}")

    # Print cohort summary
    print("\n  Cohort exhaust CO2 by sweep gas level:")
    for sweep in SWEEP_GAS_LEVELS:
        sweep_data = sim_df[sim_df['Sweep Gas Flow (L/min)'] == sweep]
        if len(sweep_data) > 0:
            pp = sweep_data['Oxygenator Exhaust CO2 (mmHg)'].values
            vf = sweep_data['Oxygenator Exhaust CO2 Volume Fraction'].values * 100.0
            print(f"    {sweep:.0f} L/min: "
                  f"PP median={np.median(pp):.1f} mmHg (IQR {np.percentile(pp,25):.1f}-{np.percentile(pp,75):.1f}), "
                  f"VolFrac median={np.median(vf):.2f}% (IQR {np.percentile(vf,25):.2f}-{np.percentile(vf,75):.2f})")


def compare_fio2_results(sim_csv_path):
    """
    Compare simulated FiO2 results with digitized publication data.
    Layout: 3x3 grid with rows=metrics (PO2, SO2, PCO2), columns=locations
    X-axis: FdO2 percentage (decreasing from left to right)
    """
    print("\n=== Comparing FiO2 Results ===")

    # Load simulated data
    sim_df = pd.read_csv(sim_csv_path)

    # Load digitized data
    if not DIGITIZED_FIO2_FILE.exists():
        print(f"  WARNING: Digitized FiO2 data not found: {DIGITIZED_FIO2_FILE}")
        return

    dig_df = pd.read_csv(DIGITIZED_FIO2_FILE)

    # Create comparison plots - rows=metrics, columns=locations
    fig, axes = plt.subplots(3, 3, figsize=(12, 10))
    fig.suptitle('FdO2 Study: Simulation vs Schmidt et al. Data (Fig. E2)', fontsize=14, fontweight='bold')

    locations = ['Right Atrium', 'Pulmonary Artery', 'Peripheral Artery']
    metrics = ['PO2', 'SO2', 'PCO2']
    metric_labels = {'PO2': 'PO2 (mmHg)', 'SO2': 'SO2 (%)', 'PCO2': 'PCO2 (mmHg)'}

    # FiO2 levels as percentages (100, 90, 80, 70, 60, 50, 40)
    fio2_percentages = [int(f * 100) for f in FIO2_ECMO_LEVELS]

    for row, metric in enumerate(metrics):
        for col, location in enumerate(locations):
            ax = axes[row, col]

            # Get digitized data for this location/metric
            dig_loc = dig_df[dig_df['Location'] == location].sort_values('FiO2 (%)', ascending=False)

            # Box plot statistics from digitized data
            positions_pct = dig_loc['FiO2 (%)'].values
            unit = 'mmHg' if metric != 'SO2' else '%'

            q1 = dig_loc[f'{metric} Q1 ({unit})'].values
            median = dig_loc[f'{metric} Median ({unit})'].values
            q3 = dig_loc[f'{metric} Q3 ({unit})'].values
            min_val = dig_loc[f'{metric} Min ({unit})'].values
            max_val = dig_loc[f'{metric} Max ({unit})'].values

            # Create box plots from digitized statistics (gray boxes)
            for k, pos_pct in enumerate(positions_pct):
                bp_data = [[min_val[k], q1[k], median[k], q3[k], max_val[k]]]
                bp = ax.boxplot(bp_data, positions=[pos_pct], widths=5,
                               patch_artist=True, whis=[0, 100])
                bp['boxes'][0].set_facecolor('lightgray')
                bp['boxes'][0].set_edgecolor('gray')
                bp['medians'][0].set_color('black')
                bp['whiskers'][0].set_color('gray')
                bp['whiskers'][1].set_color('gray')
                bp['caps'][0].set_color('gray')
                bp['caps'][1].set_color('gray')

            # Get simulated data for this location/metric
            sim_loc = sim_df[sim_df['Location'] == location]

            # Calculate statistics per FiO2 percentage
            sim_positions = []
            sim_medians = []
            sim_q1 = []
            sim_q3 = []

            for fio2_pct in fio2_percentages:
                fio2_data = sim_loc[sim_loc['FiO2 (%)'] == fio2_pct]
                if len(fio2_data) > 0:
                    col_name = f'{metric} ({"mmHg" if metric != "SO2" else "%"})'
                    values = fio2_data[col_name].values
                    sim_positions.append(fio2_pct)
                    sim_medians.append(np.median(values))
                    sim_q1.append(np.percentile(values, 25))
                    sim_q3.append(np.percentile(values, 75))

            # Plot simulated results (red line with dots and IQR band)
            if sim_positions:
                ax.plot(sim_positions, sim_medians, 'r-o', markersize=6, linewidth=1.5, label='Simulation')
                ax.fill_between(sim_positions, sim_q1, sim_q3, alpha=0.2, color='red')

            # Set x-axis limits and ticks (decreasing from left to right)
            ax.set_xlim(110, 30)
            ax.set_xticks(fio2_percentages)
            ax.set_xticklabels([f'{p}%' for p in fio2_percentages])

            # Labels
            if row == 2:
                ax.set_xlabel('FdO2 (%)', fontsize=14)
            if col == 0:
                ax.set_ylabel(metric_labels[metric], fontsize=14)
            if row == 0:
                ax.set_title(location, fontsize=14)

            ax.grid(True, alpha=0.3)

    # Synchronize y-axis limits across each row (same metric)
    for row in range(3):
        y_mins = [axes[row, col].get_ylim()[0] for col in range(3)]
        y_maxs = [axes[row, col].get_ylim()[1] for col in range(3)]
        y_min = min(y_mins)
        y_max = max(y_maxs)
        for col in range(3):
            axes[row, col].set_ylim(y_min, y_max)

    plt.tight_layout()
    output_path = os.path.join(RESULTS_DIR, "FiO2Comparison.png")
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    print(f"  Saved comparison plot: {output_path}")

    # Print numerical comparison
    print("\n  Numerical Comparison (Simulation Median vs Publication Median):")
    for location in locations:
        print(f"\n  {location}:")
        for metric in metrics:
            dig_loc = dig_df[dig_df['Location'] == location].sort_values('FiO2 (%)', ascending=False)
            sim_loc = sim_df[sim_df['Location'] == location]

            unit = 'mmHg' if metric != 'SO2' else '%'
            col_name = f'{metric} ({unit})'

            print(f"    {metric}:")
            for fio2_pct in fio2_percentages:
                pub_median = dig_loc[dig_loc['FiO2 (%)'] == fio2_pct][f'{metric} Median ({unit})'].values
                sim_data = sim_loc[sim_loc['FiO2 (%)'] == fio2_pct][col_name].values

                if len(pub_median) > 0 and len(sim_data) > 0:
                    sim_median = np.median(sim_data)
                    diff = sim_median - pub_median[0]
                    print(f"      {fio2_pct}%: Pub={pub_median[0]:.1f}, Sim={sim_median:.1f}, Diff={diff:+.1f}")


def main():
    """
    Main entry point for the Schmidt et al. Digital Twins analysis.
    """
    print("=" * 70)
    print("SCHMIDT ET AL. DIGITAL TWINS - ECMO MODEL VALIDATION")
    print("=" * 70)
    print(f"Using Pulse Version {version()}-{git_hash()}")
    o2_method = "publication formula (CaO2=1.36*Hb*SaO2+0.0031*PaO2)" if USE_PUBLICATION_O2_FORMULAS else "Pulse direct output"
    print(f"O2 content calculation: {o2_method}")

    # Report which steps will be run
    print("\nSteps to run:")
    if RUN_STEP_1_CREATE_STATES:
        print("  1. Create patient states with ARDS and ECMO")
    if RUN_STEP_2_RUN_PROTOCOLS:
        print("  2. Run pump flow, sweep gas, and FiO2 protocols")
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
    # plt.show()


if __name__ == "__main__":
    main()
