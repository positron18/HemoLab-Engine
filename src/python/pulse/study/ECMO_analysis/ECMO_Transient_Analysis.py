# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

"""
ECMO Transient Analysis Script for Publication

This script simulates the transient physiological response to venovenous ECMO therapy
in a patient with severe ARDS receiving mechanical ventilation support.

The simulation:
1. Starts with a standard male patient
2. Applies ARDS
3. Provides mechanical ventilator support
4. Stabilizes before recording data
5. Applies VV-ECMO with varying blood flow and sweep gas flow rates
6. Records data every 1 second to CSV
7. Generates plots showing transient physiological responses
"""

import os
import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

from pulse.engine.PulseEngine import PulseEngine, version, hash
from pulse.cdm.engine import SEDataRequestManager, SEDataRequest
from pulse.cdm.patient import SEPatient, SEPatientConfiguration
from pulse.cdm.patient_actions import SEAcuteRespiratoryDistressSyndromeExacerbation, SEDyspnea, SEIntubation, \
    eIntubationType
from pulse.cdm.physiology import eLungCompartment
from pulse.cdm.mechanical_ventilator import eSwitch, eDriverWaveform
from pulse.cdm.mechanical_ventilator_actions import SEMechanicalVentilatorPressureControl, \
    eMechanicalVentilator_PressureControlMode
from pulse.cdm.extracorporeal_membrane_oxygenation_device import \
    eExtracorporealMembraneOxygenationDevice_CannulationLocation
from pulse.cdm.extracorporeal_membrane_oxygenation_device_actions import \
    SEExtracorporealMembraneOxygenationDeviceConfiguration
from pulse.cdm.scalars import FrequencyUnit, PressureUnit, TimeUnit, VolumeUnit, VolumePerTimeUnit, \
    VolumePerTimePressureUnit, AmountPerVolumeUnit

# ================================================================================================
# CONFIGURATION SETTINGS
# ================================================================================================

# Patient Settings
PATIENT_STATE_FILE = "./states/StandardMale@0s.json"

# ARDS Severity Settings
ARDS_SEVERITY = 0.9  # 0.0-1.0 scale

# Ventilator Settings
# Ultraprotective mechanical ventilation to minimize ventilator-induced lung injury while on vv-ECMO
# Source = SchmidtEtAl
VENTILATOR_PRESSURE = 13.5  # cmH2O
INSPIRATORY_PERIOD = 1.0  # s
VENTILATOR_FIO2 = 0.4  # 40% oxygen for ARDS
VENTILATOR_PEEP = 9.0  # cmH2O
VENTILATOR_RESP_RATE = 30.0  # breaths/min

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
STABILIZATION_TIME_MIN = 10  # Minutes to run before recording data
DATA_LOGGING_INTERVAL_S = 1  # Seconds between data points

# ECMO Sequence Configuration
# Each tuple: (Blood Flow L/min, Sweep Gas Flow L/min, Duration seconds, FiO2 in sweep)
ECMO_SEQUENCE = [
    (0.0, 0.0, 300, 1.0),   # Sequence 1: Baseline (ECMO off)
    (1.0, 1.0, 300, 1.0),   # Sequence 2
    (1.0, 2.0, 300, 1.0),   # Sequence 3
    (2.0, 2.0, 300, 1.0),   # Sequence 4
    (2.0, 4.0, 300, 1.0),   # Sequence 5
    (4.0, 4.0, 300, 1.0),   # Sequence 6
    (4.0, 2.0, 300, 1.0),   # Sequence 7
    (2.0, 2.0, 300, 1.0),   # Sequence 8
    (2.0, 1.0, 300, 1.0),   # Sequence 9
    (1.0, 1.0, 300, 1.0),   # Sequence 10
    (0.0, 0.0, 300, 1.0),   # Sequence 11: Return to baseline
]

# Output Settings
OUTPUT_DIR = "./test_results/study/ECMO_Transient"
CSV_FILENAME = "ECMO_Transient_Analysis.csv"
LOG_FILENAME = "ECMO_Transient_Analysis.log"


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

        # ===== Systemic pH =====
        # Note: pH is computed at the systemic level in Pulse, not per-compartment
        SEDataRequest.create_physiology_request("BloodPH"),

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
    ]

    # Index mapping (0 is always Time in results array)
    data_request_indexes = {
        'SvO2': 1,
        'PvO2': 2,
        'PvCO2': 3,
        'VenousBicarb': 4,
        'InletSO2': 5,
        'InletPO2': 6,
        'InletPCO2': 7,
        'InletBicarb': 8,
        'OutletSO2': 9,
        'OutletPO2': 10,
        'OutletPCO2': 11,
        'OutletBicarb': 12,
        'SaO2': 13,
        'PaO2': 14,
        'PaCO2': 15,
        'ArterialBicarb': 16,
        'pH': 17,
        'ExhaustCO2Frac': 18,
        'ExhaustCO2': 19,
        'ECMOBloodFlow': 20,
        'SweepGasFlow': 21,
        'VO2_ECMO': 22,
        'VCO2_ECMO': 23,
        'HR': 24,
        'SpO2': 25,
        'RR': 26,
        'MAP': 27,
    }

    return data_requests, data_request_indexes


def run_ecmo_transient_simulation():
    """
    Run the ECMO transient analysis simulation.
    """
    print(f"Using Pulse Version {version()}-{hash()}")

    # Create output directory
    os.makedirs(OUTPUT_DIR, exist_ok=True)

    # Initialize engine
    pulse = PulseEngine()
    pulse.set_log_filename(os.path.join(OUTPUT_DIR, LOG_FILENAME))
    pulse.log_to_console(True)

    # Setup data requests
    data_requests, idx = setup_data_requests()
    data_req_mgr = SEDataRequestManager(data_requests)
    csv_path = os.path.join(OUTPUT_DIR, CSV_FILENAME)
    data_req_mgr.set_results_filename(csv_path)

    # Load initial patient state
    print("\n=== Loading Standard Male Patient ===")
    if not pulse.serialize_from_file(PATIENT_STATE_FILE, data_req_mgr):
        print("Unable to load initial state file")
        return None

    # Get initial patient info
    initial_patient = SEPatient()
    pulse.get_initial_patient(initial_patient)
    print(f"Patient: {initial_patient.get_sex()}, Age: {initial_patient.get_age()}")

    # Get initial data
    results = pulse.pull_data()
    data_req_mgr.to_console(results)

    # ===== Apply Severe ARDS =====
    print(f"\n=== Applying Severe ARDS (Severity: {ARDS_SEVERITY}) ===")
    ards = SEAcuteRespiratoryDistressSyndromeExacerbation()
    ards.get_severity(eLungCompartment.LeftLung).set_value(ARDS_SEVERITY)
    ards.get_severity(eLungCompartment.RightLung).set_value(ARDS_SEVERITY)
    pulse.process_action(ards)

    # Apply apnea (patient cannot breathe spontaneously)
    dyspnea = SEDyspnea()
    dyspnea.get_tidal_volume_severity().set_value(1.0)
    pulse.process_action(dyspnea)

    # ===== Setup Mechanical Ventilator =====
    print("\n=== Setting Up Mechanical Ventilator ===")
    print(f"  FiO2: {VENTILATOR_FIO2 * 100:.0f}%")
    print(f"  PEEP: {VENTILATOR_PEEP} cmH2O")
    print(f"  Inspiratory Pressure: {VENTILATOR_PRESSURE} cmH2O")
    print(f"  Respiratory Rate: {VENTILATOR_RESP_RATE} breaths/min")

    # Intubate patient
    intubation = SEIntubation()
    intubation.set_type(eIntubationType.Tracheal)
    pulse.process_action(intubation)

    # Configure ventilator
    ventilator = SEMechanicalVentilatorPressureControl()
    ventilator.set_connection(eSwitch.On)
    ventilator.set_mode(eMechanicalVentilator_PressureControlMode.ContinuousMandatoryVentilation)
    ventilator.set_inspiration_waveform(eDriverWaveform.Square)
    ventilator.get_inspiratory_period().set_value(INSPIRATORY_PERIOD, TimeUnit.s)
    ventilator.get_inspiratory_pressure().set_value(VENTILATOR_PRESSURE, PressureUnit.cmH2O)
    ventilator.get_fraction_inspired_oxygen().set_value(VENTILATOR_FIO2)
    ventilator.get_positive_end_expired_pressure().set_value(VENTILATOR_PEEP, PressureUnit.cmH2O)
    ventilator.get_respiration_rate().set_value(VENTILATOR_RESP_RATE, FrequencyUnit.Per_min)
    pulse.process_action(ventilator)

    # ===== Initialize ECMO (Off initially) =====
    print("\n=== Initializing ECMO Device (Off) ===")
    ecmo_config = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    ecmo_settings = ecmo_config.get_settings()
    ecmo_settings.set_inlet_location(ECMO_INLET_LOCATION)
    ecmo_settings.set_outlet_location(ECMO_OUTLET_LOCATION)
    ecmo_settings.get_pump_flow().set_value(0.0, VolumePerTimeUnit.L_Per_min)
    ecmo_settings.get_fraction_of_inspired_oxygen().set_value(1.0)
    ecmo_settings.get_oxygen_membrane_diffusing_capacity().set_value(
        ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_carbon_dioxide_membrane_diffusing_capacity().set_value(
        ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_supply_pressure().set_value(ECMO_SUPPLY_PRESSURE, PressureUnit.mmHg)
    ecmo_settings.get_sweep_gas_flow().set_value(0.0, VolumePerTimeUnit.L_Per_min)
    pulse.process_action(ecmo_config)

    # ===== Stabilization Period =====
    print(f"\n=== Stabilizing for {STABILIZATION_TIME_MIN} minutes before recording ===")
    pulse.advance_time_s(STABILIZATION_TIME_MIN * 60)
    results = pulse.pull_data()
    print("\n--- Post-Stabilization Values ---")
    data_req_mgr.to_console(results)

    # ===== Run ECMO Sequence with Data Recording =====
    print("\n=== Starting ECMO Transient Analysis Sequence ===")
    print(f"Recording data every {DATA_LOGGING_INTERVAL_S} second(s)")

    total_time = 0

    for seq_num, (blood_flow, sweep_flow, duration, fio2) in enumerate(ECMO_SEQUENCE, 1):
        print(f"\n--- Sequence {seq_num}: Blood Flow = {blood_flow} L/min, "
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

            # Data is automatically written to CSV by the data request manager
            results = pulse.pull_data()

            # Print progress every 60 seconds
            if elapsed % 60 == 0:
                print(f"  Time: {total_time}s | SvO2: {results[idx['SvO2']]*100:.1f}% | "
                      f"PaO2: {results[idx['PaO2']]:.1f} mmHg | "
                      f"PaCO2: {results[idx['PaCO2']]:.1f} mmHg | "
                      f"pH: {results[idx['pH']]:.2f}")

    print(f"\n=== Simulation Complete ===")
    print(f"Total simulation time: {total_time} seconds")
    print(f"Data saved to: {csv_path}")

    # Final data pull
    results = pulse.pull_data()
    print("\n--- Final Values ---")
    data_req_mgr.to_console(results)

    # Clean up
    pulse.clear()

    return csv_path


def generate_plots(csv_path):
    """
    Generate plots from the simulation CSV data.

    Plots:
        1. All O2 Saturations (SvO2, Inlet SO2, Outlet SO2, SaO2)
        2. All O2 Partial Pressures (PvO2, Inlet PO2, Outlet PO2, PaO2)
        3. All CO2 Partial Pressures (PvCO2, Inlet PCO2, Outlet PCO2, PaCO2, Exhaust PCO2)
        4. pH (Systemic Blood pH)
        5. All Bicarbonates (Venous, Inlet, Outlet, Arterial)
        6. ECMO Settings (Blood Flow, Sweep Flow)

    Args:
        csv_path: Path to the CSV file with simulation results
    """
    print(f"\n=== Generating Plots from {csv_path} ===")

    # Load data
    df = pd.read_csv(csv_path)

    # Filter out stabilization period (first 10 minutes = 600 seconds)
    stabilization_time = STABILIZATION_TIME_MIN * 60  # Convert to seconds
    df = df[df['Time(s)'] > stabilization_time].copy()

    # Reset time to start from 0 after stabilization
    df['Time(s)'] = df['Time(s)'] - stabilization_time
    time = df['Time(s)']

    print(f"Filtered out {stabilization_time}s stabilization period. Plotting {len(df)} data points.")

    # Create figure directory
    fig_dir = os.path.dirname(csv_path)

    # Define column name mappings (Pulse CSV format)
    col_map = {
        # Mixed Venous
        'SvO2': 'VenaCava-Oxygen-Saturation',
        'PvO2': 'VenaCava-Oxygen-PartialPressure(mmHg)',
        'PvCO2': 'VenaCava-CarbonDioxide-PartialPressure(mmHg)',
        'VenousBicarb': 'VenaCava-Bicarbonate-Molarity(mmol/L)',
        # Oxygenator Inlet
        'InletSO2': 'ExtracorporealMembraneOxygenationDevice-InletOxygenSaturation',
        'InletPO2': 'ExtracorporealMembraneOxygenationDeviceInletProbe-Oxygen-PartialPressure(mmHg)',
        'InletPCO2': 'ExtracorporealMembraneOxygenationDeviceInletProbe-CarbonDioxide-PartialPressure(mmHg)',
        'InletBicarb': 'ExtracorporealMembraneOxygenationDeviceInletProbe-Bicarbonate-Molarity(mmol/L)',
        # Oxygenator Outlet
        'OutletSO2': 'ExtracorporealMembraneOxygenationDevice-OutletOxygenSaturation',
        'OutletPO2': 'ExtracorporealMembraneOxygenationDeviceOutletProbe-Oxygen-PartialPressure(mmHg)',
        'OutletPCO2': 'ExtracorporealMembraneOxygenationDeviceOutletProbe-CarbonDioxide-PartialPressure(mmHg)',
        'OutletBicarb': 'ExtracorporealMembraneOxygenationDeviceOutletProbe-Bicarbonate-Molarity(mmol/L)',
        # Arterial
        'SaO2': 'Aorta-Oxygen-Saturation',
        'PaO2': 'Aorta-Oxygen-PartialPressure(mmHg)',
        'PaCO2': 'Aorta-CarbonDioxide-PartialPressure(mmHg)',
        'ArterialBicarb': 'Aorta-Bicarbonate-Molarity(mmol/L)',
        # Systemic
        'pH': 'BloodPH',
        # Exhaust Gas
        'ExhaustCO2Frac': 'ExtracorporealMembraneOxygenationDeviceOxygenatorGas-CarbonDioxide-VolumeFraction',
        'ExhaustCO2': 'ExtracorporealMembraneOxygenationDeviceOxygenatorGas-CarbonDioxide-PartialPressure(mmHg)',
        # ECMO Settings
        'BloodFlow': 'ExtracorporealMembraneOxygenationDevice-BloodFlow(L/min)',
        'SweepFlow': 'ExtracorporealMembraneOxygenationDevice-SweepGasFlow(L/min)',
    }

    # Helper to safely get column data
    def get_col(key):
        col_name = col_map.get(key, key)
        if col_name in df.columns:
            return df[col_name]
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

    # ========== Plot 1: All O2 Saturations ==========
    fig1, ax1 = plt.subplots(figsize=(14, 6))
    fig1.suptitle('Oxygen Saturations', fontsize=14, fontweight='bold')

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
    ax1.set_ylim(0, 105)
    ax1.legend(loc='best')
    ax1.grid(True, alpha=0.3)

    plt.tight_layout()
    fig1.savefig(os.path.join(fig_dir, 'Plot1_O2_Saturations.png'), dpi=300, bbox_inches='tight')
    print("Saved Plot 1: O2 Saturations")

    # ========== Plot 2: All O2 Partial Pressures ==========
    fig2, ax2 = plt.subplots(figsize=(14, 6))
    fig2.suptitle('Oxygen Partial Pressures', fontsize=14, fontweight='bold')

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
    ax2.legend(loc='best')
    ax2.grid(True, alpha=0.3)

    plt.tight_layout()
    fig2.savefig(os.path.join(fig_dir, 'Plot2_O2_PartialPressures.png'), dpi=300, bbox_inches='tight')
    print("Saved Plot 2: O2 Partial Pressures")

    # ========== Plot 3: All CO2 Partial Pressures ==========
    fig3, ax3 = plt.subplots(figsize=(14, 6))
    fig3.suptitle('Carbon Dioxide Partial Pressures', fontsize=14, fontweight='bold')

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
    ax3.legend(loc='best')
    ax3.grid(True, alpha=0.3)

    plt.tight_layout()
    fig3.savefig(os.path.join(fig_dir, 'Plot3_CO2_PartialPressures.png'), dpi=300, bbox_inches='tight')
    print("Saved Plot 3: CO2 Partial Pressures")

    # ========== Plot 4: pH ==========
    fig4, ax4 = plt.subplots(figsize=(14, 6))
    fig4.suptitle('Blood pH', fontsize=14, fontweight='bold')

    ph = get_col('pH')
    if ph is not None:
        ax4.plot(time, ph, color='purple', linewidth=1.5, label='Systemic Blood pH')

    ax4.set_ylabel('pH', fontsize=11)
    ax4.set_xlabel('Time (s)', fontsize=11)
    ax4.legend(loc='best')
    ax4.grid(True, alpha=0.3)

    plt.tight_layout()
    fig4.savefig(os.path.join(fig_dir, 'Plot4_pH.png'), dpi=300, bbox_inches='tight')
    print("Saved Plot 4: pH")

    # ========== Plot 5: All Bicarbonates ==========
    fig5, ax5 = plt.subplots(figsize=(14, 6))
    fig5.suptitle('Bicarbonate Concentrations', fontsize=14, fontweight='bold')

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
    ax5.legend(loc='best')
    ax5.grid(True, alpha=0.3)

    plt.tight_layout()
    fig5.savefig(os.path.join(fig_dir, 'Plot5_Bicarbonates.png'), dpi=300, bbox_inches='tight')
    print("Saved Plot 5: Bicarbonates")

    # ========== Plot 6: ECMO Settings ==========
    fig6, ax6 = plt.subplots(figsize=(14, 6))
    fig6.suptitle('ECMO Settings', fontsize=14, fontweight='bold')

    blood_flow = get_col('BloodFlow')
    sweep_flow = get_col('SweepFlow')

    if blood_flow is not None:
        ax6.plot(time, blood_flow, color=colors['blood_flow'], linewidth=2, label='Blood Flow (L/min)')
    if sweep_flow is not None:
        ax6.plot(time, sweep_flow, color=colors['sweep_flow'], linewidth=2, label='Sweep Gas Flow (L/min)')

    ax6.set_ylabel('Flow Rate (L/min)', fontsize=11)
    ax6.set_xlabel('Time (s)', fontsize=11)
    ax6.legend(loc='best')
    ax6.grid(True, alpha=0.3)

    plt.tight_layout()
    fig6.savefig(os.path.join(fig_dir, 'Plot6_ECMO_Settings.png'), dpi=300, bbox_inches='tight')
    print("Saved Plot 6: ECMO Settings")

    # ========== Plot 7: Overview ==========
    fig7, axes7 = plt.subplots(3, 2, figsize=(16, 12))
    fig7.suptitle('ECMO Transient Analysis - Overview', fontsize=16, fontweight='bold')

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
    ax.set_title('Oxygen Saturations')
    ax.legend(loc='best', fontsize=8)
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
    ax.set_title('Oxygen Partial Pressures')
    ax.legend(loc='best', fontsize=8)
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
    ax.set_title('CO2 Partial Pressures')
    ax.legend(loc='best', fontsize=8)
    ax.grid(True, alpha=0.3)

    # Row 2, Col 2: pH
    ax = axes7[1, 1]
    if ph is not None:
        ax.plot(time, ph, color='purple', linewidth=1.5, label='Blood pH')
    ax.set_ylabel('pH')
    ax.set_title('Blood pH')
    ax.legend(loc='best', fontsize=8)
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
    ax.set_title('Bicarbonates')
    ax.legend(loc='best', fontsize=8)
    ax.grid(True, alpha=0.3)

    # Row 3, Col 2: ECMO Settings
    ax = axes7[2, 1]
    if blood_flow is not None:
        ax.plot(time, blood_flow, color=colors['blood_flow'], linewidth=1.5, label='Blood Flow')
    if sweep_flow is not None:
        ax.plot(time, sweep_flow, color=colors['sweep_flow'], linewidth=1.5, label='Sweep Flow')
    ax.set_ylabel('Flow (L/min)')
    ax.set_xlabel('Time (s)')
    ax.set_title('ECMO Settings')
    ax.legend(loc='best', fontsize=8)
    ax.grid(True, alpha=0.3)

    plt.tight_layout()
    fig7.savefig(os.path.join(fig_dir, 'Plot7_Overview.png'), dpi=300, bbox_inches='tight')
    print("Saved Plot 7: Overview")

    print(f"\nAll plots saved to: {fig_dir}")
    plt.show()


def main():
    """
    Main entry point for the ECMO Transient Analysis.
    """
    print("=" * 70)
    print("ECMO TRANSIENT ANALYSIS FOR PUBLICATION")
    print("=" * 70)

    # Run simulation
    csv_path = run_ecmo_transient_simulation()

    if csv_path and os.path.exists(csv_path):
        # Generate plots
        generate_plots(csv_path)
    else:
        print("Simulation failed or CSV file not created.")


if __name__ == "__main__":
    main()
