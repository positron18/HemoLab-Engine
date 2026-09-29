# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import sys
import logging
from enum import Enum
from pulse.cdm.engine import SEDataRequestManager, SEDataRequest
from pulse.cdm.engine import IEventHandler, SEEventChange, ILoggerForward, eEvent

from pulse.cdm.patient import eSex, SEPatient, SEPatientConfiguration
from pulse.cdm.patient_actions import SEAcuteRespiratoryDistressSyndromeExacerbation, SEDyspnea, SEIntubation, \
    eIntubationType
from pulse.cdm.physiology import eLungCompartment
from pulse.cdm.mechanical_ventilator import eSwitch, eDriverWaveform
from pulse.cdm.mechanical_ventilator_actions import SEMechanicalVentilatorVolumeControl, \
    eMechanicalVentilator_VolumeControlMode
from pulse.cdm.extracorporeal_membrane_oxygenation_device import \
    SEExtracorporealMembraneOxygenationDeviceSettings, eExtracorporealMembraneOxygenationDevice_CannulationLocation
from pulse.cdm.extracorporeal_membrane_oxygenation_device_actions import \
    SEExtracorporealMembraneOxygenationDeviceConfiguration

from pulse.engine.PulseEngine import PulseEngine, version, git_hash
from pulse.cdm.scalars import ElectricPotentialUnit, FrequencyUnit, LengthUnit, MassUnit, PressureUnit, \
    TemperatureUnit, TimeUnit, VolumeUnit, VolumePerTimeUnit, VolumePerTimePressureUnit, MassPerVolumeUnit, \
    AmountPerVolumeUnit

from pulse.cdm.io.patient import serialize_patient_from_file

import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
import os
import csv

# ================================================================================================
# CONFIGURATION SETTINGS
# ================================================================================================

# ARDS severity settings
ARDS_SEVERITY = 0.7  # 0.0-1.0 scale

# Ventilator settings
VENTILATOR_FLOW = 60.0  # L/min
INSPIRATORY_PERIOD = 1.0  # s
VENTILATOR_FIO2 = 0.21  # 21% oxygen (room air)
VENTILATOR_PEEP = 10.0  # cmH2O
VENTILATOR_RESP_RATE = 20.0  # breaths/min
VENTILATOR_TIDAL_VOLUME = 500.0  # mL

# ECMO settings
# Using InternalJugular for both inlet and outlet to simulate a dual-lumen cannula
# where drainage occurs at the tip (IVC) and reinfusion at side ports (RA)
ECMO_INLET_LOCATION = eExtracorporealMembraneOxygenationDevice_CannulationLocation.InternalJugular
ECMO_OUTLET_LOCATION = eExtracorporealMembraneOxygenationDevice_CannulationLocation.InternalJugular
ECMO_PUMP_FLOW = 1.0  # L/min
ECMO_FIO2 = 1.0  # 100% oxygen
ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY = 4.0  # mL/min/mmHg
ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY = 25.0  # mL/min/mmHg
ECMO_SUPPLY_PRESSURE = 500.0  # mmHg
ECMO_SWEEP_GAS_FLOW = 3.0  # L/min

# Ventilator control algorithm settings
VENTILATOR_TARGET_SVO2 = 0.50  # Target venous oxygen saturation (50%)
VENTILATOR_MIN_TIDAL_VOLUME = 250.0  # Minimum tidal volume in mL
VENTILATOR_MAX_TIDAL_VOLUME = 600.0  # Maximum tidal volume in mL
VENTILATOR_TIDAL_VOLUME_INCREMENT = 20.0  # Increment up/down each adjustment interation
VENTILATOR_MAX_ADJUSTMENT_ATTEMPTS = 20  # Maximum number of adjustment iterations
VENTILATOR_TIME_BETWEEN_ADJUSTMENTS = 10  # Minutes between ventilator adjustments
VENTILATOR_ADJUSTMENT_CONVERGENCE_TOLERANCE = 0.01  # Acceptable difference from target SvO2

# Smart Blood Pump control algorithm settings
# Target SvO2 values for different time periods
SVO2_SETPOINTS = [0.75, 0.90, 0.85]  # 75%, 90%, 85%
SETPOINT_DURATION = 400  # seconds per setpoint
MIN_PUMP_FLOW = 1.0  # L/min
MAX_PUMP_FLOW = 6.0  # L/min
PUMP_FLOW_INCREMENT = 0.05  # L/min adjustment step
TIME_BETWEEN_ADJUSTMENTS = 1  # seconds between pump adjustments
ADJUSTMENT_CONVERGENCE_TOLERANCE = 0.01  # Acceptable difference from target SvO2
DATA_LOGGING_INTERVAL = TIME_BETWEEN_ADJUSTMENTS  # Time between data storage

# Smart Sweep control algorithm settings
VCO2_SETPOINTS = [25, 75, 90, 25, 90]  # mL/min CO2 production targets
VCO2_SETPOINT_DURATION = 800  # seconds per setpoint
MIN_SWEEP_FLOW = 1.0  # L/min
MAX_SWEEP_FLOW = 10.0  # L/min
SWEEP_FLOW_INCREMENT = 0.1  # L/min adjustment step
TARGET_ARTERIAL_PCO2 = 40.0  # mmHg
TARGET_PH = 7.4  # Normal blood pH
SWEEP_TIME_BETWEEN_ADJUSTMENTS = 1  # seconds between sweep adjustments
SWEEP_ADJUSTMENT_CONVERGENCE_TOLERANCE = 1.0  # Acceptable difference from target VCO2 (mL/min)
SWEEP_DATA_LOGGING_INTERVAL = SWEEP_TIME_BETWEEN_ADJUSTMENTS  # Time between data storage


class eStartType(Enum):
    State = 0
    Stabilize_PatientFile = 1
    Stabilize_PatientObject = 2


def adjust_ventilator_for_target_svo2(pulse, ventilator, target_svo2, current_svo2,
                                      min_tidal_volume, max_tidal_volume,
                                      tidal_volume_increment, convergence_tolerance):
    """
    Adjusts the ventilator's tidal volume to achieve target SvO2

    Returns:
        tuple: (adjusted_tidal_volume, convergence_achieved)
    """
    current_tidal_volume = ventilator.get_tidal_volume().get_value(VolumeUnit.mL)

    # Calculate the error (difference from target)
    error = target_svo2 - current_svo2

    # Check if we're already within acceptable range
    if abs(error) <= convergence_tolerance:
        print(f"SvO2 at {current_svo2:.3f} is within tolerance of target {target_svo2:.3f}")
        return current_tidal_volume, True

    # Determine direction of adjustment
    if error > 0:  # SvO2 is too low, need to increase tidal volume
        new_tidal_volume = min(current_tidal_volume + tidal_volume_increment, max_tidal_volume)
    else:  # SvO2 is too high, need to decrease tidal volume
        new_tidal_volume = max(current_tidal_volume - tidal_volume_increment, min_tidal_volume)

    # Apply the new tidal volume setting
    if new_tidal_volume != current_tidal_volume:
        ventilator.get_tidal_volume().set_value(new_tidal_volume, VolumeUnit.mL)
        pulse.process_action(ventilator)
        print(f"Adjusted tidal volume from {current_tidal_volume:.1f} to {new_tidal_volume:.1f} mL")
    else:
        # We've hit the min/max limits
        if error > 0 and current_tidal_volume >= max_tidal_volume:
            print(f"WARNING: Cannot increase tidal volume beyond maximum {max_tidal_volume} mL")
        elif error < 0 and current_tidal_volume <= min_tidal_volume:
            print(f"WARNING: Cannot decrease tidal volume below minimum {min_tidal_volume} mL")

    # Check if we've reached the limits of adjustment
    convergence_achieved = (new_tidal_volume == current_tidal_volume) or (abs(error) <= convergence_tolerance)

    return new_tidal_volume, convergence_achieved


def adjust_ecmo_for_target_svo2(pulse, ecmo_config, target_svo2, current_svo2,
                                min_pump_flow, max_pump_flow,
                                pump_flow_increment, convergence_tolerance):
    """
    Adjusts the ECMO pump flow to achieve target SvO2

    Returns:
        tuple: (adjusted_pump_flow, convergence_achieved)
    """
    # Get current pump flow
    current_pump_flow = ecmo_config.get_settings().get_pump_flow().get_value(VolumePerTimeUnit.L_Per_min)

    # Calculate the error (difference from target)
    error = target_svo2 - current_svo2

    # Check if we're already within acceptable range
    if abs(error) <= convergence_tolerance:
        print(f"SvO2 at {current_svo2:.3f} is within tolerance of target {target_svo2:.3f}")
        return current_pump_flow, True

    # Determine direction of adjustment
    if error > 0:  # SvO2 is too low, need to increase pump flow
        new_pump_flow = min(current_pump_flow + pump_flow_increment, max_pump_flow)
    else:  # SvO2 is too high, need to decrease pump flow
        new_pump_flow = max(current_pump_flow - pump_flow_increment, min_pump_flow)

    # Apply the new pump flow setting
    if new_pump_flow != current_pump_flow:
        ecmo_config.get_settings().get_pump_flow().set_value(new_pump_flow, VolumePerTimeUnit.L_Per_min)
        pulse.process_action(ecmo_config)
        print(f"Adjusted pump flow from {current_pump_flow:.2f} to {new_pump_flow:.2f} L/min")
    else:
        # We've hit the min/max limits
        if error > 0 and current_pump_flow >= max_pump_flow:
            print(f"WARNING: Cannot increase pump flow beyond maximum {max_pump_flow} L/min")
        elif error < 0 and current_pump_flow <= min_pump_flow:
            print(f"WARNING: Cannot decrease pump flow below minimum {min_pump_flow} L/min")

    # Check if we've reached the limits of adjustment
    convergence_achieved = (new_pump_flow == current_pump_flow) or (abs(error) <= convergence_tolerance)

    return new_pump_flow, convergence_achieved


def adjust_sweep_for_target_vco2(pulse, ecmo_config, target_vco2, current_vco2, paco2, ph,
                                 min_sweep_flow, max_sweep_flow,
                                 sweep_flow_increment, convergence_tolerance):
    """
    Adjusts the ECMO sweep gas flow to achieve target CO2 removal (VCO2)

    This implements the Smart Sweep control algorithm shown in the PDF.

    Args:
        pulse: PulseEngine instance
        ecmo_config: SEExtracorporealMembraneOxygenationDeviceConfiguration
        target_vco2: Target CO2 removal rate in mL/min
        current_vco2: Current CO2 removal rate in mL/min
        paco2: Current arterial CO2 partial pressure in mmHg
        ph: Current blood pH
        min_sweep_flow: Minimum sweep gas flow in L/min
        max_sweep_flow: Maximum sweep gas flow in L/min
        sweep_flow_increment: Increment for sweep flow adjustment in L/min
        convergence_tolerance: Acceptable difference from target VCO2

    Returns:
        tuple: (adjusted_sweep_flow, convergence_achieved)
    """
    # Get current sweep flow
    current_sweep_flow = ecmo_config.get_settings().get_sweep_gas_flow().get_value(VolumePerTimeUnit.L_Per_min)

    # Calculate the error (difference from target)
    error = target_vco2 - current_vco2

    # Check if we're already within acceptable range
    if abs(error) <= convergence_tolerance:
        print(f"VCO2 at {current_vco2:.1f} mL/min is within tolerance of target {target_vco2:.1f} mL/min")
        return current_sweep_flow, True

    # Determine direction of adjustment
    if error > 0:  # VCO2 is too low, need to increase sweep flow
        new_sweep_flow = min(current_sweep_flow + sweep_flow_increment, max_sweep_flow)
    else:  # VCO2 is too high, need to decrease sweep flow
        new_sweep_flow = max(current_sweep_flow - sweep_flow_increment, min_sweep_flow)

    # Apply the new sweep flow setting
    if new_sweep_flow != current_sweep_flow:
        ecmo_config.get_settings().get_sweep_gas_flow().set_value(new_sweep_flow, VolumePerTimeUnit.L_Per_min)
        pulse.process_action(ecmo_config)
        print(f"Adjusted sweep flow from {current_sweep_flow:.2f} to {new_sweep_flow:.2f} L/min")
        print(f"Current pH: {ph:.2f}, PaCO2: {paco2:.1f} mmHg, VCO2: {current_vco2:.1f} mL/min")
    else:
        # We've hit the min/max limits
        if error > 0 and current_sweep_flow >= max_sweep_flow:
            print(f"WARNING: Cannot increase sweep flow beyond maximum {max_sweep_flow} L/min")
        elif error < 0 and current_sweep_flow <= min_sweep_flow:
            print(f"WARNING: Cannot decrease sweep flow below minimum {min_sweep_flow} L/min")

    # Check if we've reached the limits of adjustment
    convergence_achieved = (new_sweep_flow == current_sweep_flow) or (abs(error) <= convergence_tolerance)

    return new_sweep_flow, convergence_achieved


def log_data_point(time_s, svo2, pump_flow, target_svo2, csv_path):
    """Log data point to CSV file"""
    with open(csv_path, 'a', newline='') as csvfile:
        csv_writer = csv.writer(csvfile)
        # Convert SvO2 from fraction to percentage if needed for plotting
        csv_writer.writerow([time_s, svo2, pump_flow, target_svo2])


def log_sweep_data_point(time_s, vco2, sweep_flow, target_vco2, paco2, ph, co2_exhaust_percent, bicarbonate, csv_path):
    """Log sweep control data point to CSV file"""
    with open(csv_path, 'a', newline='') as csvfile:
        csv_writer = csv.writer(csvfile)
        csv_writer.writerow([time_s, vco2, sweep_flow, target_vco2, paco2, ph, co2_exhaust_percent, bicarbonate])


def plot_svo2_results(csv_file_path):
    """
    Generate a plot of SvO2 values over time with setpoint lines and pump flow on secondary axis.

    Args:
        csv_file_path: Path to the CSV file with simulation results

    Returns:
        matplotlib.pyplot object with the generated plot
    """

    # Load the data from CSV
    try:
        # Full path with directory
        full_path = f"./test_results/study/{csv_file_path}"
        df = pd.read_csv(full_path)
    except FileNotFoundError:
        # Try direct path
        try:
            df = pd.read_csv(csv_file_path)
        except FileNotFoundError:
            print(f"Error: Could not find CSV file at {csv_file_path} or {full_path}")
            return

    # Extract data from our specific column format
    time_col = df['Time(s)']
    svo2_col = df['SvO2']
    pump_flow_col = df['PumpFlow(L/min)']
    setpoint_col = df['SetPoint']

    # Convert SvO2 from fraction to percentage
    svo2_percent = svo2_col * 100
    setpoint_percent = setpoint_col * 100

    # Create figure and primary axis for SvO2
    fig, ax1 = plt.subplots(figsize=(14, 8))

    # Plot the SvO2 data on the primary axis
    svo2_line = ax1.plot(time_col, svo2_percent, '-', linewidth=2, color='blue', label='SvO2 Measurement')

    # Set labels and colors for primary axis (SvO2)
    ax1.set_xlabel('Time [s]', fontsize=12)
    ax1.set_ylabel('SvO2 values [%]', fontsize=12, color='blue')
    ax1.tick_params(axis='y', labelcolor='blue')

    # Set y-axis limits to match example (70-95%) for SvO2
    ax1.set_ylim(70, 95)

    # Create secondary axis for Pump Flow
    ax2 = ax1.twinx()

    # Plot the Pump Flow data on the secondary axis
    flow_line = ax2.plot(time_col, pump_flow_col, '-', linewidth=2, color='green', label='Pump Flow')

    # Set labels and colors for secondary axis (Pump Flow)
    ax2.set_ylabel('Pump Flow [L/min]', fontsize=12, color='green')
    ax2.tick_params(axis='y', labelcolor='green')

    # Set reasonable y-axis limits for pump flow
    min_flow = max(0, pump_flow_col.min() - 0.5)
    max_flow = pump_flow_col.max() + 0.5
    ax2.set_ylim(min_flow, max_flow)

    # Find the unique setpoints and their time ranges
    unique_setpoints = setpoint_col.unique()
    setpoint_colors = ['red', 'darkblue', 'black']
    setpoint_lines = []

    for i, setpoint in enumerate(unique_setpoints):
        # Find all times where this setpoint is active
        mask = setpoint_col == setpoint
        if not any(mask):
            continue

        start_time = time_col[mask].iloc[0]
        # Find where setpoint changes or use the end of data
        next_idx = df[mask].index[-1] + 1
        if next_idx < len(df):
            end_time = time_col.iloc[next_idx]
        else:
            end_time = time_col.iloc[-1]

        setpoint_value = setpoint * 100  # Convert to percentage
        color_idx = i % len(setpoint_colors)

        # Draw horizontal dashed line for the setpoint
        setpoint_line = ax1.hlines(y=setpoint_value, xmin=start_time, xmax=end_time,
                                   colors=setpoint_colors[color_idx], linestyles='dashed', linewidth=1.5,
                                   label=f'Setpoint = {setpoint_value:.0f}%')
        setpoint_lines.append(setpoint_line)

        # Add text label next to the line
        label_x = start_time + 20  # Offset a bit from start
        ax1.text(label_x, setpoint_value + 1, f'Setpoint = {setpoint_value:.0f}%',
                 color=setpoint_colors[color_idx], fontsize=9)

    # Customize the plot
    plt.title('Closed Loop Response at Various Setpoints with Pump Flow', fontsize=14)
    plt.grid(True, linestyle='--', alpha=0.7)

    # Combine all lines for the legend
    lines = svo2_line + flow_line
    labels = [l.get_label() for l in lines]

    # Add setpoint labels to the legend
    for i, setpoint in enumerate(unique_setpoints):
        if i < len(setpoint_lines):
            # Add each setpoint line to the legend
            lines.append(setpoint_lines[i])
            labels.append(f'Setpoint = {setpoint * 100:.0f}%')

    # Add the legend
    fig.legend(lines, labels, loc='lower right', bbox_to_anchor=(0.95, 0.15))

    # Adjust layout to make room for the legend
    plt.tight_layout(rect=[0, 0, 0.95, 1])

    # Save the figure
    output_path = './test_results/study/Pump_Control_Plot.png'
    plt.savefig(output_path, bbox_inches='tight')
    print(f"Plot saved to {output_path}")

    # Show the plot
    plt.show()

    return plt


def plot_sweep_results(csv_file_path):
    """
    Generate plots showing the Smart Sweep control algorithm results.
    Creates two separate figures matching Figures 5 and 6 in the images.

    Args:
        csv_file_path: Path to the CSV file with simulation results

    Returns:
        tuple: (fig1, fig2) matplotlib figure objects with the generated plots
    """
    # Load the data from CSV
    try:
        # Full path with directory
        full_path = f"./test_results/study/{csv_file_path}"
        df = pd.read_csv(full_path)
    except FileNotFoundError:
        # Try direct path
        try:
            df = pd.read_csv(csv_file_path)
        except FileNotFoundError:
            print(f"Error: Could not find CSV file at {csv_file_path} or {full_path}")
            return None, None

    # Extract data from our specific column format
    time_col = df['Time(s)']
    vco2_col = df['VCO2(mL/min)']
    sweep_flow_col = df['SweepFlow(L/min)']
    target_vco2_col = df['TargetVCO2(mL/min)']
    paco2_col = df['PaCO2(mmHg)']
    ph_col = df['pH']
    co2_exhaust_col = df['CO2Exhaust(%)']
    bicarbonate_col = df['Bicarbonate(mmol/L)']

    # Create Figure 1 - VCO2, Sweep, and CO2 Percentage
    fig1, axs1 = plt.subplots(3, 1, figsize=(10, 8), sharex=True)

    # Plot A - VCO2 and target
    axs1[0].plot(time_col, vco2_col, '-', color='orange', linewidth=2, label='VCO2')
    axs1[0].plot(time_col, target_vco2_col, '--', color='black', linewidth=1, label='VCO2 setpoint')
    axs1[0].set_ylabel('VCO2 (mL/min)', fontsize=10)
    axs1[0].set_ylim(0, 150)  # Set y-axis limits to match the image
    axs1[0].legend()
    axs1[0].grid(True, linestyle='-', alpha=0.3)
    axs1[0].set_title('A)', loc='left')

    # Plot B - Sweep Gas Flow
    axs1[1].plot(time_col, sweep_flow_col, '-', color='orange', linewidth=2)
    axs1[1].set_ylabel('Sweep (L/min)', fontsize=10)
    axs1[1].set_ylim(0, 15)  # Set y-axis limits to match the image
    axs1[1].grid(True, linestyle='-', alpha=0.3)
    axs1[1].set_title('B)', loc='left')

    # Plot C - CO2 Exhaust Percentage
    axs1[2].plot(time_col, co2_exhaust_col, '-', color='orange', linewidth=2)
    axs1[2].set_ylabel('CO2\nPercentage', fontsize=10)
    axs1[2].set_ylim(0, 3)  # Set y-axis limits to match the image
    axs1[2].set_xlabel('Time (s)', fontsize=10)
    axs1[2].grid(True, linestyle='-', alpha=0.3)
    axs1[2].set_title('C)', loc='left')

    plt.tight_layout()

    # Save Figure 1
    output_path1 = './test_results/study/Sweep_Control_Figure1.png'
    plt.savefig(output_path1, bbox_inches='tight')
    print(f"Figure 1 saved to {output_path1}")

    # Create Figure 2 - pH, PaCO2, Bicarbonate, and Sweep
    fig2, axs2 = plt.subplots(4, 1, figsize=(10, 10), sharex=True)

    # Plot A - pH
    axs2[0].plot(time_col, ph_col, '-', color='orange', linewidth=2)
    axs2[0].set_ylabel('pH', fontsize=10)
    axs2[0].set_ylim(7.4, 7.8)  # Set y-axis limits to match the image
    axs2[0].grid(True, linestyle='-', alpha=0.3)
    axs2[0].set_title('A)', loc='left')

    # Plot B - Arterial CO2
    axs2[1].plot(time_col, paco2_col, '-', color='orange', linewidth=2)
    axs2[1].set_ylabel('Arterial CO2', fontsize=10)
    axs2[1].set_ylim(0, 30)  # Set y-axis limits to match the image
    axs2[1].grid(True, linestyle='-', alpha=0.3)
    axs2[1].set_title('B)', loc='left')

    # Plot C - Bicarbonate
    axs2[2].plot(time_col, bicarbonate_col, '-', color='orange', linewidth=2)
    axs2[2].set_ylabel('Bicarbonate\n(mmol/L)', fontsize=10)
    axs2[2].set_ylim(0, 20)  # Set y-axis limits to match the image
    axs2[2].grid(True, linestyle='-', alpha=0.3)
    axs2[2].set_title('C)', loc='left')

    # Plot D - Sweep
    axs2[3].plot(time_col, sweep_flow_col, '-', color='orange', linewidth=2)
    axs2[3].set_ylabel('Sweep (L/min)', fontsize=10)
    axs2[3].set_ylim(0, 12)  # Set y-axis limits to match the image
    axs2[3].set_xlabel('Time (s)', fontsize=10)
    axs2[3].grid(True, linestyle='-', alpha=0.3)
    axs2[3].set_title('D)', loc='left')

    plt.tight_layout()

    # Save Figure 2
    output_path2 = './test_results/study/Sweep_Control_Figure2.png'
    plt.savefig(output_path2, bbox_inches='tight')
    print(f"Figure 2 saved to {output_path2}")

    # Create another figure for PaCO2 vs Exhaust CO2%
    fig3, ax = plt.subplots(figsize=(10, 8))
    ax.scatter(co2_exhaust_col, paco2_col, color='orange', alpha=0.7)
    ax.set_xlabel('Exhaust CO2%', fontsize=12)
    ax.set_xlim(0, 3.5)  # Set x-axis limits to match the image
    ax.set_ylabel('Arterial PCO2 (mmHg)', fontsize=12)
    ax.set_ylim(0, 60)  # Set y-axis limits to match the image
    ax.set_title('Arterial PCO2 vs Exhaust CO2%', fontsize=14)
    ax.grid(True, linestyle='--', alpha=0.7)

    # Save Figure 3
    output_path3 = './test_results/study/PaCO2_vs_ExhaustCO2_Plot.png'
    plt.savefig(output_path3, bbox_inches='tight')
    print(f"Plot saved to {output_path3}")

    plt.show()

    return plt


def Study_ECMOController():
    print("Using Pulse Version " + version() + "-" + git_hash())

    pulse = PulseEngine()

    # You can have pulse make a log file for you,
    # Pulse will only write a log if you pass a filename
    pulse.set_log_filename("./test_results/study/Study_ECMOController.py.log")

    # You can also have Pulse write to the console (std::cout)
    # By default this is off
    pulse.log_to_console(True)

    # By default, NOTHING is written to file/log/pulled to python
    # You must explictly do one or more of the above to get log messages somewhere

    # Data Requests are used to get access to the hundreds of parameters available in Pulse
    # To learn more about Data Requests please look at the data request section here:
    # https://pulse.kitware.com/_scenario_file.html

    data_request_indexes = {}
    data_requests = [
        # ------------------------------------------
        # From System Architecture Diagram
        # ------------------------------------------
        # Physiology Monitor
        SEDataRequest.create_physiology_request("HeartRate", unit=FrequencyUnit.Per_min),  # HR
        SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min),  # RR
        SEDataRequest.create_physiology_request("OxygenSaturation"),  # SpO2
        SEDataRequest.create_physiology_request("EndTidalCarbonDioxidePressure", unit=PressureUnit.mmHg),  # ETCO2
        SEDataRequest.create_physiology_request("ClinicalOxygenConsumption", unit=VolumePerTimeUnit.mL_Per_min),  # VO2
        SEDataRequest.create_physiology_request("SkinTemperature", unit=TemperatureUnit.C),  # RT (Rectal Temp proxy)

        # Pressure Catheter
        SEDataRequest.create_liquid_compartment_request("Aorta", "Pressure", unit=PressureUnit.mmHg),  # ABP
        SEDataRequest.create_physiology_request("MeanArterialPressure", unit=PressureUnit.mmHg),  # MAP
        SEDataRequest.create_physiology_request("SystolicArterialPressure", unit=PressureUnit.mmHg),  # SBP
        SEDataRequest.create_physiology_request("DiastolicArterialPressure", unit=PressureUnit.mmHg),  # DBP

        # Liquid Compartment Pressures
        SEDataRequest.create_liquid_compartment_request("VenaCava", "Pressure", unit=PressureUnit.mmHg),  # VBP
        SEDataRequest.create_liquid_compartment_request("PulmonaryArteries", "Pressure", unit=PressureUnit.mmHg),  # PAP
        # Pressure-Volume Loop System
        SEDataRequest.create_liquid_compartment_request("LeftHeart", "Pressure", unit=PressureUnit.mmHg),  # LVP
        SEDataRequest.create_liquid_compartment_request("LeftHeart", "Volume", unit=VolumeUnit.mL),  # LV Vol

        # EKG Electrode
        SEDataRequest.create_ecg_request("Lead3ElectricPotential", unit=ElectricPotentialUnit.mV),  # EKG

        # Blood Gas Analyzer
        SEDataRequest.create_liquid_compartment_substance_request("Aorta", "Oxygen", "PartialPressure",
                                                                  unit=PressureUnit.mmHg),  # PaO2
        SEDataRequest.create_liquid_compartment_substance_request("Aorta", "CarbonDioxide", "PartialPressure",
                                                                  unit=PressureUnit.mmHg),  # PaCO2
        SEDataRequest.create_physiology_request("BloodPH"),  # pH

        # Hematology Analyzer
        SEDataRequest.create_physiology_request("Hematocrit"),  # HCT
        SEDataRequest.create_physiology_request("HemoglobinContent", unit=MassUnit.g),  # HGB
        SEDataRequest.create_physiology_request("RedBloodCellCount", unit=AmountPerVolumeUnit.ct_Per_uL),  # RBC
        SEDataRequest.create_physiology_request("WhiteBloodCellCount", unit=AmountPerVolumeUnit.ct_Per_uL),  # WBC
        # TODO: Get from CBC assessment
        #SEDataRequest.create_physiology_request("PlateletCount", unit=AmountPerVolumeUnit.ct_Per_uL),  # PLT

        # ------------------------------------------
        # For Automation
        # ------------------------------------------
        # Ventilator Initialization
        SEDataRequest.create_liquid_compartment_substance_request("VenaCava", "Oxygen", "Saturation"),  # SvO2

        # Smart Pump
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("InletOxygenSaturation"),  # ECMO SvO2

        # Smart Sweep
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("MembraneLungCarbonDioxideContribution",
                                                                                unit=VolumePerTimeUnit.mL_Per_min),
        # VCO2
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("SweepGasFlow",
                                                                                unit=VolumePerTimeUnit.L_Per_min),
        # Sweep
        SEDataRequest.create_gas_compartment_substance_request("ExtracorporealMembraneOxygenationDeviceOxygenatorGas",
                                                               "CarbonDioxide", "VolumeFraction"),  # CO2ML
        SEDataRequest.create_liquid_compartment_substance_request("Aorta", "Bicarbonate", "Molarity",
                                                                  unit=AmountPerVolumeUnit.mmol_Per_L)  # HCO3
        # pH and PaCO2 added previously
    ]

    data_req_mgr = SEDataRequestManager(data_requests)
    # Store the index of the venous oxygen saturation request (+1 for time at index 0)
    # !!! MAKE SURE THESE MATCH THE DATA REQUESTS !!!
    data_request_indexes = {
        'HR': 1,
        'RR': 2,
        'SpO2': 3,
        'ETCO2': 4,
        'VO2': 5,
        'RT': 6,
        'ABP': 7,
        'MAP': 8,
        'SBP': 9,
        'DBP': 10,
        'VBP': 11,
        'PAP': 12,
        'LVP': 13,
        'LV Vol': 14,
        'EKG': 15,
        'PaO2': 16,
        'PaCO2': 17,
        'pH': 18,
        'HCT': 19,
        'HGB': 20,
        'RBC': 21,
        'WBC': 22,
        'SvO2': 23,
        'ECMO SvO2': 24,
        'VCO2': 25,
        'Sweep': 26,
        'CO2ML': 27,
        'HCO3': 28
    }

    # NOTE: If No data requests are being provided, Pulse will return the default vitals data
    # In addition to getting this data back via this API
    # You can have Pulse write the data you have requested to a CSV file
    csv_file_path = "Study_ECMOController.py.csv"
    full_path = f"./test_results/study/{csv_file_path}"
    data_req_mgr = SEDataRequestManager(data_requests)
    data_req_mgr.set_results_filename(full_path)

    # There are several ways to initialize an engine to a patient
    start_type = eStartType.State
    if start_type is eStartType.State:  # The engine is ready instantaneously
        if not pulse.serialize_from_file("./states/StandardMale@0s.json", data_req_mgr):
            print("Unable to load initial state file")
            return
        # Stabilization will require the engine to run for several minutes
        # to get to a homeostatic state based on your patients properties
    elif start_type is eStartType.Stabilize_PatientFile or \
            start_type is eStartType.Stabilize_PatientObject:
        pc = SEPatientConfiguration()
        # Add a patient definition to our patient configuration
        if start_type is eStartType.Stabilize_PatientFile:
            # We can point to a patient file on disk
            pc.set_patient_file("./patients/StandardMale.json")
        elif start_type is eStartType.Stabilize_PatientObject:
            # We can create our own patient
            p = pc.get_patient()
            # You only need to set sex and all other properties will be computed
            # per https://pulse.kitware.com/_patient_methodology.html
            # Let's  load up a file from disk (You don't have to start with a file)
            serialize_patient_from_file("./patients/StandardMale.json", p)
            # Now let's modify a few properties
            p.set_name("NewPatient")
            p.get_age().set_value(22, TimeUnit.yr)
            p.get_height().set_value(72, LengthUnit.inch)
            p.get_weight().set_value(180, MassUnit.lb)
            p.get_heart_rate_baseline().set_value(72, FrequencyUnit.Per_min)
            p.get_systolic_arterial_pressure_baseline().set_value(117, PressureUnit.mmHg)
            p.get_diastolic_arterial_pressure_baseline().set_value(72, PressureUnit.mmHg)
            p.get_respiration_rate_baseline().set_value(12, FrequencyUnit.Per_min)

        # By default, pulse will look for data files in the working directory of your program "./"
        # You can change that in your patient configuration
        pc.set_data_root_dir("./")

        # Initialize the engine with our configuration
        # Optionally you can provide a data_dir root where Pulse will look for required data files
        if not pulse.initialize_engine(pc, data_req_mgr):
            print("Unable to load stabilize engine")
            return

    # You can get the initial patient at any time
    # But it will not change, so once is good
    # All values will be set to what the engine stabilized to
    initialPatient = SEPatient()
    pulse.get_initial_patient(initialPatient)
    print("Sex: " + str(initialPatient.get_sex()))
    print("Age: " + str(initialPatient.get_age()))
    print("Height: " + str(initialPatient.get_height()))
    print("Weight: " + str(initialPatient.get_weight()))

    # Get some data from the engine
    # The results array contains a value for each of the data requests made above
    # The order of the array is in the same order as the data requests array is
    # NOTE that the results array also contains the simulation time at results[0]
    # So the length is Number of Data Requests + 1
    # Think of this array as starting at index 1, and in the same order as above
    results = pulse.pull_data()
    data_req_mgr.to_console(results)

    # ARDS
    ards = SEAcuteRespiratoryDistressSyndromeExacerbation()
    ards.get_severity(eLungCompartment.LeftLung).set_value(ARDS_SEVERITY)
    ards.get_severity(eLungCompartment.RightLung).set_value(ARDS_SEVERITY)
    pulse.process_action(ards)

    # Apnea
    dyspnea = SEDyspnea()
    dyspnea.get_tidal_volume_severity().set_value(1.0)
    pulse.process_action(dyspnea)

    # Mechanical Ventilator
    intubation = SEIntubation()
    intubation.set_type(eIntubationType.Tracheal)
    pulse.process_action(intubation)

    ventilator = SEMechanicalVentilatorVolumeControl()
    ventilator.set_connection(eSwitch.On)
    ventilator.set_mode(eMechanicalVentilator_VolumeControlMode.ContinuousMandatoryVentilation)
    ventilator.set_inspiration_waveform(eDriverWaveform.Square)
    ventilator.get_inspiratory_period().set_value(INSPIRATORY_PERIOD, TimeUnit.s)
    ventilator.get_flow().set_value(VENTILATOR_FLOW, VolumePerTimeUnit.L_Per_min)
    ventilator.get_fraction_inspired_oxygen().set_value(VENTILATOR_FIO2)
    ventilator.get_positive_end_expired_pressure().set_value(VENTILATOR_PEEP, PressureUnit.cmH2O)
    ventilator.get_respiration_rate().set_value(VENTILATOR_RESP_RATE, FrequencyUnit.Per_min)
    ventilator.get_tidal_volume().set_value(VENTILATOR_TIDAL_VOLUME, VolumeUnit.mL)

    # Find optimal ventilator settings
    # Main ventilator control loop
    print("\n=== Starting Ventilator Control Algorithm ===")
    print(f"Target SvO2: {VENTILATOR_TARGET_SVO2:.3f}")
    print(f"Starting tidal volume: {VENTILATOR_TIDAL_VOLUME:.1f} mL")

    # Process initial ventilator settings
    pulse.process_action(ventilator)

    # Initialize control variables
    current_tidal_volume = VENTILATOR_TIDAL_VOLUME
    convergence_achieved = False
    attempt_count = 0

    # Run the control loop until convergence or max attempts reached
    while not convergence_achieved and attempt_count < VENTILATOR_MAX_ADJUSTMENT_ATTEMPTS:
        # Advance time to allow patient to stabilize
        # TODO: Use AdvanceUntilStable
        minutes_to_advance = VENTILATOR_TIME_BETWEEN_ADJUSTMENTS
        print(f"\nAdvancing simulation by {VENTILATOR_TIME_BETWEEN_ADJUSTMENTS} minutes...")
        pulse.advance_time_s(minutes_to_advance * 60)

        # Get SvO2
        results = pulse.pull_data()
        current_svo2 = results[data_request_indexes['SvO2']]

        print(f"Attempt {attempt_count + 1}/{VENTILATOR_MAX_ADJUSTMENT_ATTEMPTS}")
        print(f"Current SvO2: {current_svo2:.3f}, Target: {VENTILATOR_TARGET_SVO2:.3f}")

        # Adjust ventilator settings
        current_tidal_volume, convergence_achieved = adjust_ventilator_for_target_svo2(
            pulse, ventilator, VENTILATOR_TARGET_SVO2, current_svo2,
            VENTILATOR_MIN_TIDAL_VOLUME, VENTILATOR_MAX_TIDAL_VOLUME,
            VENTILATOR_TIDAL_VOLUME_INCREMENT, VENTILATOR_ADJUSTMENT_CONVERGENCE_TOLERANCE
        )

        print(f"Current Tidal Volume: {current_tidal_volume:.1f} mL")

        results = pulse.pull_data()
        data_req_mgr.to_console(results)

        # Increment attempt counter
        attempt_count += 1

    # Report final status
    if convergence_achieved:
        print("\n=== Ventilator Control Algorithm Converged ===")
        print(f"Final SvO2: {current_svo2:.3f} (Target: {VENTILATOR_TARGET_SVO2:.3f})")
        print(f"Final Tidal Volume: {current_tidal_volume:.1f} mL")
        print(f"Convergence achieved in {attempt_count} iterations")
    else:
        print("\n=== Ventilator Control Algorithm Failed to Converge ===")
        print(f"Final SvO2: {current_svo2:.3f} (Target: {VENTILATOR_TARGET_SVO2:.3f})")
        print(f"Final Tidal Volume: {current_tidal_volume:.1f} mL")
        print(f"Maximum adjustment attempts ({VENTILATOR_MAX_ADJUSTMENT_ATTEMPTS}) reached")

    print("=== Ventilator Control Algorithm Complete ===\n")

    # ECMO
    ecmo_config = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    ecmo_settings = ecmo_config.get_settings()

    # Set locations
    ecmo_settings.set_inlet_location(ECMO_INLET_LOCATION)
    ecmo_settings.set_outlet_location(ECMO_OUTLET_LOCATION)

    # Set flow rates and gas parameters
    ecmo_settings.get_pump_flow().set_value(ECMO_PUMP_FLOW, VolumePerTimeUnit.L_Per_min)
    ecmo_settings.get_fraction_of_inspired_oxygen().set_value(ECMO_FIO2)
    ecmo_settings.get_supply_pressure().set_value(ECMO_SUPPLY_PRESSURE, PressureUnit.mmHg)
    ecmo_settings.get_sweep_gas_flow().set_value(ECMO_SWEEP_GAS_FLOW, VolumePerTimeUnit.L_Per_min)

    # Set membrane properties
    ecmo_settings.get_oxygen_membrane_diffusing_capacity().set_value(
        ECMO_O2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)
    ecmo_settings.get_carbon_dioxide_membrane_diffusing_capacity().set_value(
        ECMO_CO2_MEMBRANE_DIFFUSING_CAPACITY, VolumePerTimePressureUnit.mL_Per_min_mmHg)

    pulse.process_action(ecmo_config)

    # Allow stabilization time after initial setup
    print("\n=== Stabilizing patient with initial settings ===")
    pulse.advance_time_s(120)
    results = pulse.pull_data()
    data_req_mgr.to_console(results)

    # Smart Blood Pump Controller - implements the setpoints shown in the graph
    print("\n=== Starting Smart Blood Pump Controller ===")
    print(f"Will cycle through setpoints: {[int(sp * 100) for sp in SVO2_SETPOINTS]}% SvO2")

    # Output to a separate CSV file for plotting
    csv_file_name = "Pump_Controller.csv"
    full_path = f"./test_results/study/{csv_file_name}"

    # Create the directory if it doesn't exist
    os.makedirs(os.path.dirname(full_path), exist_ok=True)

    # Initialize CSV file with headers
    with open(full_path, 'w', newline='') as csvfile:
        csv_writer = csv.writer(csvfile)
        # Write headers - add whatever columns you need
        csv_writer.writerow(['Time(s)', 'SvO2', 'PumpFlow(L/min)', 'SetPoint'])

    # Initialize data logging variables
    last_log_time = 0

    total_simulation_time = 0  # Track total simulation time

    # Cycle through each setpoint
    for setpoint_idx, target_svo2 in enumerate(SVO2_SETPOINTS):
        print(f"\n=== Setting SvO2 target to {target_svo2 * 100:.0f}% ===")
        setpoint_start_time = total_simulation_time

        # Continue adjusting until we've spent enough time at this setpoint
        while total_simulation_time - setpoint_start_time < SETPOINT_DURATION:
            # Get current SvO2
            results = pulse.pull_data()
            current_svo2 = results[data_request_indexes['ECMO SvO2']]
            simulation_time_s = results[0]  # Time is always the first element

            # Get current pump flow
            current_pump_flow = ecmo_config.get_settings().get_pump_flow().get_value(VolumePerTimeUnit.L_Per_min)

            print(
                f"Time: {simulation_time_s:.1f}s, Current SvO2: {current_svo2 * 100:.1f}%, Target: {target_svo2 * 100:.1f}%")

            # Log data at the specified interval
            if total_simulation_time - last_log_time >= DATA_LOGGING_INTERVAL:
                log_data_point(total_simulation_time, current_svo2, current_pump_flow, target_svo2, full_path)
                last_log_time = total_simulation_time

            # Adjust ECMO settings
            current_pump_flow, _ = adjust_ecmo_for_target_svo2(
                pulse, ecmo_config, target_svo2, current_svo2,
                MIN_PUMP_FLOW, MAX_PUMP_FLOW,
                PUMP_FLOW_INCREMENT, ADJUSTMENT_CONVERGENCE_TOLERANCE
            )

            # Log current pump flow
            print(f"Current Pump Flow: {current_pump_flow:.2f} L/min")

            # Advance simulation time
            pulse.advance_time_s(TIME_BETWEEN_ADJUSTMENTS)
            total_simulation_time += TIME_BETWEEN_ADJUSTMENTS

            # If we've exceeded the setpoint duration, break out
            if total_simulation_time - setpoint_start_time >= SETPOINT_DURATION:
                break

        # Make sure we log a data point at each setpoint transition
        log_data_point(total_simulation_time, current_svo2, current_pump_flow, target_svo2, full_path)

    print("\n=== Smart Blood Pump Control Sequence Complete ===")
    print(f"Total simulation time: {total_simulation_time} seconds")

    # Now run the Smart Sweep Control algorithm
    print("\n=== Starting Smart Sweep Controller ===")
    print(f"Will cycle through VCO2 setpoints: {VCO2_SETPOINTS} mL/min")

    # Output to a separate CSV file for plotting sweep control results
    sweep_csv_file_name = "Sweep_Controller.csv"
    sweep_full_path = f"./test_results/study/{sweep_csv_file_name}"

    # Initialize CSV file with headers for sweep control
    with open(sweep_full_path, 'w', newline='') as csvfile:
        csv_writer = csv.writer(csvfile)
        csv_writer.writerow(['Time(s)', 'VCO2(mL/min)', 'SweepFlow(L/min)', 'TargetVCO2(mL/min)',
                             'PaCO2(mmHg)', 'pH', 'CO2Exhaust(%)', 'Bicarbonate(mmol/L)'])

    # Reset simulation time counter for sweep control phase
    sweep_total_time = 0
    last_sweep_log_time = 0

    # Cycle through each VCO2 setpoint
    for setpoint_idx, target_vco2 in enumerate(VCO2_SETPOINTS):
        print(f"\n=== Setting VCO2 target to {target_vco2:.0f} mL/min ===")
        sweep_setpoint_start_time = sweep_total_time

        # Continue adjusting until we've spent enough time at this setpoint
        while sweep_total_time - sweep_setpoint_start_time < VCO2_SETPOINT_DURATION:
            # Get current data
            results = pulse.pull_data()
            current_vco2 = results[data_request_indexes['VCO2']]
            current_paco2 = results[data_request_indexes['PaCO2']]
            current_ph = results[data_request_indexes['pH']]
            current_co2_exhaust = results[data_request_indexes['CO2ML']]
            current_hco3 = results[data_request_indexes['HCO3']]
            simulation_time_s = results[0]

            # Get current sweep flow
            current_sweep_flow = ecmo_config.get_settings().get_sweep_gas_flow().get_value(VolumePerTimeUnit.L_Per_min)

            print(f"Time: {simulation_time_s:.1f}s, Current VCO2: {current_vco2:.1f} mL/min, "
                  f"Target: {target_vco2:.1f} mL/min")
            print(f"Current pH: {current_ph:.2f}, PaCO2: {current_paco2:.1f} mmHg")

            # Log data at the specified interval
            if sweep_total_time - last_sweep_log_time >= SWEEP_DATA_LOGGING_INTERVAL:
                log_sweep_data_point(sweep_total_time, current_vco2, current_sweep_flow, target_vco2,
                                     current_paco2, current_ph, current_co2_exhaust * 100, current_hco3, sweep_full_path)
                last_sweep_log_time = sweep_total_time

            # Adjust ECMO sweep settings
            current_sweep_flow, _ = adjust_sweep_for_target_vco2(
                pulse, ecmo_config, target_vco2, current_vco2, current_paco2, current_ph,
                MIN_SWEEP_FLOW, MAX_SWEEP_FLOW,
                SWEEP_FLOW_INCREMENT, SWEEP_ADJUSTMENT_CONVERGENCE_TOLERANCE
            )

            # Log current sweep flow
            print(f"Current Sweep Flow: {current_sweep_flow:.2f} L/min")

            # Advance simulation time
            pulse.advance_time_s(SWEEP_TIME_BETWEEN_ADJUSTMENTS)
            sweep_total_time += SWEEP_TIME_BETWEEN_ADJUSTMENTS

            # If we've exceeded the setpoint duration, break out
            if sweep_total_time - sweep_setpoint_start_time >= VCO2_SETPOINT_DURATION:
                break

        # Make sure we log a data point at each setpoint transition
        log_sweep_data_point(sweep_total_time, current_vco2, current_sweep_flow, target_vco2,
                             current_paco2, current_ph, current_co2_exhaust * 100, current_hco3, sweep_full_path)

    print("\n=== Smart Sweep Control Sequence Complete ===")
    print(f"Total sweep control simulation time: {sweep_total_time} seconds")

    # Final data pull
    results = pulse.pull_data()
    data_req_mgr.to_console(results)

    # Clear the engine when done
    pulse.clear()

    # Plot results
    print("\n=== Generating plots ===")
    plot_svo2_results(csv_file_name)
    plot_sweep_results(sweep_csv_file_name)


if __name__ == "__main__":
    Study_ECMOController()
