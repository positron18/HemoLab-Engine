# Hemorrhage Validation Study - Context Document

## Project Overview
Validation of Pulse Physiology Engine hemorrhagic shock simulation against experimental swine data from manuscript: "High-Frequency Arterial Pressure Power Dynamics During Hemorrhagic Shock: Coupling with Contractility and Resuscitation Response"

**Experimental setup:**
- 14 female Yorkshire swine
- Controlled hemorrhagic shock: 40% blood volume loss (20% over 10 min + 20% over 30 min)
- Three treatment groups:
  - Group 1: No resuscitation (n=5)
  - Group 2: Crystalloid resuscitation (n=5)
  - Group 3: RBC resuscitation (n=4)
- Current validation focus: Hemorrhage model WITHOUT resuscitation

## Code Structure

### Directory
`C:\A_ResearchLocal_Git\kitware-pulse-engine\src\cpp\study\polytrauma_resuscitation\`

### Files
- `main.cpp` - Hemorrhage validation driver (~400 lines)
- `generate_swine_profiles.cpp` - Patient profile generator (~250 lines)
- `CMakeLists.txt` - Build configuration (2 executables)
- `ControllerBase.h/.cpp`, `InjuryProtocol.h/.cpp`, `ScenarioConfig.h/.cpp` - Preserved but unused

### Build Targets
1. **SwineProfileGenerator** - Creates patient state files matching experimental baseline
2. **HemorrhageValidationDriver** - Runs hemorrhage simulations
3. **SensitivityAnalysisRunner** - Parameter perturbation for uncertainty quantification (ASME V&V 40)
4. **ParameterExtractionUtility** - Documents all engine parameters for Methods section

## Hemorrhage Protocol (main.cpp)

**Single validation scenario (lines 48-55):**
```cpp
const std::vector<HemorrhageScenario> SCENARIOS = {
    {0.20, 10.0, 0.20, 30.0, 0.0,
     "Validation_40pct_Biphasic",
     "Validation protocol: 40% hemorrhage (20% over 10min + 20% over 30min)"}
};
```

**Protocol details:**
- Phase 1: 20% blood loss over 10 minutes
- Phase 2: 20% blood loss over 30 minutes
- No stabilization gap between phases
- No resuscitation
- Hemorrhage compartment: VenaCava
- Simulation timestep: 30 seconds

**Stop criteria:**
- CardiovascularCollapse event
- IrreversibleState event
- MAP < 20 mmHg
- HR < 20 bpm
- 4-hour timeout (survival)

**Key functions:**
- `ExecuteHemorrhageProtocol()` - Applies biphasic hemorrhage
- `RunHemorrhagePhase()` - Controls individual phase with rate-based bleeding
- `MonitorUntilDeath()` - Tracks patient every 30s until death/timeout
- `StopCheck()` - Checks for fatal events each timestep

## Swine Patient Profiles (generate_swine_profiles.cpp)

**Baseline characteristics from manuscript Table 1:**

```cpp
const std::vector<AnimalGroup> GROUPS = {
    {"Group1_NoResus", 43.4, 87.6, 101, 1.8, 3.0, 7.45, 10.3},      // Weight, MAP, HR, Lactate, BE, pH, Hgb
    {"Group2_Crystalloid", 39.8, 73.0, 84, 1.5, 3.7, 7.43, 8.8},
    {"Group3_RBC", 42.5, 91.0, 90, 1.4, 4.0, 7.44, 9.7}
};
```

**Swine anatomical parameters:**
- Sex: Female (Yorkshire swine)
- Age: 2 years
- Height: 85 cm (torso length approximation)
- BMI: 22.0
- Body fat fraction: 0.15
- Respiratory rate baseline: 20 bpm

**Output state files:**
- `./states/swine_validation/Group1_NoResus@0s.json`
- `./states/swine_validation/Group2_Crystalloid@0s.json`
- `./states/swine_validation/Group3_RBC@0s.json`

**Note:** Pulse engine doesn't natively support swine, so profiles use adapted human parameters with swine-equivalent physiology.

## Usage

### Generate Patient Profiles (One Time)
```bash
cmake --build . --target SwineProfileGenerator
./SwineProfileGenerator
```

### Run Validation
```bash
cmake --build . --target HemorrhageValidationDriver

# Run for each group
./HemorrhageValidationDriver --patient-state ./states/swine_validation/Group1_NoResus@0s.json
./HemorrhageValidationDriver --patient-state ./states/swine_validation/Group2_Crystalloid@0s.json
./HemorrhageValidationDriver --patient-state ./states/swine_validation/Group3_RBC@0s.json
```

**Command-line options:**
- `--patient-state <file>` - Specify patient state file (required for swine profiles)
- `--help` - Show usage information

## Simulation Outputs

**Output directory:** `./test_results/studies/polytrauma_resuscitation/injury_testing/`

**Files generated per simulation:**

1. **CSV file** - `InjuryTest_Validation_40pct_Biphasic.csv`
   - Time-series data sampled every 30 seconds
   - Columns: Time_s, [16 physiological parameters]

2. **Log file** - `InjuryTest_Validation_40pct_Biphasic.log`
   - Scenario configuration
   - Phase-by-phase hemorrhage progress (logged every 2 min during hemorrhage)
   - Patient monitoring (logged every 5 min during observation)
   - Death reason and survival time
   - Final hemodynamic status

3. **Master log** - `InjuryTesting.log`
   - Overall execution summary

### CSV Data Columns (16 parameters)

**Cardiovascular (7):**
- HeartRate (beats/min)
- BloodVolume (mL)
- CardiacOutput (L/min)
- MeanArterialPressure (mmHg)
- SystolicArterialPressure (mmHg)
- DiastolicArterialPressure (mmHg)
- CentralVenousPressure (mmHg)

**Hemorrhage (2):**
- TotalHemorrhageRate (mL/s)
- TotalHemorrhagedVolume (mL)

**Oxygen/Perfusion (4):**
- OxygenSaturation (fraction, 0-1)
- ArterialOxygenPressure (mmHg)
- ArterialCarbonDioxidePressure (mmHg)
- RespirationRate (breaths/min)

**Blood Chemistry (2):**
- HemoglobinContent (g)
- BloodPH (unitless)

**Configured in:** `ConfigureDataRequests()` method (main.cpp, lines 166-192)

## Experimental Timepoint Mapping

| Experimental Timepoint | Simulation Time (min) | Simulation Time (s) | Notes |
|------------------------|----------------------|---------------------|-------|
| Baseline (BL) | 0 | 0 | Initial patient state |
| HS Fast End (HS-F) | 10 | 600 | After first 20% hemorrhage |
| HS Slow End (HS-S) | 40 | 2400 | After second 20% hemorrhage |
| Observation (Obs) | 40-70 | 2400-4200 | 30-min observation period |
| Death/Timeout | Variable | Variable | Depends on patient survival |

**Note:** Experimental data includes BR (Before Resuscitation) and AR (After Resuscitation) timepoints, but current simulation runs WITHOUT resuscitation.

## Validation Metrics

**Expected comparisons with experimental data:**
- RMSE (Root Mean Square Error) for MAP, HR, blood volume
- Concordance Correlation Coefficient (CCC) with bootstrap 95% CI
- Bland-Altman analysis for agreement assessment

**MATLAB analysis example:**
```matlab
% Load simulation data
data = readtable('InjuryTest_Validation_40pct_Biphasic.csv');

% Extract timepoints
baseline = data(data.Time_s == 0, :);
hs_fast = data(data.Time_s == 600, :);
hs_slow = data(data.Time_s == 2400, :);

% Compare with experimental means from manuscript
exp_map = [87.6; 44.4; 35.8];  % BL, HS-F, HS-S
sim_map = [baseline.MeanArterialPressure; 
           hs_fast.MeanArterialPressure; 
           hs_slow.MeanArterialPressure];

rmse = sqrt(mean((exp_map - sim_map).^2));
```

## Key Implementation Details

### Hemorrhage Execution (main.cpp)

**Rate-based hemorrhage:**
```cpp
const double rate_mL_per_min = (loss_pct * V0_mL) / duration_min;
SEHemorrhage hemorrhage;
hemorrhage.SetCompartment(eHemorrhage_Compartment::VenaCava);
hemorrhage.GetFlowRate().SetValue(rate_mL_per_min, VolumePerTimeUnit::mL_Per_min);
```

**Volume-based stopping:**
```cpp
while (current_volume > target_mL) {
    AdvanceAndTrackTime(*m_Pulse, 30.0);  // 30-second steps
    current_volume = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
}
```

### Patient Stabilization (generate_swine_profiles.cpp)

**Patient configuration:**
```cpp
patient.SetSex(eSex::Female);
patient.SetAge(2.0, TimeUnit::yr);
patient.GetWeight().SetValue(weight_kg, MassUnit::kg);
patient.GetHeight().SetValue(85.0, LengthUnit::cm);
patient.GetHeartRateBaseline().SetValue(baseline_hr_bpm, FrequencyUnit::Per_min);
patient.GetMeanArterialPressureBaseline().SetValue(baseline_map_mmHg, PressureUnit::mmHg);
```

**Stabilization:**
```cpp
pulse->InitializeEngine(config);
pulse->AdvanceModelTime(120.0, TimeUnit::s);  // 2-minute stabilization
```

## Current Limitations

1. **No resuscitation modeling** - Validation focuses only on hemorrhage phase
2. **30-second sampling** - Adequate for MAP/HR trends, not for spectral analysis (manuscript used 1000 Hz ABP)
3. **Swine approximation** - Pulse models humans; swine physiology approximated via parameter adaptation
4. **Single scenario** - Tests one hemorrhage protocol; can add more by editing SCENARIOS vector
5. **No inter-subject variability** - Each group uses mean baseline values, not individual animal profiles

## Modifying the Code

### Change hemorrhage protocol (main.cpp, line 53):
```cpp
{phase1_pct, phase1_min, phase2_pct, phase2_min, stabilize_gap_s, "label", "description"}
```

### Change swine parameters (generate_swine_profiles.cpp, lines 30-45):
```cpp
const std::vector<AnimalGroup> GROUPS = {
    {"GroupName", weight_kg, map_mmHg, hr_bpm, lactate, be, ph, hgb},
};
```

### Add physiological outputs (main.cpp, ConfigureDataRequests()):
```cpp
drm.CreatePhysiologyDataRequest("ParameterName", Unit);
```

## Sensitivity Analysis (sensitivity_analysis_runner.cpp)

**Purpose:** Quantify model uncertainty via parameter perturbation (ASME V&V 40 requirement)

**Method:** One-at-a-time (local) sensitivity analysis
- Perturbs each cardiovascular parameter by -20%, -10%, 0%, +10%, +20%
- Runs full 40% hemorrhage protocol for each perturbation
- Documents impact on MAP, HR, cardiac output trajectories

**Parameters analyzed:**
1. Systemic vascular resistance
2. Systemic vascular compliance
3. Baroreceptor heart rate feedback gain
4. Baroreceptor resistance feedback gain
5. Heart elastance (contractility)
6. Blood volume baseline

**Total simulations:** 6 parameters × 5 perturbations = 30 simulations

### Usage
```bash
cmake --build . --target SensitivityAnalysisRunner

# Run with default patient (StandardMale)
./SensitivityAnalysisRunner

# Or specify swine profile
./SensitivityAnalysisRunner --patient-state ./states/swine_validation/Group1_NoResus@0s.json
```

### Outputs

**Location:** `./test_results/studies/polytrauma_resuscitation/sensitivity_analysis/`

**Files generated (30 total):**
- CSV: `Sensitivity_<ParameterName>_<Perturbation>pct.csv`
- Log: `Sensitivity_<ParameterName>_<Perturbation>pct.log`
- Master: `SensitivityAnalysis.log`

**Example files:**
- `Sensitivity_SystemicVascularResistance_-20pct.csv`
- `Sensitivity_BaroreceptorHRGain_10pct.csv`
- `Sensitivity_BloodVolumeBaseline_0pct.csv` (baseline/control)

**CSV columns:** Same 16 parameters as validation driver

### MATLAB Analysis

Calculate sensitivity indices:
```matlab
% Load all perturbation results
baseline = readtable('Sensitivity_<Param>_0pct.csv');
pert_neg20 = readtable('Sensitivity_<Param>_-20pct.csv');
pert_pos20 = readtable('Sensitivity_<Param>_20pct.csv');

% Calculate normalized sensitivity
% S = (dY/Y) / (dP/P)
% where Y = output (MAP), P = parameter
dMAP = (pert_pos20.MeanArterialPressure - pert_neg20.MeanArterialPressure);
MAP_baseline = baseline.MeanArterialPressure;
dParam_pct = 40;  % -20% to +20%

sensitivity_index = (dMAP ./ MAP_baseline) / (dParam_pct / 100);

% Plot sensitivity over time
figure; plot(baseline.Time_s, sensitivity_index);
xlabel('Time (s)'); ylabel('Normalized Sensitivity');
title('MAP Sensitivity to Parameter X');
```

**Report in manuscript:**
- Which parameters most influence hemorrhage outcomes
- Temporal evolution of sensitivity (compensation vs decompensation)
- Confidence bounds on validation metrics accounting for parameter uncertainty

### Important Limitation

**Pulse API restriction:** Direct parameter modification is limited. The current implementation:
- ✅ **Blood volume baseline** - Fully supported via hemorrhage action
- ⚠️ **Other parameters** - Require Pulse configuration file modification

For complete sensitivity analysis, you may need to:
1. Modify Pulse engine configuration files directly, OR
2. Contact Kitware for parameter modification API, OR
3. Focus sensitivity analysis on blood volume (fully supported)

**Alternative approach:** If direct parameter access is unavailable, document this limitation and perform sensitivity via:
- Patient characteristic variation (weight, baseline MAP/HR)
- Hemorrhage protocol variation (rate, volume)

## Parameter Extraction (parameter_extraction_utility.cpp)

**Purpose:** Document all cardiovascular parameters for Methods section reproducibility

**Extracts:**
- Patient configuration (age, weight, height, baselines)
- Cardiovascular parameters (resistances, compliances, pressures)
- Respiratory parameters (volumes, rates, gas exchange)
- Blood chemistry (pH, gases, hemoglobin)
- Renal parameters (GFR, urine production)

**Output formats:**
- CSV - For import into spreadsheets/tables
- Markdown - Ready for direct inclusion in manuscript

### Usage
```bash
cmake --build . --target ParameterExtractionUtility

# Extract from StandardMale (default)
./ParameterExtractionUtility

# Extract from swine profile
./ParameterExtractionUtility --patient-state ./states/swine_validation/Group1_NoResus@0s.json

# Specify output locations
./ParameterExtractionUtility --output-csv MyParams.csv --output-md MyParams.md

# Generate only CSV
./ParameterExtractionUtility --csv-only --output-csv Params.csv
```

### Outputs

**Default files:**
- `ParameterExtraction.csv` - Comma-separated values
- `ParameterExtraction.md` - Markdown table format

**CSV structure:**
```
Category,Parameter,Value,Unit,Source
Patient,Name,StandardMale,-,Configuration
Patient,Sex,Male,-,Configuration
Patient,Age,44.00,years,Configuration
Patient,Weight,77.11,kg,Configuration
Cardiovascular,Heart Rate,72.00,bpm,Computed
Cardiovascular,Mean Arterial Pressure,87.00,mmHg,Computed
...
```

**Markdown structure:**
```markdown
# Pulse Physiology Engine Parameters

| Category | Parameter | Value | Unit | Source |
|----------|-----------|-------|------|--------|
| Patient | Name | StandardMale | - | Configuration |
| Patient | Sex | Male | - | Configuration |
| Cardiovascular | Heart Rate | 72.00 | bpm | Computed |
...
```

### Use in Manuscript

**Methods section table:**
```
Table 2. Pulse Engine Cardiovascular Parameters

Parameter                        | Value  | Unit      | Source
--------------------------------|--------|-----------|----------
Baseline Heart Rate             | 72     | bpm       | Patient config
Baseline MAP                    | 87     | mmHg      | Patient config  
Systemic Vascular Resistance    | 1.20   | mmHg·s/mL | Computed
Blood Volume                    | 5200   | mL        | Computed
...
```

**What to document:**
1. All patient configuration parameters (age, weight, baseline vitals)
2. Key computed cardiovascular parameters at baseline
3. Note which are "Configuration" (user-set) vs "Computed" (engine-derived)
4. Include units explicitly to avoid ambiguity

### Parameter Categories Documented

**Patient (8-12 parameters):**
- Demographics: name, sex, age, weight, height
- Body composition: body fat fraction
- Baselines: HR, MAP, SBP, DBP, respiration rate

**Cardiovascular (15-20 parameters):**
- Hemodynamics: HR, stroke volume, cardiac output, cardiac index
- Pressures: MAP, SBP, DBP, pulse pressure, CVP, pulmonary pressures
- Volumes: blood volume
- Resistances: systemic vascular resistance, pulmonary vascular resistance
- Function: heart rhythm, ejection fraction

**Respiratory (5-10 parameters):**
- Ventilation: respiration rate, tidal volume, total lung volume
- Gas exchange: oxygen saturation, end-tidal CO2

**Blood Chemistry (5-10 parameters):**
- Gases: arterial PO2, arterial PCO2
- Acid-base: blood pH, venous pH
- Hematology: hemoglobin content, oxygen saturation

**Renal (2-5 parameters):**
- Function: urine production rate, glomerular filtration rate

**Total:** ~40-60 parameters documented

## Expected Validation Results

**From manuscript baseline characteristics:**
- Group 1: Weight 43.4 kg, MAP 87.6 mmHg, HR 101 bpm
- Group 2: Weight 39.8 kg, MAP 73.0 mmHg, HR 84 bpm  
- Group 3: Weight 42.5 kg, MAP 91.0 mmHg, HR 90 bpm

**Expected hemorrhage response (from manuscript):**
- Baseline MAP: ~87 mmHg → Post-hemorrhage: ~40 mmHg
- Baseline HR: ~92 bpm → Post-hemorrhage: ~135 bpm
- Progressive decompensation without resuscitation
- Variable survival (some animals survived to 2-hour endpoint)

**Validation goals:**
- Demonstrate model captures decompensation dynamics
- Quantify agreement between simulation and experimental data
- Assess if model predicts death/survival correctly

## Technical Notes

- **Pulse Engine Version:** Uses standard Pulse C++ API
- **Thread Controller:** `PulseEngineThreadController` for parallel execution (though only 1 scenario currently)
- **Data Tracking:** `SEEngineTracker` with 30-second resolution
- **Event Monitoring:** `SEEventManager` for fatal events (CardiovascularCollapse, IrreversibleState)
- **State Serialization:** JSON format for patient states
- **File I/O:** Uses Pulse's `FileUtils` for cross-platform compatibility

## Troubleshooting

**Common issues:**

1. **State files not found**
   - Run `SwineProfileGenerator` first
   - Check `./states/swine_validation/` directory exists

2. **Immediate death**
   - Verify baseline parameters in log file
   - Check if hemorrhage rate is physiologically reasonable
   - Review patient stabilization in state file generation

3. **Wrong hemorrhage amount**
   - Confirm scenario parameters: 0.20 + 0.20 = 40%
   - Check log for "Initial blood volume" and compare with "Total Loss"

4. **Missing output data**
   - Verify output directory permissions
   - Check CSV file has all 16 columns
   - Review log file for errors during data tracking

## Next Steps for Validation

1. ✅ Generate swine profiles → `SwineProfileGenerator`
2. ✅ Extract parameters → `ParameterExtractionUtility` (for Methods section)
3. ✅ Run baseline validation → `HemorrhageValidationDriver` for each group
4. ✅ Run sensitivity analysis → `SensitivityAnalysisRunner`
5. ⏳ Load CSV data → MATLAB/Python analysis
6. ⏳ Calculate validation metrics → RMSE, CCC, Bland-Altman
7. ⏳ Analyze sensitivity → Calculate sensitivity indices from perturbation outputs
8. ⏳ Compare trajectories → Simulation vs experimental
9. ⏳ Manuscript integration → Validation results section

## Manuscript Context

**Study:** High-frequency arterial pressure spectral analysis during hemorrhagic shock
**Key findings from manuscript:**
- Band 3 power (30-80 Hz) increased 20-fold during shock
- Strong correlation with contractility (max dP/dt: r=0.851, p<0.001)
- RBC resuscitation produced superior recovery vs crystalloid
- Time-frequency analysis localized high-frequency content to systolic upstroke

**Current validation scope:**
- Hemorrhage model validation (decompensation dynamics)
- NOT spectral analysis (requires high-frequency ABP data)
- Focus on MAP, HR, blood volume trajectories
- Assess if model captures physiological compensation and collapse
