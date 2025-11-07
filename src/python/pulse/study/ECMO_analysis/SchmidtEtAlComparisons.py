import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
from pathlib import Path


def get_pump_flow_sim_data(sim_df, location, metric):
    column_mapping = {
        ('Right Atrium', 'PO2'): 'RightHeart-Oxygen-PartialPressure(mmHg)',
        ('Right Atrium', 'SO2'): 'RightHeart-Oxygen-Saturation',
        ('Right Atrium', 'PCO2'): 'RightHeart-CarbonDioxide-PartialPressure(mmHg)',
        ('Pulmonary Artery', 'PO2'): 'PulmonaryArteries-Oxygen-PartialPressure(mmHg)',
        ('Pulmonary Artery', 'SO2'): 'PulmonaryArteries-Oxygen-Saturation(mmHg)',
        ('Pulmonary Artery', 'PCO2'): 'PulmonaryArteries-CarbonDioxide-PartialPressure(mmHg)',
        ('Peripheral Artery', 'PO2'): 'Aorta-Oxygen-PartialPressure(mmHg)',
        ('Peripheral Artery', 'SO2'): 'Aorta-Oxygen-Saturation',
        ('Peripheral Artery', 'PCO2'): 'Aorta-CarbonDioxide-PartialPressure(mmHg)'
    }
    
    column = column_mapping.get((location, metric))
    flow_col = 'ExtracorporealMembraneOxygenationDevice-BloodFlow(L/min)'
    
    if column and column in sim_df.columns and flow_col in sim_df.columns:
        # Find transition points where ECMO flow changes
        flow_values = sim_df[flow_col]
        transition_indices = []
        
        # Look for specific flow transitions: 5.8->4.6, 4.6->3.5, 3.5->2.4
        expected_transitions = [(5.8, 4.6), (4.6, 3.5), (3.5, 2.4)]
        
        for i in range(1, len(flow_values)):
            prev_flow = round(flow_values.iloc[i-1], 1)
            curr_flow = round(flow_values.iloc[i], 1)
            
            # Check if this matches one of our expected transitions
            for from_flow, to_flow in expected_transitions:
                if prev_flow == from_flow and curr_flow == to_flow:
                    transition_indices.append(i)
                    break
        
        # Extract values at the last stable point before each transition
        final_values = []
        
        # Get last stable value before first transition (5.8 L/min setting)
        if transition_indices:
            # Take value just before first transition
            stable_idx = max(0, transition_indices[0] - 1)
            value = sim_df[column].iloc[stable_idx]
            if metric == 'SO2':
                value = value * 100
            stable_time = sim_df['Time(s)'].iloc[stable_idx]
            stable_flow = sim_df[flow_col].iloc[stable_idx]
            print(f"{location} {metric}: 5.8 L/min at t={stable_time:.2f}s (flow={stable_flow:.1f} L/min): {value:.2f}")
            final_values.append(value)
            
            # Add values at last stable point before each subsequent transition (skip first one)
            for i, trans_idx in enumerate(transition_indices[1:], 1):
                # Take value just before this transition
                stable_idx = max(0, trans_idx - 1)
                value = sim_df[column].iloc[stable_idx]
                if metric == 'SO2':
                    value = value * 100
                stable_time = sim_df['Time(s)'].iloc[stable_idx]
                stable_flow = sim_df[flow_col].iloc[stable_idx]
                
                if i == 1:
                    flow_label = "4.6 L/min"
                elif i == 2:
                    flow_label = "3.5 L/min"
                else:
                    flow_label = "2.4 L/min"
                    
                print(f"{location} {metric}: {flow_label} at t={stable_time:.2f}s (flow={stable_flow:.1f} L/min): {value:.2f}")
                final_values.append(value)
                
            # If we need the final 2.4 L/min value and don't have enough transitions
            if len(final_values) == 3:
                # Take a late stable point for the final flow setting
                final_idx = min(len(sim_df) - 50, len(sim_df) - 1)
                value = sim_df[column].iloc[final_idx]
                if metric == 'SO2':
                    value = value * 100
                final_time = sim_df['Time(s)'].iloc[final_idx]
                final_flow = sim_df[flow_col].iloc[final_idx]
                print(f"{location} {metric}: 2.4 L/min at t={final_time:.2f}s (flow={final_flow:.1f} L/min): {value:.2f}")
                final_values.append(value)
        
        # Return values in descending flow order (100%, 70%, 50%, 40%)
        return final_values[:4] if len(final_values) >= 4 else None
    return None


def create_pump_flow_whisker_plots():
    base_dir = Path(__file__).parent
    
    digitized_pump_df = pd.read_csv(base_dir / "ShmidtEtAl_DigitizedPumpFlow.csv")

    # Use relative path from current working directory
    sim_results_path = Path("./test_results/scenarios/ECMO/SchmidtEtAl_PumpFlowResults.csv")
    figure_path = Path("./test_results/study/PumpFlowComparison.png")
    
    fig, axes = plt.subplots(3, 1, figsize=(8, 10))
    fig.subplots_adjust(hspace=0.3)
    
    locations = ['Right Atrium', 'Pulmonary Artery', 'Peripheral Artery']
    metrics = ['PO2', 'SO2', 'PCO2']
    metric_units = {'PO2': 'mmHg', 'SO2': '%', 'PCO2': 'mmHg'}
    y_labels = {'PO2': 'PO₂ (mmHg)', 'SO2': 'SO₂ (%)', 'PCO2': 'PCO₂ (mmHg)'}
    
    for i, metric in enumerate(metrics):
        ax = axes[i]
        all_whisker_data = []
        all_positions = []
        labels = []
        
        for location in locations:
            location_data = digitized_pump_df[digitized_pump_df['Location'] == location]
            positions = location_data['ECMO Flow (%)'].values
            
            q1_col = f'{metric} Q1 ({"mmHg" if metric != "SO2" else "%"})'
            q3_col = f'{metric} Q3 ({"mmHg" if metric != "SO2" else "%"})'
            median_col = f'{metric} Median ({"mmHg" if metric != "SO2" else "%"})'
            min_col = f'{metric} Min ({"mmHg" if metric != "SO2" else "%"})'
            max_col = f'{metric} Max ({"mmHg" if metric != "SO2" else "%"})'
            
            # Sort by flow percentage in descending order (high to low)
            location_data_sorted = location_data.sort_values('ECMO Flow (%)', ascending=False)
            
            for idx, (_, row) in enumerate(location_data_sorted.iterrows()):
                all_whisker_data.append([
                    row[min_col],
                    row[q1_col],
                    row[median_col],
                    row[q3_col],
                    row[max_col]
                ])
                all_positions.append(idx * 3 + len(all_positions) // 4 * 12 + 1)
                labels.append(f'{int(row["ECMO Flow (%)"])}%')
        
        bp = ax.boxplot(all_whisker_data, positions=all_positions, widths=0.8,
                       patch_artist=True, showmeans=False, whis=[0, 100])
        
        # Style the boxes
        for j, patch in enumerate(bp['boxes']):
            patch.set_facecolor('lightgray')
            patch.set_edgecolor('black')
            patch.set_linewidth(1)
        
        for whisker in bp['whiskers']:
            whisker.set_linewidth(1)
            whisker.set_color('black')
        
        for cap in bp['caps']:
            cap.set_linewidth(1)
            cap.set_color('black')
        
        for median in bp['medians']:
            median.set_linewidth(1.5)
            median.set_color('black')
        
        # Add simulation results if available
        if sim_results_path.exists():
            sim_df = pd.read_csv(sim_results_path)
            for j, location in enumerate(locations):
                sim_values = get_pump_flow_sim_data(sim_df, location, metric)
                if sim_values is not None:
                    sim_positions = [idx * 3 + j * 12 + 1 for idx in range(len(sim_values))]
                    ax.plot(sim_positions, sim_values, 'ro-', 
                           markersize=6, linewidth=1.5, label=f'{location} - Sim' if j == 0 else '')
        else:
            print(f"Simulation results not found at {sim_results_path}. "
                  "Run the ECMO automated validation to generate the CSV data.")
        
        # Formatting
        ax.set_ylabel(y_labels[metric], fontsize=12)
        
        # Set specific y-axis limits for each metric
        if metric == 'PO2':
            ax.set_ylim(0, 200)
        elif metric == 'SO2':
            ax.set_ylim(60, 100)
        elif metric == 'PCO2':
            ax.set_ylim(25, None)  # min=25, max=auto
        
        # Only show x-axis labels on bottom plot
        if i == 2:  # Bottom plot
            label_positions = []
            custom_labels = []
            flow_mappings = {100: '100%', 70: '70%', 50: '50%', 40: '40%'}
            for j in range(3):  # 3 locations
                location_data = digitized_pump_df[digitized_pump_df['Location'] == locations[j]]
                # Sort flows in descending order for labels
                flows = sorted(location_data['ECMO Flow (%)'].values, reverse=True)
                for k, flow in enumerate(flows):
                    label_positions.append(k * 3 + j * 12 + 1)
                    custom_labels.append(f'{int(flow)}%')
            
            ax.set_xticks(label_positions)
            ax.set_xticklabels(custom_labels, rotation=45, ha='right', fontsize=12)
        else:
            ax.set_xticks([])
        
        # Add location labels at the top
        if i == 0:  # Only on the top plot
            ax.text(6.5/37, 1.05, 'Right Atrium', ha='center', fontsize=10, transform=ax.transAxes)
            ax.text(18.5/37, 1.05, 'Pulmonary Artery', ha='center', fontsize=10, transform=ax.transAxes)
            ax.text(30.5/37, 1.05, 'Peripheral Artery', ha='center', fontsize=10, transform=ax.transAxes)
        
        # Add vertical lines between locations
        ax.axvline(x=12.5, color='black', linewidth=0.5)
        ax.axvline(x=24.5, color='black', linewidth=0.5)
        
        ax.grid(True, alpha=0.3, axis='y')
        ax.set_xlim(0, 37)  # Normal x-axis, data order handles the reversal
    
    # Add main x-axis label
    fig.text(0.5, 0.02, 'ECMO Max Flow', ha='center', fontsize=12)
    
    plt.tight_layout()
    plt.subplots_adjust(bottom=0.1)
    plt.savefig(figure_path, dpi=300, bbox_inches='tight')
    plt.show()


def get_sweep_gas_flow_sim_data(sim_df, metric):
    column_mapping = {
        'PaO2': 'Aorta-Oxygen-PartialPressure(mmHg)',
        'PaCO2': 'Aorta-CarbonDioxide-PartialPressure(mmHg)',
        'SPAP': 'PulmonarySystolicArterialPressure(mmHg)'
    }
    
    column = column_mapping.get(metric)
    sweep_col = 'ExtracorporealMembraneOxygenationDevice-SweepGasFlow(L/min)'
    
    if column and column in sim_df.columns and sweep_col in sim_df.columns:
        # Find transition points where sweep gas flow changes
        sweep_values = sim_df[sweep_col]
        transition_indices = []
        
        # Look for specific sweep gas flow transitions: 10->8, 8->6, 6->4, 4->2
        expected_transitions = [(10.0, 8.0), (8.0, 6.0), (6.0, 4.0), (4.0, 2.0)]
        
        for i in range(1, len(sweep_values)):
            prev_sweep = round(sweep_values.iloc[i-1], 1)
            curr_sweep = round(sweep_values.iloc[i], 1)
            
            # Check if this matches one of our expected transitions
            for from_sweep, to_sweep in expected_transitions:
                if prev_sweep == from_sweep and curr_sweep == to_sweep:
                    transition_indices.append(i)
                    break
        
        # Extract values at the last stable point before each transition
        final_values = []
        
        # Get last stable value before first transition (10 L/min setting)
        if transition_indices:
            # Take value just before first transition
            stable_idx = max(0, transition_indices[0] - 1)
            value = sim_df[column].iloc[stable_idx]
            stable_time = sim_df['Time(s)'].iloc[stable_idx]
            stable_sweep = sim_df[sweep_col].iloc[stable_idx]
            print(f"{metric}: 10 L/min at t={stable_time:.2f}s (sweep={stable_sweep:.1f} L/min): {value:.2f}")
            final_values.append(value)
            
            # Add values at last stable point before each subsequent transition (skip first one)
            for i, trans_idx in enumerate(transition_indices[1:], 1):
                # Take value just before this transition
                stable_idx = max(0, trans_idx - 1)
                value = sim_df[column].iloc[stable_idx]
                stable_time = sim_df['Time(s)'].iloc[stable_idx]
                stable_sweep = sim_df[sweep_col].iloc[stable_idx]
                
                if i == 1:
                    sweep_label = "8 L/min"
                elif i == 2:
                    sweep_label = "6 L/min"
                elif i == 3:
                    sweep_label = "4 L/min"
                else:
                    sweep_label = "2 L/min"
                    
                print(f"{metric}: {sweep_label} at t={stable_time:.2f}s (sweep={stable_sweep:.1f} L/min): {value:.2f}")
                final_values.append(value)
                
            # If we need the final 2 L/min value and don't have enough transitions
            while len(final_values) < 5:
                # Take a late stable point for the final flow setting
                final_idx = min(len(sim_df) - 50, len(sim_df) - 1)
                value = sim_df[column].iloc[final_idx]
                final_time = sim_df['Time(s)'].iloc[final_idx]
                final_sweep = sim_df[sweep_col].iloc[final_idx]
                print(f"{metric}: 2 L/min at t={final_time:.2f}s (sweep={final_sweep:.1f} L/min): {value:.2f}")
                final_values.append(value)
        
        # Return values in descending flow order (10, 8, 6, 4, 2 L/min)
        return final_values[:5] if len(final_values) >= 5 else None
    return None


def create_sweep_gas_flow_whisker_plots():
    base_dir = Path(__file__).parent
    
    digitized_sweep_df = pd.read_csv(base_dir / "ShmidtEtAl_DigitizedSweepGasFlow.csv")

    # Use relative path from current working directory
    sim_results_path = Path("./test_results/scenarios/ECMO/SchmidtEtAl_SweepGasFlowResults.csv")
    figure_path = Path("./test_results/study/SweepGasFlowComparison.png")
    
    fig, axes = plt.subplots(3, 1, figsize=(6, 10))
    fig.subplots_adjust(hspace=0.3)
    
    metrics = ['PaO2', 'PaCO2', 'SPAP']
    metric_units = {'PaO2': 'mmHg', 'PaCO2': 'mmHg', 'SPAP': 'mmHg'}
    y_labels = {'PaO2': 'PaO₂ (mmHg)', 'PaCO2': 'PaCO₂ (mmHg)', 'SPAP': 'sPAP'}
    
    for i, metric in enumerate(metrics):
        ax = axes[i]
        
        positions = digitized_sweep_df['Sweep Gas Flow (L/min)'].values
        q1_col = f'{metric} Q1 (mmHg)'
        q3_col = f'{metric} Q3 (mmHg)'
        median_col = f'{metric} Median (mmHg)'
        min_col = f'{metric} Min (mmHg)'
        max_col = f'{metric} Max (mmHg)'
        
        whisker_data = []
        for _, row in digitized_sweep_df.iterrows():
            whisker_data.append([
                row[min_col],
                row[q1_col],
                row[median_col],
                row[q3_col],
                row[max_col]
            ])
        
        bp = ax.boxplot(whisker_data, positions=positions, widths=0.8,
                       patch_artist=True, showmeans=False, whis=[0, 100])
        
        # Style the boxes
        for patch in bp['boxes']:
            patch.set_facecolor('lightgray')
            patch.set_edgecolor('black')
            patch.set_linewidth(1)
        
        for whisker in bp['whiskers']:
            whisker.set_linewidth(1)
            whisker.set_color('black')
        
        for cap in bp['caps']:
            cap.set_linewidth(1)
            cap.set_color('black')
        
        for median in bp['medians']:
            median.set_linewidth(1.5)
            median.set_color('black')
        
        # Add simulation results if available
        if sim_results_path.exists():
            sim_df = pd.read_csv(sim_results_path)
            sim_values = get_sweep_gas_flow_sim_data(sim_df, metric)
            if sim_values is not None:
                ax.plot(positions[:len(sim_values)], sim_values, 'ro-', 
                       markersize=6, linewidth=1.5)
        else:
            print(f"Simulation results not found at {sim_results_path}. "
                  "Run the ECMO automated validation to generate the CSV data.")
        
        # Formatting
        ax.set_ylabel(y_labels[metric], fontsize=12)
        
        # Set specific y-axis limits for each metric
        if metric == 'PaO2':
            ax.set_ylim(0, 200)
        elif metric == 'PaCO2':
            ax.set_ylim(0, 80)
        elif metric == 'SPAP':
            ax.set_ylim(0, 65)
        
        # Only show x-axis labels on bottom plot
        if i == 2:  # Bottom plot
            ax.set_xlabel('Sweep Gas Flow (L/min)', fontsize=12)
            ax.set_xlim(12, 0)  # Reversed x-axis
            ax.set_xticks([10, 8, 6, 4, 2])
            ax.set_xticklabels(['10', '8', '6', '4', '2'])
        else:
            ax.set_xlim(12, 0)  # Reversed x-axis
            ax.set_xticks([])
        
        ax.grid(True, alpha=0.3, axis='y')
    
    plt.tight_layout()
    plt.savefig(figure_path, dpi=300, bbox_inches='tight')
    plt.show()


if __name__ == "__main__":
    create_pump_flow_whisker_plots()
    create_sweep_gas_flow_whisker_plots()