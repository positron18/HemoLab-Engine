# Hemorrhage Validation Study - Context Document

## Project Overview
Validation of Pulse Physiology Engine hemorrhagic shock simulation against experimental swine data from manuscript: "High-Frequency Arterial Pressure Power Dynamics During Hemorrhagic Shock: Coupling with Contractility and Resuscitation Response"

**Experimental reference:**
- X female Yorkshire swine
- Controlled hemorrhagic shock: 40% blood volume loss (20% over 10 min + 20% over 30 min)
- Current validation focus: Hemorrhage model WITHOUT resuscitation

**Simulation approach:**
- Patient profile: Soldier (Pulse built-in profile)
- Systematic characterization of model operational envelope
- Direct comparison with experimental protocol

## Code Structure

### Directory
`C:\A_ResearchLocal_Git\kitware-pulse-engine\src\cpp\study\polytrauma_resuscitation\`

### Active Files
| File | Description |
|------|-------------|
| `comprehensive_study_runner.cpp` | Primary study driver: monophasic matrix, biphasic series, validation |
| `parameter_extraction_utility.cpp` | Documents engine parameters for Methods section |
| `CMakeLists.txt` | Build configuration (2 executables) |
| `CONTEXT.md` | This documentation file |

### Obsolete Files (Not Compiled)
| File | Status |
|------|--------|
| `obsolete_main.cpp` | Legacy single-scenario runner |
| `obsolete_extended_study_runner.cpp` | Legacy severity/rate studies |
| `generate_swine_profiles.cpp` | Swine profile generator (no longer used) |
| `sensitivity_analysis_runner.cpp` | Parameter perturbation runner (no longer used) |

### Build Targets
1. **ComprehensiveStudyRunner** - All hemorrhage scenarios (136 total)
2. **ParameterExtractionUtility** - Documents engine parameters for manuscript

## Comprehensive Study Design (comprehensive_study_runner.cpp)

### Study Overview
Three-part narrative structure for manuscript:

1. **Study 1: Monophasic Matrix** (70 scenarios) - Operational envelope characterization
2. **Study 2: Biphasic Matrix** (65 scenarios) - 2D rapid × slow pattern effects
3. **Study 3: Validation Case** (1 scenario) - Direct experimental comparison

**Total: 136 scenarios**

### Study 1: Monophasic Severity × Rate Matrix

**Design:** 10 severities × 7 rates = 70 scenarios

| Severities | Rates (%/min) |
|------------|---------------|
| 15%, 20%, 25%, 30%, 35%, 40%, 45%, 50%, 55%, 60% | 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0 |

**Naming convention:** `M<severity>_<rate>` (e.g., `M40_2p0` = 40% at 2.0%/min)

**Purpose:** Complete operational envelope characterization with high resolution in the 40-60% decompensation threshold zone.

### Study 2: Biphasic Rapid/Slow Phase Matrix

**Design:** 2D grid of rapid (0-40%) × slow (0-40%) in 5% increments, constrained to total blood loss 15-60% (matching monophasic range)
- Rapid phase rate: 2%/min
- Slow phase rate: 0.67%/min
- **65 total scenarios** forming a diagonal band in the rapid × slow grid

| Total Loss | # Scenarios | Rapid Range | Slow Range |
|------------|-------------|-------------|------------|
| 15% | 4 | 0-15% | 0-15% |
| 20% | 5 | 0-20% | 0-20% |
| 25% | 6 | 0-25% | 0-25% |
| 30% | 7 | 0-30% | 0-30% |
| 35% | 8 | 0-35% | 0-35% |
| 40% | 9 | 0-40% | 0-40% |
| 45% | 8 | 5-40% | 5-40% |
| 50% | 7 | 10-40% | 10-40% |
| 55% | 6 | 15-40% | 15-40% |
| 60% | 5 | 20-40% | 20-40% |

**Naming convention:** `BP_<rapid>r_<slow>s` (e.g., `BP_20r_20s` = 20% rapid + 20% slow = 40% total)

**Key scenarios:**
- `BP_20r_20s`: 40% total (20% rapid + 20% slow) - **Validation match**
- `BP_0r_40s`: 40% total - Pure slow
- `BP_40r_0s`: 40% total - Pure rapid

**Purpose:** "How do combinations of rapid and slow hemorrhage phases affect survival time and physiological decompensation patterns across the clinically relevant 15-60% blood loss range?"

### Study 3: Validation Case

**Protocol:** 20% over 10 min (rapid) + 20% over 30 min (slow)
- Matches experimental swine protocol exactly
- Direct comparison with 14-subject experimental dataset

### Configuration

```cpp
// Study enable flags (in comprehensive_study_runner.cpp)
constexpr bool ENABLE_MONOPHASIC_STUDY  = true;   // 70 scenarios
constexpr bool ENABLE_BIPHASIC_STUDY    = true;   // 9 scenarios
constexpr bool ENABLE_VALIDATION_STUDY  = true;   // 1 scenario

// Patient profile
constexpr const char* PATIENT_STATE_FILE = "states/Soldier@0s.json";

// Timing
constexpr double SIMULATION_STEP_S = 5.0;                    // 5-second advance
constexpr double POST_HEMORRHAGE_OBSERVATION_S = 2400.0;     // 40 minutes
```

### Death Criteria (Post-Hoc in MATLAB)

**Approach:** Death determination is performed POST-HOC in MATLAB analysis, not during C++ simulation. This allows:
1. Flexibility to experiment with different criteria without re-running simulations
2. Preservation of full trajectory data for comprehensive analysis  
3. Clean separation: C++ generates trajectories, MATLAB applies clinical criteria

The C++ simulation only terminates on **engine stability issues** (IrreversibleState, CardiovascularCollapse - numerical failures).

**Death Criteria (applied in MATLAB `load_simulation_data.m` → `determine_outcome()`):**

| Tier | Criterion | Threshold | Duration/Condition |
|------|-----------|-----------|--------------------|
| 0 | Absolute minimum incompatible with life | MAP < 25 mmHg | Instant |
| 1 | Severe acute hypotension | MAP < 30 mmHg | > 2 min sustained |
| 2 | Prolonged moderate hypotension | MAP < 45 mmHg | > 15 min sustained |
| 3 | Terminal bradycardia | HR < 30 bpm | > 1 min sustained |
| 4 | Cumulative hypotension burden | ∫(60-MAP)dt > 200 mmHg·min | Cumulative (no reset) |
| 5 | Blood volume floor | BV < 48% of baseline | Instant |

**Tier 4 (Cumulative Hypotension Burden):** Time-integrated perfusion deficit. Unlike Tiers 1-3, this accumulates over time and does NOT reset when MAP recovers. Captures scenarios where MAP hovers just above instantaneous thresholds but cumulative inadequate perfusion leads to organ failure. Clinical basis: Similar to TWA-MAP (time-weighted average MAP) used in ICU settings.

**Tier 5 (Blood Volume Floor):** At severe blood loss (>52%), survival is physiologically impossible regardless of hemodynamic compensation. Clinical basis: Class IV hemorrhage (>40% loss) has very high mortality without intervention; >50% loss is essentially incompatible with life.

**Rationale for Tiers 4-5:** Early simulations revealed paradoxical survival at high hemorrhage rates. Fast bleeds (3-4%/min) completed before duration-based criteria triggered, then the model's compensation maintained MAP at 50-60 mmHg indefinitely. Tiers 4-5 address this by capturing cumulative perfusion deficit and imposing an absolute blood volume floor.

**Engine Stability Events (C++ simulation termination):** CardiovascularCollapse, IrreversibleState - these indicate numerical instability, not physiological death criteria.

### Output Structure

```
./test_results/studies/polytrauma_resuscitation/
├── ComprehensiveStudy.log          # Master log
├── monophasic_matrix/              # Study 1 (70 scenarios)
│   ├── Study_M15_0p5.csv
│   ├── Study_M15_0p5.log
│   └── ...
├── biphasic_variations/            # Study 2 (9 scenarios)
│   ├── Study_BP1_0r_40s.csv
│   ├── Study_BP1_0r_40s.log
│   └── ...
└── validation/                     # Study 3 (1 scenario)
    ├── Study_Validation_40pct_Biphasic.csv
    └── Study_Validation_40pct_Biphasic.log
```

**Skip-if-exists behavior:** The runner checks for existing CSV files before running each scenario. Delete the CSV file to re-run a specific scenario.

### CSV Data Columns (35 parameters)

**Cardiovascular - Core Hemodynamics (7):**
- HeartRate (beats/min)
- BloodVolume (mL)
- CardiacOutput (L/min)
- MeanArterialPressure (mmHg)
- SystolicArterialPressure (mmHg)
- DiastolicArterialPressure (mmHg)
- CentralVenousPressure (mmHg)

**Cardiac Function & Preload (4):**
- HeartStrokeVolume (mL)
- HeartEjectionFraction (fraction, 0-1)
- DiastolicLeftHeartPressure (mmHg) - LVEDP
- DiastolicRightHeartPressure (mmHg) - RVEDP

**Pulmonary Hemodynamics (3):**
- PulmonaryMeanArterialPressure (mmHg)
- PulmonarySystolicArterialPressure (mmHg)
- PulmonaryDiastolicArterialPressure (mmHg)

**Vascular Resistance & Perfusion (3):**
- SystemicVascularResistance (mmHg·s/mL)
- PulmonaryVascularResistance (mmHg·s/mL)
- PeripheralPerfusionIndex (fraction, 0-1)

**Hemorrhage (2):**
- TotalHemorrhageRate (mL/s)
- TotalHemorrhagedVolume (mL)

**Oxygen/Perfusion (4):**
- OxygenSaturation (fraction, 0-1)
- ArterialOxygenPressure (mmHg)
- ArterialCarbonDioxidePressure (mmHg)
- RespirationRate (breaths/min)

**Blood Chemistry (3):**
- HemoglobinContent (g)
- BloodPH (unitless)
- BaseExcess (mEq/L)

**Electrolytes & Metabolites - Aorta Compartment (7):**
- Potassium (mmol/L)
- Sodium (mmol/L)
- Calcium (mmol/L)
- Chloride (mmol/L)
- Glucose (mmol/L)
- Lactate (mmol/L)
- Bicarbonate (mmol/L)

## Parameter Extraction Utility (parameter_extraction_utility.cpp)

**Purpose:** Document all cardiovascular parameters for Methods section reproducibility.

**Extracts:**
- Patient configuration (age, weight, height, baselines)
- Cardiovascular parameters (pressures, volumes, cardiac output)
- Respiratory parameters (volumes, rates)
- Blood chemistry (pH, gases, hemoglobin)
- Renal parameters (GFR, urine production)

**Output formats:**
- CSV - For import into spreadsheets/tables
- Markdown - Ready for direct inclusion in manuscript

### Usage
```bash
cmake --build . --target ParameterExtractionUtility

# Extract from default patient (Soldier)
./ParameterExtractionUtility

# Extract from different profile
./ParameterExtractionUtility --patient-state states/StandardMale@0s.json

# Specify output locations
./ParameterExtractionUtility --output-csv MyParams.csv --output-md MyParams.md
```

## Usage

### Build
```bash
cmake --build . --target ComprehensiveStudyRunner
cmake --build . --target ParameterExtractionUtility
```

### Run Comprehensive Study
```bash
./ComprehensiveStudyRunner
```

The runner will:
1. Load Soldier patient profile
2. Run all enabled studies (monophasic, biphasic, validation)
3. Skip scenarios with existing results (delete CSV to re-run)
4. Output CSV and log files to study-specific subdirectories

## Experimental Timepoint Mapping

| Experimental Timepoint | Simulation Time (min) | Notes |
|------------------------|----------------------|-------|
| Baseline (BL) | 0 | Initial patient state |
| HS Fast End (HS-F) | 10 | After first 20% hemorrhage |
| HS Slow End (HS-S) | 40 | After second 20% hemorrhage |
| Observation | 40-80 | Post-hemorrhage monitoring (40 min) |
| Death/Survival | Variable | Depends on death criteria |

## Technical Notes

- **Pulse Engine Version:** Standard Pulse C++ API
- **Thread Controller:** `PulseEngineThreadController` for parallel execution
- **Data Tracking:** `SEEngineTracker` at engine timestep resolution (~0.02s); downsample in MATLAB if needed
- **Event Monitoring:** `SEEventManager` for fatal events
- **State Serialization:** JSON format for patient states
- **Working Directory:** VS_DEBUGGER_WORKING_DIRECTORY set to `${CMAKE_INSTALL_PREFIX}/bin`

## Troubleshooting

**Common issues:**

1. **Patient state not found**
   - Verify working directory is set to install/bin folder
   - Check that states/Soldier@0s.json exists

2. **Immediate death at extreme scenarios**
   - Expected for high-severity/high-rate combinations
   - Check log file for death reason (tiered criteria)

3. **Missing output data**
   - Verify output directory permissions
   - Check ComprehensiveStudy.log for errors

4. **Engine initialization failure**
   - Check that Pulse data files exist (substances.json, config/, etc.)
   - Verify working directory contains required Pulse resources

## Manuscript Context

**Study focus:**
- Hemorrhage model validation (decompensation dynamics)
- Operational envelope characterization
- Pattern-dependent response analysis

**Validation goals:**
- Demonstrate model captures compensation/decompensation dynamics
- Quantify agreement between simulation and experimental data
- Characterize model limitations at physiological boundaries

**Key findings from simulation:**
- Model shows stronger cardiovascular compensation than experimental animals
- Better suited for compensated shock states than acute decompensation
- Rate-dependent compensation effects required expanded death criteria (Tiers 4-5) to capture physiologically implausible survival at high hemorrhage rates
