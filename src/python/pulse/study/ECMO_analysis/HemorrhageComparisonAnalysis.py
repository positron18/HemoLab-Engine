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
from scipy.signal import butter, filtfilt

def plot_for_hemorrhage_poster():
    #plot_for_Guyton_Et_Al()
    plot_for_Frankel_Et_Al()
    #plot_for_Johns_Hopkins_Data()


def plot_for_Guyton_Et_Al():
    """Generate plots from the CSV data with timeline annotations"""
    # Read the CSV file
    working_directory = os.getcwd()
    full_path =  f"./test_results/scenarios/Hemorrhage/Class4NoFluidResults.csv"

    try:
        df_nofluid = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"./test_results/scenarios/hemorrhage/Class4NoFluidFemaleResults.csv"

    try:
        df_nofluidfemale = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Cardiovascular/HemorrhagicCardiacOutputShockValidation.csv"
    try:
        df_COGuytonEtAl = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Cardiovascular/HemorrhagicMeanArterialPressureShockValidation.csv"
    try:
        df_MAPGuytonEtAl = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    # Convert time from seconds to minutes
    df_nofluid['Time(min)'] = df_nofluid['Time(s)'] / 60
    df_nofluidfemale['Time(min)'] = df_nofluidfemale['Time(s)'] / 60

    df_nofluid['Normalized MAP (%)'] = 100 * df_nofluid['MeanArterialPressure(mmHg)'] / df_nofluid['MeanArterialPressure(mmHg)'].iloc[0]
    df_nofluid['Normalized CO (%)'] = 100 * df_nofluid['CardiacOutput(L/min)'] / df_nofluid['CardiacOutput(L/min)'].iloc[0]
    df_nofluid['% BloodLoss'] = 100 * (df_nofluid['BloodVolume(L)'].iloc[0] - df_nofluid['BloodVolume(L)']) / df_nofluid['BloodVolume(L)'].iloc[0]

    df_nofluidfemale['Normalized MAP (%)'] = 100 * df_nofluidfemale['MeanArterialPressure(mmHg)'] / df_nofluid['MeanArterialPressure(mmHg)'].iloc[0]
    df_nofluidfemale['Normalized CO (%)'] = 100 * df_nofluidfemale['CardiacOutput(L/min)'] / \
                                      df_nofluidfemale['CardiacOutput(L/min)'].iloc[0]
    df_nofluidfemale['% BloodLoss'] = 100 * (df_nofluidfemale['BloodVolume(L)'].iloc[0] - df_nofluidfemale['BloodVolume(L)']) / \
                                df_nofluidfemale['BloodVolume(L)'].iloc[0]

    # Create figure with subplots - Normalized Cardiac Ouput and Normalized MAP
    fig, axes = plt.subplots(2, 1, figsize=(14, 12), sharex=True)

    # Plot Blood Volume (moved to top)
    ax1 = axes[0]
    ax1.plot(df_nofluid['% BloodLoss'], df_nofluid['Normalized MAP (%)'], 'b-', linewidth=3, label='Male Pulse')
    ax1.plot(df_nofluidfemale['% BloodLoss'], df_nofluidfemale['Normalized MAP (%)'], 'c-', linewidth=3, label='Female Pulse')
    ax1.plot(df_MAPGuytonEtAl['BloodVolumeLost(%)'], df_MAPGuytonEtAl['NormalizedMeanArterialPressure'], 'r-', linewidth=3, label='GuytonEtAl')
    ax1.set_ylabel('Normalized MAP (%)', fontsize=16)
    ax1.set_title('Normalized MAP', fontsize=18)
    ax1.tick_params(axis='both', which='major', labelsize=16)
    ax1.legend(fontsize=16)
    ax1.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax1.margins(y=0.1)

    # Plot MAP
    ax2 = axes[1]
    ax2.plot(df_nofluid['% BloodLoss'], df_nofluid['Normalized CO (%)'], 'b-', linewidth=2, label='Male Pulse')
    ax2.plot(df_nofluidfemale['% BloodLoss'], df_nofluidfemale['Normalized CO (%)'], 'c-', linewidth=2, label='Female Pulse')
    ax2.plot(df_COGuytonEtAl['BloodVolumeLost(%)'], df_COGuytonEtAl['NormalizedCardiacOutput'], 'r-', linewidth=3,
             label='GuytonEtAl')
    ax2.set_xlabel('% BloodLoss', fontsize=16)
    ax2.set_ylabel('Normalized CO (%)', fontsize=16)
    ax2.set_title('Normalized CO (%)', fontsize=18)
    ax2.tick_params(axis='both', which='major', labelsize=16)
    ax2.legend(fontsize=16)
    ax2.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax2.margins(y=0.1)

    plt.tight_layout()

    # Save the figure
    output_path = "./test_results/scenarios/hemorrhage/GuytonEtAlShockComparison_Plots.png"
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    print(f"Plots saved to: {output_path}")

    plt.show()

    full_path = f"./test_results/scenarios/Hemorrhage/Group1Results.csv"

    try:
        df_Group1 = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"./test_results/scenarios/Hemorrhage/Group2Results.csv"

    try:
        df_Group2 = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"./test_results/scenarios/Hemorrhage/Group3Results.csv"

    try:
        df_Group3 = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"./test_results/scenarios/Hemorrhage/Group4Results.csv"

    try:
        df_Group4 = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"./test_results/scenarios/Hemorrhage/Group5Results.csv"

    try:
        df_Group5 = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"./test_results/scenarios/Hemorrhage/Group6Results.csv"

    try:
        df_Group6 = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Cardiovascular/HemorrhagicGroup1Validation.csv"
    try:
        df_Group1GuytonEtAl = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Cardiovascular/HemorrhagicGroup2Validation.csv"
    try:
        df_Group2GuytonEtAl = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Cardiovascular/HemorrhagicGroup3Validation.csv"
    try:
        df_Group3GuytonEtAl = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Cardiovascular/HemorrhagicGroup4Validation.csv"
    try:
        df_Group4GuytonEtAl = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Cardiovascular/HemorrhagicGroup5Validation.csv"
    try:
        df_Group5GuytonEtAl = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Cardiovascular/HemorrhagicGroup6Validation.csv"
    try:
        df_Group6GuytonEtAl = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    df_Group1['Normalized MAP (%)'] = 100 * df_Group1['MeanArterialPressure(mmHg)'] / \
                                       df_Group1['MeanArterialPressure(mmHg)'].iloc[0]
    df_Group2['Normalized MAP (%)'] = 100 * df_Group2['MeanArterialPressure(mmHg)'] / \
                                       df_Group2['MeanArterialPressure(mmHg)'].iloc[0]
    df_Group3['Normalized MAP (%)'] = 100 * df_Group3['MeanArterialPressure(mmHg)'] / \
                                       df_Group3['MeanArterialPressure(mmHg)'].iloc[0]
    df_Group4['Normalized MAP (%)'] = 100 * df_Group4['MeanArterialPressure(mmHg)'] / \
                                       df_Group4['MeanArterialPressure(mmHg)'].iloc[0]
    df_Group5['Normalized MAP (%)'] = 100 * df_Group5['MeanArterialPressure(mmHg)'] / \
                                       df_Group5['MeanArterialPressure(mmHg)'].iloc[0]
    df_Group6['Normalized MAP (%)'] = 100 * df_Group6['MeanArterialPressure(mmHg)'] / \
                                       df_Group6['MeanArterialPressure(mmHg)'].iloc[0]

    df_Group1['Time(min)'] = df_Group1['Time(s)'] / 60
    df_Group2['Time(min)'] = df_Group1['Time(s)'] / 60
    df_Group3['Time(min)'] = df_Group1['Time(s)'] / 60
    df_Group4['Time(min)'] = df_Group2['Time(s)'] / 60
    df_Group5['Time(min)'] = df_Group3['Time(s)'] / 60
    df_Group6['Time(min)'] = df_Group4['Time(s)'] / 60

    # Create figure with subplots - Normalized Cardiac Ouput and Normalized MAP
    fig, axes = plt.subplots(2, 1, figsize=(14, 12), sharex=True)

    # Plot Blood Volume (moved to top)
    ax3 = axes[0]
    ax3.plot(df_Group1['Time(min)'], df_Group1['Normalized MAP (%)'], 'b-', linewidth=3, label='Group 1')
    ax3.plot(df_Group2['Time(min)'], df_Group2['Normalized MAP (%)'], 'c-', linewidth=3, label='Group 2')
    ax3.plot(df_Group3['Time(min)'], df_Group3['Normalized MAP (%)'], 'k-', linewidth=3, label='Group 3')
    ax3.plot(df_Group4['Time(min)'], df_Group4['Normalized MAP (%)'], 'r-', linewidth=3, label='Group 4')
    ax3.plot(df_Group5['Time(min)'], df_Group5['Normalized MAP (%)'], 'g-', linewidth=3, label='Group 5')
    ax3.plot(df_Group6['Time(min)'], df_Group6['Normalized MAP (%)'], 'm-', linewidth=3, label='Group 6')
    ax3.set_ylabel('Normalized MAP (%)', fontsize=16)
    ax3.set_title('Hemorrhage Groups - Pulse', fontsize=18)
    ax3.tick_params(axis='both', which='major', labelsize=16)
    ax3.legend(fontsize=16)
    ax3.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax3.margins(y=0.1)

    ax4 = axes[1]
    ax4.plot(df_Group1GuytonEtAl['Time(min)'], df_Group1GuytonEtAl['NormalizedMAP'], 'b-', linewidth=3, label='Group 1')
    ax4.plot(df_Group2GuytonEtAl['Time(min)'], df_Group2GuytonEtAl['NormalizedMAP'], 'c-', linewidth=3, label='Group 2')
    ax4.plot(df_Group3GuytonEtAl['Time(min)'], df_Group3GuytonEtAl['NormalizedMAP'], 'k-', linewidth=3, label='Group 3')
    ax4.plot(df_Group4GuytonEtAl['Time(min)'], df_Group4GuytonEtAl['NormalizedMAP'], 'r-', linewidth=3, label='Group 4')
    ax4.plot(df_Group5GuytonEtAl['Time(min)'], df_Group5GuytonEtAl['NormalizedMAP'], 'g-', linewidth=3, label='Group 5')
    ax4.plot(df_Group6GuytonEtAl['Time(min)'], df_Group6GuytonEtAl['NormalizedMAP'], 'm-', linewidth=3, label='Group 6')
    ax4.set_xlabel('% BloodLoss', fontsize=16)
    ax4.set_ylabel('Normalized MAP (%)', fontsize=16)
    ax4.set_title('Hemorrhage Groups - Guyton Et Al', fontsize=18)
    ax4.tick_params(axis='both', which='major', labelsize=16)
    ax4.legend(fontsize=16)
    ax4.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax4.margins(y=0.1)

    plt.tight_layout()

    # Save the figure
    output_path = "./test_results/scenarios/hemorrhage/GuytonEtAlGroupComparison_Plots.png"
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    print(f"Plots saved to: {output_path}")

    plt.show()

    return plt

def plot_for_Frankel_Et_Al():
    # Read the CSV file
    working_directory = os.getcwd()
    full_path = f"./test_results/scenarios/Hemorrhage/FrankelEtAlPhysiologic20Results.csv"

    try:
        df_Physio20 = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"./test_results/scenarios/Hemorrhage/FrankelEtAlConstant20Results.csv"

    try:
        df_Constant20 = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Scenarios/Hemorrhage/LiteratureData/FrankelEtAlPhysiologic20_Exp.csv"

    try:
        df_Physio20FrankelEtAl = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Scenarios/Hemorrhage/LiteratureData/FrankelEtAlConstant20_Exp.csv"

    try:
        df_Constant20FrankelEtAl = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    df_Physio20['Time(min)'] = df_Physio20['Time(s)'] / 60
    df_Physio20['Normalized MAP (%)'] = 100 * df_Physio20['MeanArterialPressure(mmHg)'] / \
                                       df_Physio20['MeanArterialPressure(mmHg)'].iloc[0]
    df_Physio20FrankelEtAl['Time(min)'] = df_Physio20FrankelEtAl['Time(s)'] / 60
    df_Physio20FrankelEtAl['Normalized MAP (%)'] = 100 * df_Physio20FrankelEtAl['MeanArterialPressure(mmHg)'] / \
                                        df_Physio20FrankelEtAl['MeanArterialPressure(mmHg)'].iloc[0]
    df_Constant20['Time(min)'] = df_Constant20['Time(s)'] / 60
    df_Constant20['Normalized MAP (%)'] = 100 * df_Constant20['MeanArterialPressure(mmHg)'] / \
                                        df_Constant20['MeanArterialPressure(mmHg)'].iloc[0]
    df_Constant20FrankelEtAl['Time(min)'] = df_Constant20FrankelEtAl['Time(s)'] / 60
    df_Constant20FrankelEtAl['Normalized MAP (%)'] = 100 * df_Constant20FrankelEtAl['MeanArterialPressure(mmHg)'] / \
                                          df_Constant20FrankelEtAl['MeanArterialPressure(mmHg)'].iloc[0]

    # Create figure with subplots - Normalized Cardiac Ouput and Normalized MAP
    fig, axes = plt.subplots(3, 1, figsize=(14, 12), sharex=True)

    # Plot Blood Volume (moved to top)
    ax1 = axes[0]
    ax1.plot(df_Physio20['Time(min)'], df_Physio20['Normalized MAP (%)'], 'b-', linewidth=3, label='Physiologic 20 - Pulse')
    ax1.plot(df_Physio20FrankelEtAl['Time(min)'], df_Physio20FrankelEtAl['Normalized MAP (%)'], 'm-', linewidth=3,
             label='Physiologic 20 - Frankel Et Al')
    ax1.plot(df_Constant20['Time(min)'], df_Constant20['Normalized MAP (%)'], 'c-', linewidth=3, label='Constant 20 - Pulse')
    ax1.plot(df_Constant20FrankelEtAl['Time(min)'], df_Constant20FrankelEtAl['Normalized MAP (%)'], 'k-', linewidth=3,
             label='Constant 20 - Frankel Et Al')
    ax1.set_ylabel('Normalized Mean Arterial Pressure', fontsize=16)
    ax1.set_title('Frankel Et Al Comparison - MAP', fontsize=18)
    ax1.tick_params(axis='both', which='major', labelsize=16)
    ax1.legend(fontsize=16)
    ax1.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax1.margins(y=0.1)

    ax2 = axes[1]
    ax2.plot(df_Physio20['Time(min)'], df_Physio20['HeartRate(1/min)'], 'b-', linewidth=3, label='Physiologic 20 - Pulse')
    ax2.plot(df_Constant20['Time(min)'], df_Constant20['HeartRate(1/min)'], 'c-', linewidth=3, label='Constant 20 - Pulse')
    ax2.plot(df_Physio20FrankelEtAl['Time(min)'], df_Physio20FrankelEtAl['HeartRate(1/min)'], 'm-', linewidth=3, label='Physiologic 20 - Frankel Et Al')
    ax2.plot(df_Constant20FrankelEtAl['Time(min)'], df_Constant20FrankelEtAl['HeartRate(1/min)'], 'k-', linewidth=3,
             label='Constant 20 - Frankel Et Al')
    ax2.set_ylabel('Heart Rate (beats/min)', fontsize=16)
    ax2.set_title('Frankel Et Al Comparison - Heart Rate', fontsize=18)
    ax2.tick_params(axis='both', which='major', labelsize=16)
    ax2.legend(fontsize=16)
    ax2.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax2.margins(y=0.1)

    ax3 = axes[2]
    ax3.plot(df_Physio20['Time(min)'], df_Physio20['BloodVolume(L)'], 'b-', linewidth=3, label='{Physiologic 20 - Pulse')
    ax3.plot(df_Constant20['Time(min)'], df_Constant20['BloodVolume(L)'], 'c-', linewidth=3, label='Constant 20 - Pulse')
    ax3.set_xlabel('Time (min)', fontsize=16)
    ax3.set_ylabel('Blood Volume (L)', fontsize=16)
    ax3.set_title('Frankel Et Al Comparison - Blood Volume', fontsize=18)
    ax3.tick_params(axis='both', which='major', labelsize=16)
    ax3.legend(fontsize=16)
    ax3.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax3.margins(y=0.1)

    plt.tight_layout()

    # Save the figure
    output_path = "./test_results/scenarios/hemorrhage/FrankelEtAlComparison_Plots.png"
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    print(f"Plots saved to: {output_path}")

    plt.show()

    return plt

def plot_for_Johns_Hopkins_Data():
    # Read the CSV file
    working_directory = os.getcwd()
    full_path = f"/Users/rachel.clipp/Projects/GoldevacPulse/data/human/adult/validation/Scenarios/Hemorrhage/LiteratureData/JHU_DataSet1.csv"

    try:
        df_JHU1 = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    full_path = f"./test_results/scenarios/Hemorrhage/FrankelEtAlConstant20Results.csv"

    try:
        df_Constant20 = pd.read_csv(full_path)
    except FileNotFoundError:
        print(f"CSV file not found: {full_path}")
        return None

    df_Constant20['Time(min)'] = df_Constant20['Time(s)'] / 60

    startRow = df_JHU1[df_JHU1['Notes'].str.contains('HSFastStart', na=False)].index.tolist()
    stopRow = df_JHU1[df_JHU1['Notes'].str.contains('DeathConfirmed', na=False)].index.tolist()
    start = startRow[0]
    stop = stopRow[0]
    timeAtStart = df_JHU1.iloc[start,0]
    df_JHU1_updated = df_JHU1.iloc[start:stop]
    df_JHU1_updated['MAP'] = pd.to_numeric(df_JHU1_updated['MAP'], errors='coerce')
    df_JHU1_updated['HR_EKG'] = pd.to_numeric(df_JHU1_updated['HR_EKG'], errors='coerce')
    df_JHU1_updated['ChannelTitle='] = pd.to_numeric(df_JHU1_updated['ChannelTitle='], errors='coerce')
    df_JHU1_updated['Time(s)'] = df_JHU1_updated['ChannelTitle='] - timeAtStart
    df_JHU1_updated['Time(min)'] = df_JHU1_updated['Time(s)'] / 60


    # Create figure with subplots -
    xlowerlim = 0
    xupperlim = 35
    fig, axes = plt.subplots(2, 1, figsize=(14, 12), sharex=True)

    # Plot MAP
    ax1 = axes[0]
    ax1.plot(df_Constant20['Time(min)'], df_Constant20['MeanArterialPressure(mmHg)'], 'b-', linewidth=3, label='Pulse')
    ax1.plot(df_JHU1_updated['Time(min)'], df_JHU1_updated['MAP'], 'c-', linewidth=3, label='JHU - DataSet 1')
    ax1.set_xlim(xlowerlim, xupperlim)
    ax1.set_ylabel('Mean Arterial Pressure (mmHg)', fontsize=16)
    ax1.set_title('JHU Comparison - MAP', fontsize=18)
    ax1.tick_params(axis='both', which='major', labelsize=16)
    ax1.legend(fontsize=16)
    ax1.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax1.margins(y=0.1)

    ax2 = axes[1]
    ax2.plot(df_Constant20['Time(min)'], df_Constant20['BloodVolume(L)'], 'r-', linewidth=3, label='Blood Volume - Pulse')
    ax2.set_xlim(xlowerlim, xupperlim)
    ax2.set_xlabel('Time (min)', fontsize=16)
    ax2.set_ylabel('Blood Volume (L)', fontsize=16)
    ax2.set_title('JHU Comparison - Blood Volume', fontsize=18)
    ax2.tick_params(axis='both', which='major', labelsize=16)
    ax2.legend(fontsize=16)
    ax2.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax2.margins(y=0.1)

    plt.tight_layout()

    # Save the figure
    output_path = "./test_results/scenarios/hemorrhage/JHUComparisonMAP_Plots.png"
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    print(f"Plots saved to: {output_path}")

    plt.show()

    fig, axes = plt.subplots(2, 1, figsize=(14, 12), sharex=True)

    # Plot HR
    ax1 = axes[0]
    ax1.plot(df_Constant20['Time(min)'], df_Constant20['HeartRate(1/min)'], 'b-', linewidth=3, label='Pulse')
    ax1.plot(df_JHU1_updated['Time(min)'], df_JHU1_updated['HR_EKG'], 'c-', linewidth=3, label='JHU - DataSet 1')
    ax1.set_xlim(xlowerlim, xupperlim)
    ax1.set_ylabel('Heart Rate (beats/min)', fontsize=16)
    ax1.set_title('JHU Comparison - HR', fontsize=18)
    ax1.tick_params(axis='both', which='major', labelsize=16)
    ax1.legend(fontsize=16)
    ax1.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax1.margins(y=0.1)

    ax2 = axes[1]
    ax2.plot(df_Constant20['Time(min)'], df_Constant20['BloodVolume(L)'], 'r-', linewidth=3, label = 'Blood Volume - Pulse')
    ax2.set_xlim(xlowerlim, xupperlim)
    ax2.set_xlabel('Time (min)', fontsize=16)
    ax2.set_ylabel('Blood Volume (L)', fontsize=16)
    ax2.set_title('JHU Comparison - Blood Volume', fontsize=18)
    ax2.tick_params(axis='both', which='major', labelsize=16)
    ax2.legend(fontsize=16)
    ax2.grid(True, alpha=0.3)
    # Autoscale with some padding
    ax2.margins(y=0.1)

    plt.tight_layout()

    # Save the figure
    output_path = "./test_results/scenarios/hemorrhage/JHUComparisonHR_Plots.png"
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    print(f"Plots saved to: {output_path}")

    plt.show()

    return plt

plot_for_hemorrhage_poster()