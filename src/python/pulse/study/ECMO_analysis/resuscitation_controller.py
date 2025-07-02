# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import sys
import logging
from enum import Enum
from pulse.cdm.engine import eSerializationFormat, SEDataRequestManager, SEDataRequest
from pulse.cdm.engine import IEventHandler, SEEventChange, ILoggerForward, eEvent

from pulse.cdm.patient import eSex, SEPatient, SEPatientConfiguration
from pulse.cdm.patient_actions import SEHemorrhage, eHemorrhage_Compartment, SESubstanceInfusion, \
    SESubstanceCompoundInfusion
from pulse.engine.PulseEngine import PulseEngine, version, hash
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

# Settings
MAP_THRESHOLD_mmHg = 65
HR_THRESHOLD_bpm = 110
HB_THRESHOLD_g_Per_dL = 10.5 # Using conversion factor of 1.5 for pig (7 g/dL) to human

TIME_BETWEEN_SAMPLES_s = 60
END_TIME_hr = 2

# Reassessment intervals
NOREPINEPHRINE_REASSESS_s = 600  # 10 minutes
PLASMALYTE_REASSESS_s = 600  # 10 minutes
PRBC_REASSESS_s = 1800  # 30 minutes

# Norepinephrine dosing
NOREPINEPHRINE_INFUSION_mcg_per_kg_per_min = 0.02


class eStartType(Enum):
    State = 0
    Stabilize_PatientFile = 1
    Stabilize_PatientObject = 2


class InterventionTracker:
    """Track the timing of interventions"""

    def __init__(self):
        self.last_norepinephrine_time = -float('inf')
        self.last_plasmalyte_time = -float('inf')
        self.last_prbc_time = -float('inf')
        self.norepinephrine_infusion_active = False


class TimelineEvent:
    """Track timeline events for annotation"""

    def __init__(self, time_s, event_type, description):
        self.time_s = time_s
        self.event_type = event_type  # 'hemorrhage', 'intervention', 'threshold'
        self.description = description


class TimelineTracker:
    """Track all timeline events for plotting"""

    def __init__(self):
        self.events = []

    def add_event(self, time_s, event_type, description):
        """Add a timeline event"""
        self.events.append(TimelineEvent(time_s, event_type, description))

    def get_events_by_type(self, event_type):
        """Get events filtered by type"""
        return [event for event in self.events if event.event_type == event_type]


def log_data_point(time_s, current_MAP, current_HR, current_Hb, current_BV, interventions, csv_path):
    """Log data point to CSV file"""
    with open(csv_path, 'a', newline='') as csvfile:
        csv_writer = csv.writer(csvfile)
        csv_writer.writerow([time_s, current_MAP, current_HR, current_Hb, current_BV] + interventions)


def norepinephrine_controller(pulse, current_MAP, current_time_s, tracker, patient_weight_kg, timeline_tracker):
    """Check MAP and administer norepinephrine as needed"""
    interventions = []

    if current_MAP < MAP_THRESHOLD_mmHg:
        # Check if enough time has passed since last intervention
        if current_time_s - tracker.last_norepinephrine_time >= NOREPINEPHRINE_REASSESS_s:

            # Start infusion if not already active
            if not tracker.norepinephrine_infusion_active:
                infusion = SESubstanceInfusion()
                infusion.set_comment("Start norepinephrine infusion")
                infusion.set_substance("Norepinephrine")

                # Calculate infusion rate based on patient weight
                # Convert mcg/kg/min to mg/min for the concentration we're using
                dose_mcg_per_min = NOREPINEPHRINE_INFUSION_mcg_per_kg_per_min * patient_weight_kg
                dose_mg_per_min = dose_mcg_per_min / 1000.0

                # Assuming concentration of 1.0 mg/mL (adjust as needed)
                concentration_mg_per_mL = 1.0
                flow_rate_mL_per_min = dose_mg_per_min / concentration_mg_per_mL

                infusion.get_rate().set_value(flow_rate_mL_per_min, VolumePerTimeUnit.mL_Per_min)
                infusion.get_concentration().set_value(concentration_mg_per_mL, MassPerVolumeUnit.mg_Per_mL)
                pulse.process_action(infusion)

                tracker.norepinephrine_infusion_active = True
                tracker.last_norepinephrine_time = current_time_s
                intervention_msg = f"Norepinephrine started: {dose_mcg_per_min:.2f} mcg/min"
                interventions.append(intervention_msg)
                timeline_tracker.add_event(current_time_s, 'intervention', intervention_msg)
    else:
        # Stop infusion if MAP is above threshold and infusion is active
        if tracker.norepinephrine_infusion_active:
            infusion = SESubstanceInfusion()
            infusion.set_comment("Stop norepinephrine infusion")
            infusion.set_substance("Norepinephrine")
            infusion.get_rate().set_value(0, VolumePerTimeUnit.mL_Per_min)
            infusion.get_concentration().set_value(0, MassPerVolumeUnit.mg_Per_mL)
            pulse.process_action(infusion)

            tracker.norepinephrine_infusion_active = False
            intervention_msg = "Norepinephrine stopped"
            interventions.append(intervention_msg)
            timeline_tracker.add_event(current_time_s, 'intervention', intervention_msg)

    return interventions


def plasmalyte_controller(pulse, current_HR, current_BV, current_time_s, tracker, patient_initial_blood_volume_L,
                          timeline_tracker):
    """Check HR and BV and administer PlasmaLyte as needed"""
    interventions = []

    if current_HR > HR_THRESHOLD_bpm and current_BV + 1.0 < patient_initial_blood_volume_L:
        # Check if enough time has passed since last intervention
        if current_time_s - tracker.last_plasmalyte_time >= PLASMALYTE_REASSESS_s:
            # Administer PlasmaLyte
            substance_compound = SESubstanceCompoundInfusion()
            substance_compound.set_comment("Provide PlasmaLyte at 1L over 5 minutes")
            substance_compound.set_compound("Saline")  # jbw - Figure out how to use PlasmaLyte
            rate = 1.0 / 5.0  # 1L over 5 minutes
            substance_compound.get_rate().set_value(rate, VolumePerTimeUnit.L_Per_min)
            substance_compound.get_bag_volume().set_value(1.0, VolumeUnit.L)
            pulse.process_action(substance_compound)

            tracker.last_plasmalyte_time = current_time_s
            intervention_msg = "PlasmaLyte 1L given"
            interventions.append(intervention_msg)
            timeline_tracker.add_event(current_time_s, 'intervention', intervention_msg)

    return interventions


def rbc_controller(pulse, current_Hb, current_time_s, tracker, timeline_tracker):
    """Check Hb and administer pRBC as needed"""
    interventions = []

    if current_Hb < HB_THRESHOLD_g_Per_dL:
        # Check if enough time has passed since last intervention
        if current_time_s - tracker.last_prbc_time >= PRBC_REASSESS_s:
            # Calculate Hb deficit: for each 1 g/dL below threshold, give 1 unit
            hb_deficit = HB_THRESHOLD_g_Per_dL - current_Hb
            units_needed = max(1, int(np.ceil(hb_deficit)))  # At least 1 unit, round up for partial deficits

            # Administer packed red blood cells
            for unit in range(units_needed):
                substance_compound = SESubstanceCompoundInfusion()
                substance_compound.set_comment(f"Provide unit {unit + 1} of packed red blood cells")
                substance_compound.set_compound("PackedRBC")
                rate = 0.3 / 15.0  # 300mL over 15 minutes per unit
                substance_compound.get_rate().set_value(rate, VolumePerTimeUnit.L_Per_min)
                substance_compound.get_bag_volume().set_value(0.3, VolumeUnit.L)  # 300mL per unit
                pulse.process_action(substance_compound)

            tracker.last_prbc_time = current_time_s
            intervention_msg = f"pRBC {units_needed} unit(s) given (Hb deficit: {hb_deficit:.1f} g/dL)"
            interventions.append(intervention_msg)
            timeline_tracker.add_event(current_time_s, 'intervention', intervention_msg)

    return interventions


def plot_results(csv_file_path, timeline_tracker):
    """Generate plots from the CSV data with timeline annotations"""
    # Read the CSV file
    full_path = f"./test_results/study/{csv_file_path}"

    try:
        df = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    # Convert time from seconds to minutes
    df['Time(min)'] = df['Time(s)'] / 60

    # Create figure with subplots - Blood Volume at top, then MAP, HR, Hemoglobin
    fig, axes = plt.subplots(4, 1, figsize=(14, 12), sharex=True)

    # Plot Blood Volume (moved to top)
    ax1 = axes[0]
    ax1.plot(df['Time(min)'], df['BloodVolume(L)'], 'c-', linewidth=2, label='Blood Volume')
    ax1.set_ylabel('Blood Volume (L)', fontsize=12)
    ax1.set_title('Blood Volume', fontsize=14)
    ax1.legend()
    ax1.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax1.margins(y=0.1)

    # Plot MAP
    ax2 = axes[1]
    ax2.plot(df['Time(min)'], df['MAP(mmHg)'], 'b-', linewidth=2, label='MAP')
    ax2.axhline(y=MAP_THRESHOLD_mmHg, color='r', linestyle='--', alpha=0.7,
                label=f'Threshold ({MAP_THRESHOLD_mmHg} mmHg)')
    ax2.set_ylabel('MAP (mmHg)', fontsize=12)
    ax2.set_title('Mean Arterial Pressure', fontsize=14)
    ax2.legend()
    ax2.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax2.margins(y=0.1)

    # Plot HR
    ax3 = axes[2]
    ax3.plot(df['Time(min)'], df['HR(bpm)'], 'g-', linewidth=2, label='HR')
    ax3.axhline(y=HR_THRESHOLD_bpm, color='r', linestyle='--', alpha=0.7, label=f'Threshold ({HR_THRESHOLD_bpm} bpm)')
    ax3.set_ylabel('Heart Rate (bpm)', fontsize=12)
    ax3.set_title('Heart Rate', fontsize=14)
    ax3.legend()
    ax3.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax3.margins(y=0.1)

    # Plot Hemoglobin
    ax4 = axes[3]
    ax4.plot(df['Time(min)'], df['Hb(g/dL)'], 'm-', linewidth=2, label='Hb')
    ax4.axhline(y=HB_THRESHOLD_g_Per_dL, color='r', linestyle='--', alpha=0.7,
                label=f'Threshold ({HB_THRESHOLD_g_Per_dL} g/dL)')
    ax4.set_ylabel('Hemoglobin (g/dL)', fontsize=12)
    ax4.set_xlabel('Time (minutes)', fontsize=12)
    ax4.set_title('Hemoglobin Concentration', fontsize=14)
    ax4.legend()
    ax4.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax4.margins(y=0.1)

    # Filter events for specific subplots
    hemorrhage_events = timeline_tracker.get_events_by_type('hemorrhage')

    # Norepinephrine events (for MAP plot)
    norepinephrine_events = [event for event in timeline_tracker.events
                             if 'Norepinephrine' in event.description]

    # PlasmaLyte events (for HR plot)
    plasmalyte_events = [event for event in timeline_tracker.events
                         if 'PlasmaLyte' in event.description]

    # pRBC events (for Hemoglobin plot)
    prbc_events = [event for event in timeline_tracker.events
                   if 'pRBC' in event.description]

    # Add hemorrhage annotations to Blood Volume plot (top plot)
    for event in hemorrhage_events:
        time_min = event.time_s / 60
        ax1.axvline(x=time_min, color='red', linestyle='-', alpha=0.8, linewidth=2)

        # Add text label
        y_pos = ax1.get_ylim()[1] * 0.9
        label_text = 'Start' if 'started' in event.description.lower() else 'Stop'
        ax1.annotate(f'Hemorrhage {label_text}',
                     xy=(time_min, y_pos),
                     xytext=(time_min + 1, y_pos),
                     fontsize=10, ha='left', va='center',
                     bbox=dict(boxstyle="round,pad=0.3", facecolor='red', alpha=0.7, edgecolor='black'),
                     arrowprops=dict(arrowstyle='->', color='red', lw=1))

    # Add norepinephrine annotations to MAP plot
    for i, event in enumerate(norepinephrine_events):
        time_min = event.time_s / 60
        ax2.axvline(x=time_min, color='orange', linestyle='--', alpha=0.8, linewidth=2)

        # Alternate label positions to avoid overlap
        y_pos = ax2.get_ylim()[1] * (0.95 - (i % 2) * 0.1)
        label_text = 'Start' if 'started' in event.description else 'Stop'
        ax2.annotate(f'Norepinephrine {label_text}',
                     xy=(time_min, y_pos),
                     xytext=(time_min + 1, y_pos),
                     fontsize=9, ha='left', va='center',
                     bbox=dict(boxstyle="round,pad=0.2", facecolor='orange', alpha=0.7, edgecolor='black'),
                     arrowprops=dict(arrowstyle='->', color='orange', lw=1))

    # Add PlasmaLyte annotations to HR plot
    for i, event in enumerate(plasmalyte_events):
        time_min = event.time_s / 60
        ax3.axvline(x=time_min, color='blue', linestyle='--', alpha=0.8, linewidth=2)

        y_pos = ax3.get_ylim()[1] * (0.95 - (i % 2) * 0.1)
        ax3.annotate('PlasmaLyte Given',
                     xy=(time_min, y_pos),
                     xytext=(time_min + 1, y_pos),
                     fontsize=9, ha='left', va='center',
                     bbox=dict(boxstyle="round,pad=0.2", facecolor='blue', alpha=0.7, edgecolor='black'),
                     arrowprops=dict(arrowstyle='->', color='blue', lw=1))

    # Add pRBC annotations to Hemoglobin plot
    for i, event in enumerate(prbc_events):
        time_min = event.time_s / 60
        ax4.axvline(x=time_min, color='purple', linestyle='--', alpha=0.8, linewidth=2)

        y_pos = ax4.get_ylim()[1] * (0.95 - (i % 2) * 0.1)
        # Extract units from description if available
        units_text = event.description.split()[-2] if 'unit' in event.description else ''
        ax4.annotate(f'pRBC {units_text} Given',
                     xy=(time_min, y_pos),
                     xytext=(time_min + 1, y_pos),
                     fontsize=9, ha='left', va='center',
                     bbox=dict(boxstyle="round,pad=0.2", facecolor='purple', alpha=0.7, edgecolor='black'),
                     arrowprops=dict(arrowstyle='->', color='purple', lw=1))

    plt.tight_layout()

    # Save the figure
    output_path = "./test_results/study/ResuscitationController_Plots.png"
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    print(f"Plots saved to: {output_path}")

    # Create comprehensive vital signs plot
    fig2, ax = plt.subplots(figsize=(12, 8))

    # Normalize values for combined plotting
    ax.plot(df['Time(min)'], df['MAP(mmHg)'], 'b-', linewidth=2, label='MAP (mmHg)')
    ax.plot(df['Time(min)'], df['HR(bpm)'], 'g-', linewidth=2, label='HR (bpm)')
    ax.plot(df['Time(min)'], df['Hb(g/dL)'] * 10, 'm-', linewidth=2, label='Hb (g/dL × 10)')
    ax.plot(df['Time(min)'], df['BloodVolume(L)'] * 20, 'c-', linewidth=2, label='Blood Volume (L × 20)')

    # Add timeline annotations for key events
    for event in hemorrhage_events:
        time_min = event.time_s / 60
        ax.axvline(x=time_min, color='red', linestyle='-', alpha=0.7, linewidth=2)

    for event in norepinephrine_events:
        time_min = event.time_s / 60
        ax.axvline(x=time_min, color='orange', linestyle='--', alpha=0.7, linewidth=1)

    ax.set_xlabel('Time (minutes)', fontsize=12)
    ax.set_ylabel('Value', fontsize=12)
    ax.set_title('Vital Signs During Hemorrhage and Resuscitation', fontsize=14)
    ax.legend(bbox_to_anchor=(1.05, 1), loc='upper left')
    ax.grid(True, alpha=0.3)

    plt.tight_layout()
    plt.savefig("./test_results/study/ResuscitationController_VitalSigns.png", dpi=300, bbox_inches='tight')

    plt.show()

    return plt


def Study_ResuscitationController():
    print("Using Pulse Version " + version() + "-" + hash())

    pulse = PulseEngine()

    # You can have pulse make a log file for you,
    # Pulse will only write a log if you pass a filename
    pulse.set_log_filename("./test_results/study/Study_ResuscitationController.py.log")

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
        SEDataRequest.create_substance_request("Hemoglobin", "BloodConcentration", unit=MassPerVolumeUnit.g_Per_dL),
        # TODO: Get from CBC assessment
        # SEDataRequest.create_physiology_request("PlateletCount", unit=AmountPerVolumeUnit.ct_Per_uL),  # PLT

        # Testing
        SEDataRequest.create_physiology_request("BloodVolume", unit=VolumeUnit.L),  # BV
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
        'Hb': 23,
        'BV': 24
    }

    # NOTE: If No data requests are being provided, Pulse will return the default vitals data
    # In addition to getting this data back via this API
    # You can have Pulse write the data you have requested to a CSV file
    csv_file_path = "Study_ResuscitationController.py.csv"
    full_path = f"./test_results/study/{csv_file_path}"
    data_req_mgr = SEDataRequestManager(data_requests)
    data_req_mgr.set_results_filename(full_path)

    # There are several ways to initialize an engine to a patient
    start_type = eStartType.Stabilize_PatientFile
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

    # Get patient properties
    patient_weight_kg = initialPatient.get_weight().get_value(MassUnit.kg)
    patient_initial_blood_volume_L = initialPatient.get_blood_volume_baseline().get_value(VolumeUnit.L)

    # Initialize timeline tracker
    timeline_tracker = TimelineTracker()

    # Get some data from the engine
    # The results array contains a value for each of the data requests made above
    # The order of the array is in the same order as the data requests array is
    # NOTE that the results array also contains the simulation time at results[0]
    # So the length is Number of Data Requests + 1
    # Think of this array as starting at index 1, and in the same order as above
    results = pulse.pull_data()
    data_req_mgr.to_console(results)

    # Output to a separate CSV file for plotting
    csv_file_name = "ResuscitationControllerOutputs.csv"
    plot_csv_path = f"./test_results/study/{csv_file_name}"

    # Create the directory if it doesn't exist
    os.makedirs(os.path.dirname(plot_csv_path), exist_ok=True)

    # Initialize CSV file with headers - now includes blood volume
    with open(plot_csv_path, 'w', newline='') as csvfile:
        csv_writer = csv.writer(csvfile)
        # Write headers - add columns for blood volume and interventions
        csv_writer.writerow(['Time(s)', 'MAP(mmHg)', 'HR(bpm)', 'Hb(g/dL)', 'BloodVolume(L)', 'Interventions'])

    # Stage 4 hemorrhage
    hemorrhage_start_time = results[0]  # Current simulation time
    timeline_tracker.add_event(hemorrhage_start_time, 'hemorrhage', 'Hemorrhage started (Stage 4)')

    hemorrhage = SEHemorrhage()
    hemorrhage.set_comment("Start the hemorrhage")
    hemorrhage.set_compartment(eHemorrhage_Compartment.RightLeg)
    hemorrhage.get_flow_rate().set_value(75, VolumePerTimeUnit.mL_Per_min)
    pulse.process_action(hemorrhage)
    hemorrhage.set_compartment(eHemorrhage_Compartment.VenaCava)
    hemorrhage.get_flow_rate().set_value(125, VolumePerTimeUnit.mL_Per_min)
    pulse.process_action(hemorrhage)

    # Log data during hemorrhage phase
    hemorrhage_duration_s = 700
    hemorrhage_log_interval_s = TIME_BETWEEN_SAMPLES_s  # Log every 30 seconds during hemorrhage

    for t in range(0, hemorrhage_duration_s, hemorrhage_log_interval_s):
        pulse.advance_time_s(hemorrhage_log_interval_s)
        results = pulse.pull_data()

        current_MAP = results[data_request_indexes['MAP']]
        current_HR = results[data_request_indexes['HR']]
        current_Hb = results[data_request_indexes['Hb']]
        current_BV = results[data_request_indexes['BV']]
        current_time = results[0]

        log_data_point(current_time, current_MAP, current_HR, current_Hb, current_BV,
                       ['Hemorrhage active'], plot_csv_path)

    # Stop the hemorrhage
    results = pulse.pull_data()
    hemorrhage_stop_time = results[0]  # Current simulation time
    timeline_tracker.add_event(hemorrhage_stop_time, 'hemorrhage', 'Hemorrhage stopped')

    hemorrhage.set_comment("Stop the hemorrhage")
    hemorrhage.set_compartment(eHemorrhage_Compartment.RightLeg)
    hemorrhage.get_flow_rate().set_value(0, VolumePerTimeUnit.mL_Per_min)
    pulse.process_action(hemorrhage)
    hemorrhage.set_compartment(eHemorrhage_Compartment.VenaCava)
    hemorrhage.get_flow_rate().set_value(0, VolumePerTimeUnit.mL_Per_min)
    pulse.process_action(hemorrhage)

    results = pulse.pull_data()
    data_req_mgr.to_console(results)

    # Initialize data logging variables
    last_log_time = hemorrhage_stop_time
    total_simulation_time = hemorrhage_stop_time  # Continue from where hemorrhage stopped

    # Initialize intervention tracker
    tracker = InterventionTracker()

    # Continue adjusting until we've spent enough time at this setpoint
    end_time_s = END_TIME_hr * 3600 + hemorrhage_stop_time  # Add hemorrhage time to total
    while total_simulation_time < end_time_s:
        # Get current values
        results = pulse.pull_data()
        current_MAP = results[data_request_indexes['MAP']]
        current_HR = results[data_request_indexes['HR']]
        current_Hb = results[data_request_indexes['Hb']]
        current_BV = results[data_request_indexes['BV']]

        # Apply controllers
        interventions = []
        interventions.extend(
            norepinephrine_controller(pulse, current_MAP, total_simulation_time, tracker, patient_weight_kg,
                                      timeline_tracker))
        interventions.extend(
            plasmalyte_controller(pulse, current_HR, current_BV, total_simulation_time, tracker,
                                  patient_initial_blood_volume_L, timeline_tracker))
        interventions.extend(rbc_controller(pulse, current_Hb, total_simulation_time, tracker, timeline_tracker))

        simulation_time_s = results[0]  # Time is always the first element

        # Log data at the specified interval
        if total_simulation_time - last_log_time >= TIME_BETWEEN_SAMPLES_s:
            log_data_point(total_simulation_time, current_MAP, current_HR, current_Hb, current_BV,
                           ['; '.join(interventions)] if interventions else [''], plot_csv_path)
            last_log_time = total_simulation_time

        # Advance simulation time
        pulse.advance_time_s(TIME_BETWEEN_SAMPLES_s)
        total_simulation_time += TIME_BETWEEN_SAMPLES_s

    # Final data pull
    results = pulse.pull_data()
    data_req_mgr.to_console(results)

    # Clear the engine when done
    pulse.clear()

    # Plot results with timeline annotations
    print("\n=== Generating plots with timeline annotations ===")
    plot_results(csv_file_name, timeline_tracker)


Study_ResuscitationController()
