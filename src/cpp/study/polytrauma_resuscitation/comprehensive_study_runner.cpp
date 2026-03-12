/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

//==================================================================================================
// COMPREHENSIVE HEMORRHAGE STUDY RUNNER
// Purpose: Systematic exploration of hemorrhage patterns for validation manuscript
//
// Study 1: Monophasic Severity × Rate Matrix (70 scenarios)
//          - 10 severities (15%, 20%, 25%, 30%, 35%, 40%, 45%, 50%, 55%, 60%)
//          - 7 rates (0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0 %/min)
//          - Full factorial design for complete operational envelope characterization
//          - High resolution in 40-60% range to capture decompensation threshold
//
// Study 2: Biphasic Protocol Variations (9 scenarios)
//          - Fixed 40% total loss, varying rapid/slow distribution (5% increments)
//          - Rapid phase: 0% to 40% at 2%/min
//          - Slow phase: 40% to 0% at 0.67%/min
//          - Full dose-response characterization of pattern effects
//
// Study 3: Validation Case (1 scenario)
//          - 20%/10min + 20%/30min (matches experimental swine protocol)
//          - Direct comparison with experimental data
//
// Total: 80 scenarios (70 + 9 + 1)
// Patient: Soldier profile (states/Soldier@0s.json)
// Sampling: Engine timestep resolution (~0.02s); downsample in MATLAB if needed
// Post-hemorrhage observation: 40 minutes
//
// Death Criteria:
//   Physiological death determination is performed POST-HOC in MATLAB analysis.
//   This allows flexibility to adjust criteria without re-running simulations.
//   Simulation only terminates on engine stability issues (numerical failures).
//   See MATLAB config_publication.m and load_simulation_data.m for death criteria.
//==================================================================================================

#include "engine/PulseEngineThreadController.h"

#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEDataRequestTracker.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/system/physiology/SERespiratorySystem.h"
#include "cdm/system/physiology/SEBloodChemistrySystem.h"
#include "cdm/patient/actions/SEHemorrhage.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarPressureTimePerVolume.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarAmountPerVolume.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/utils/FileUtils.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <sstream>
#include <iomanip>
#include <filesystem>

//==================================================================================================
// PATH RESOLUTION
//==================================================================================================
std::string ResolvePulseDataPath(const std::string& relativePath) {
    namespace fs = std::filesystem;
    
    // Strategy 1: Try current working directory
    fs::path path1 = fs::current_path() / fs::path(relativePath);
    if (fs::exists(path1)) {
        return path1.string();
    }
    
    // Strategy 2: Try relative to executable location
    #ifdef _WIN32
        char exePath[MAX_PATH];
        GetModuleFileNameA(NULL, exePath, MAX_PATH);
        fs::path exeDir = fs::path(exePath).parent_path();
        fs::path path2 = exeDir / fs::path(relativePath);
        if (fs::exists(path2)) {
            return path2.string();
        }
    #endif
    
    // Strategy 3: Try known install location
    fs::path installBase("C:/A_ResearchLocal_Git/kitware-pulse-engine-build/install/bin");
    fs::path path3 = installBase / fs::path(relativePath);
    if (fs::exists(path3)) {
        return path3.string();
    }
    
    return relativePath;
}

//==================================================================================================
// CONFIGURATION
//==================================================================================================
namespace ComprehensiveStudyConfig {

    //----------------------------------------------------------------------------------------------
    // STUDY ENABLE FLAGS - Set to true/false to run specific studies
    //----------------------------------------------------------------------------------------------
    constexpr bool ENABLE_MONOPHASIC_STUDY  = true;   // Study 1: 70 scenarios (severity × rate)
    constexpr bool ENABLE_BIPHASIC_STUDY    = true;   // Study 2: 9 scenarios (pattern variations)
    constexpr bool ENABLE_VALIDATION_STUDY  = true;   // Study 3: 1 scenario (experimental match)

    //----------------------------------------------------------------------------------------------
    // PATHS AND TIMING
    //----------------------------------------------------------------------------------------------
    constexpr const char* PATIENT_STATE_FILE = "states/Soldier@0s.json";
    
    // Output base directory
    constexpr const char* OUTPUT_BASE_DIR = "./test_results/studies/polytrauma_resuscitation";
    
    // Study-specific subdirectories
    constexpr const char* MONOPHASIC_SUBDIR  = "monophasic_matrix";
    constexpr const char* BIPHASIC_SUBDIR    = "biphasic_variations";
    constexpr const char* VALIDATION_SUBDIR  = "validation";
    
    // Simulation parameters
    constexpr double SIMULATION_STEP_S = 5.0;                    // 5-second advance per outer loop iteration
    constexpr double POST_HEMORRHAGE_OBSERVATION_S = 2400.0;     // 40 minutes post-hemorrhage

    //----------------------------------------------------------------------------------------------
    // DEATH CRITERIA APPROACH
    //----------------------------------------------------------------------------------------------
    // Death determination is performed POST-HOC in MATLAB analysis, not during simulation.
    // This allows:
    //   1. Flexibility to experiment with different criteria without re-running simulations
    //   2. Preservation of full trajectory data for comprehensive analysis
    //   3. Clean separation: C++ generates trajectories, MATLAB applies clinical criteria
    //
    // The simulation only terminates on ENGINE STABILITY issues (numerical failures).
    // Physiological death criteria (MAP thresholds, HR thresholds, blood volume, etc.)
    // are applied in MATLAB using load_simulation_data.m -> determine_outcome()
    //
    // See MATLAB config_publication.m for death criteria definitions:
    //   Tier 0: MAP < 25 mmHg (instant)
    //   Tier 1: MAP < 30 mmHg for > 2 min
    //   Tier 2: MAP < 45 mmHg for > 15 min  
    //   Tier 3: HR < 30 bpm for > 1 min
    //   Tier 4: Cumulative MAP deficit > 200 mmHg·min
    //   Tier 5: Blood volume < 48% of baseline
    //----------------------------------------------------------------------------------------------
    
    // Engine event checks (numerical stability only - not physiological death)
    constexpr bool CHECK_CARDIOVASCULAR_COLLAPSE = true;
    constexpr bool CHECK_IRREVERSIBLE_STATE = true;

    //----------------------------------------------------------------------------------------------
    // HEMORRHAGE SCENARIO DEFINITION
    //----------------------------------------------------------------------------------------------
    struct HemorrhageScenario {
        double phase1_pct;      // First phase blood loss (fraction, e.g., 0.20 = 20%)
        double phase1_min;      // First phase duration (minutes)
        double phase2_pct;      // Second phase blood loss (fraction) - 0 if monophasic
        double phase2_min;      // Second phase duration (minutes) - 0 if monophasic
        bool monophasic;        // If true, single constant rate (phase1 only)
        std::string label;
        std::string description;
    };

    //----------------------------------------------------------------------------------------------
    // STUDY 1: MONOPHASIC SEVERITY × RATE MATRIX (70 scenarios)
    // 
    // Design: 10 severities × 7 rates = 70 scenarios
    //   Severities: 15%, 20%, 25%, 30%, 35%, 40%, 45%, 50%, 55%, 60%
    //   Rates: 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0 %/min
    //
    // Duration calculated as: severity_pct / rate_pct_per_min
    //
    // Purpose: Complete operational envelope characterization with high resolution
    //          in the 40-60% decompensation threshold zone
    //
    // Naming: M<severity>_<rate> where severity is in % and rate uses 'p' for decimal
    //         e.g., M15_0p5 = 15% at 0.5%/min, M45_1p5 = 45% at 1.5%/min
    //----------------------------------------------------------------------------------------------
    const std::vector<HemorrhageScenario> MONOPHASIC_SCENARIOS = {
        // ==================== 15% SEVERITY (Class I-II boundary) ====================
        {0.15,  30.0,    0.0, 0.0, true, "M15_0p5",  "15% at 0.5%/min (30.0 min)"},
        {0.15,  20.0,    0.0, 0.0, true, "M15_0p75", "15% at 0.75%/min (20.0 min)"},
        {0.15,  15.0,    0.0, 0.0, true, "M15_1p0",  "15% at 1.0%/min (15.0 min)"},
        {0.15,  10.0,    0.0, 0.0, true, "M15_1p5",  "15% at 1.5%/min (10.0 min)"},
        {0.15,   7.5,    0.0, 0.0, true, "M15_2p0",  "15% at 2.0%/min (7.5 min)"},
        {0.15,   5.0,    0.0, 0.0, true, "M15_3p0",  "15% at 3.0%/min (5.0 min)"},
        {0.15,   3.75,   0.0, 0.0, true, "M15_4p0",  "15% at 4.0%/min (3.75 min)"},
        
        // ==================== 20% SEVERITY (Class II) ====================
        {0.20,  40.0,    0.0, 0.0, true, "M20_0p5",  "20% at 0.5%/min (40.0 min)"},
        {0.20,  26.67,   0.0, 0.0, true, "M20_0p75", "20% at 0.75%/min (26.7 min)"},
        {0.20,  20.0,    0.0, 0.0, true, "M20_1p0",  "20% at 1.0%/min (20.0 min)"},
        {0.20,  13.33,   0.0, 0.0, true, "M20_1p5",  "20% at 1.5%/min (13.3 min)"},
        {0.20,  10.0,    0.0, 0.0, true, "M20_2p0",  "20% at 2.0%/min (10.0 min)"},
        {0.20,   6.67,   0.0, 0.0, true, "M20_3p0",  "20% at 3.0%/min (6.7 min)"},
        {0.20,   5.0,    0.0, 0.0, true, "M20_4p0",  "20% at 4.0%/min (5.0 min)"},
        
        // ==================== 25% SEVERITY (Class II) ====================
        {0.25,  50.0,    0.0, 0.0, true, "M25_0p5",  "25% at 0.5%/min (50.0 min)"},
        {0.25,  33.33,   0.0, 0.0, true, "M25_0p75", "25% at 0.75%/min (33.3 min)"},
        {0.25,  25.0,    0.0, 0.0, true, "M25_1p0",  "25% at 1.0%/min (25.0 min)"},
        {0.25,  16.67,   0.0, 0.0, true, "M25_1p5",  "25% at 1.5%/min (16.7 min)"},
        {0.25,  12.5,    0.0, 0.0, true, "M25_2p0",  "25% at 2.0%/min (12.5 min)"},
        {0.25,   8.33,   0.0, 0.0, true, "M25_3p0",  "25% at 3.0%/min (8.3 min)"},
        {0.25,   6.25,   0.0, 0.0, true, "M25_4p0",  "25% at 4.0%/min (6.25 min)"},
        
        // ==================== 30% SEVERITY (Class II-III boundary) ====================
        {0.30,  60.0,    0.0, 0.0, true, "M30_0p5",  "30% at 0.5%/min (60.0 min)"},
        {0.30,  40.0,    0.0, 0.0, true, "M30_0p75", "30% at 0.75%/min (40.0 min)"},
        {0.30,  30.0,    0.0, 0.0, true, "M30_1p0",  "30% at 1.0%/min (30.0 min)"},
        {0.30,  20.0,    0.0, 0.0, true, "M30_1p5",  "30% at 1.5%/min (20.0 min)"},
        {0.30,  15.0,    0.0, 0.0, true, "M30_2p0",  "30% at 2.0%/min (15.0 min)"},
        {0.30,  10.0,    0.0, 0.0, true, "M30_3p0",  "30% at 3.0%/min (10.0 min)"},
        {0.30,   7.5,    0.0, 0.0, true, "M30_4p0",  "30% at 4.0%/min (7.5 min)"},
        
        // ==================== 35% SEVERITY (Class III - compensated shock) ====================
        {0.35,  70.0,    0.0, 0.0, true, "M35_0p5",  "35% at 0.5%/min (70.0 min)"},
        {0.35,  46.67,   0.0, 0.0, true, "M35_0p75", "35% at 0.75%/min (46.7 min)"},
        {0.35,  35.0,    0.0, 0.0, true, "M35_1p0",  "35% at 1.0%/min (35.0 min)"},
        {0.35,  23.33,   0.0, 0.0, true, "M35_1p5",  "35% at 1.5%/min (23.3 min)"},
        {0.35,  17.5,    0.0, 0.0, true, "M35_2p0",  "35% at 2.0%/min (17.5 min)"},
        {0.35,  11.67,   0.0, 0.0, true, "M35_3p0",  "35% at 3.0%/min (11.7 min)"},
        {0.35,   8.75,   0.0, 0.0, true, "M35_4p0",  "35% at 4.0%/min (8.75 min)"},
        
        // ==================== 40% SEVERITY (Class III-IV boundary) ====================
        {0.40,  80.0,    0.0, 0.0, true, "M40_0p5",  "40% at 0.5%/min (80.0 min)"},
        {0.40,  53.33,   0.0, 0.0, true, "M40_0p75", "40% at 0.75%/min (53.3 min)"},
        {0.40,  40.0,    0.0, 0.0, true, "M40_1p0",  "40% at 1.0%/min (40.0 min)"},
        {0.40,  26.67,   0.0, 0.0, true, "M40_1p5",  "40% at 1.5%/min (26.7 min)"},
        {0.40,  20.0,    0.0, 0.0, true, "M40_2p0",  "40% at 2.0%/min (20.0 min)"},
        {0.40,  13.33,   0.0, 0.0, true, "M40_3p0",  "40% at 3.0%/min (13.3 min)"},
        {0.40,  10.0,    0.0, 0.0, true, "M40_4p0",  "40% at 4.0%/min (10.0 min)"},
        
        // ==================== 45% SEVERITY (Class IV - decompensation zone) ====================
        {0.45,  90.0,    0.0, 0.0, true, "M45_0p5",  "45% at 0.5%/min (90.0 min)"},
        {0.45,  60.0,    0.0, 0.0, true, "M45_0p75", "45% at 0.75%/min (60.0 min)"},
        {0.45,  45.0,    0.0, 0.0, true, "M45_1p0",  "45% at 1.0%/min (45.0 min)"},
        {0.45,  30.0,    0.0, 0.0, true, "M45_1p5",  "45% at 1.5%/min (30.0 min)"},
        {0.45,  22.5,    0.0, 0.0, true, "M45_2p0",  "45% at 2.0%/min (22.5 min)"},
        {0.45,  15.0,    0.0, 0.0, true, "M45_3p0",  "45% at 3.0%/min (15.0 min)"},
        {0.45,  11.25,   0.0, 0.0, true, "M45_4p0",  "45% at 4.0%/min (11.25 min)"},
        
        // ==================== 50% SEVERITY (Class IV - critical zone) ====================
        {0.50, 100.0,    0.0, 0.0, true, "M50_0p5",  "50% at 0.5%/min (100.0 min)"},
        {0.50,  66.67,   0.0, 0.0, true, "M50_0p75", "50% at 0.75%/min (66.7 min)"},
        {0.50,  50.0,    0.0, 0.0, true, "M50_1p0",  "50% at 1.0%/min (50.0 min)"},
        {0.50,  33.33,   0.0, 0.0, true, "M50_1p5",  "50% at 1.5%/min (33.3 min)"},
        {0.50,  25.0,    0.0, 0.0, true, "M50_2p0",  "50% at 2.0%/min (25.0 min)"},
        {0.50,  16.67,   0.0, 0.0, true, "M50_3p0",  "50% at 3.0%/min (16.7 min)"},
        {0.50,  12.5,    0.0, 0.0, true, "M50_4p0",  "50% at 4.0%/min (12.5 min)"},
        
        // ==================== 55% SEVERITY (Class IV - severe zone) ====================
        {0.55, 110.0,    0.0, 0.0, true, "M55_0p5",  "55% at 0.5%/min (110.0 min)"},
        {0.55,  73.33,   0.0, 0.0, true, "M55_0p75", "55% at 0.75%/min (73.3 min)"},
        {0.55,  55.0,    0.0, 0.0, true, "M55_1p0",  "55% at 1.0%/min (55.0 min)"},
        {0.55,  36.67,   0.0, 0.0, true, "M55_1p5",  "55% at 1.5%/min (36.7 min)"},
        {0.55,  27.5,    0.0, 0.0, true, "M55_2p0",  "55% at 2.0%/min (27.5 min)"},
        {0.55,  18.33,   0.0, 0.0, true, "M55_3p0",  "55% at 3.0%/min (18.3 min)"},
        {0.55,  13.75,   0.0, 0.0, true, "M55_4p0",  "55% at 4.0%/min (13.75 min)"},
        
        // ==================== 60% SEVERITY (Class IV - lethal zone) ====================
        {0.60, 120.0,    0.0, 0.0, true, "M60_0p5",  "60% at 0.5%/min (120.0 min)"},
        {0.60,  80.0,    0.0, 0.0, true, "M60_0p75", "60% at 0.75%/min (80.0 min)"},
        {0.60,  60.0,    0.0, 0.0, true, "M60_1p0",  "60% at 1.0%/min (60.0 min)"},
        {0.60,  40.0,    0.0, 0.0, true, "M60_1p5",  "60% at 1.5%/min (40.0 min)"},
        {0.60,  30.0,    0.0, 0.0, true, "M60_2p0",  "60% at 2.0%/min (30.0 min)"},
        {0.60,  20.0,    0.0, 0.0, true, "M60_3p0",  "60% at 3.0%/min (20.0 min)"},
        {0.60,  15.0,    0.0, 0.0, true, "M60_4p0",  "60% at 4.0%/min (15.0 min)"},
    };

    //----------------------------------------------------------------------------------------------
    // STUDY 2: BIPHASIC RAPID/SLOW PHASE MATRIX (65 scenarios)
    //
    // Design: 2D grid of rapid (0-40%) × slow (0-40%) phases in 5% increments
    //         Constrained to total blood loss 15-60% (matching monophasic range)
    //
    // Rapid phase rate: 2%/min (acute trauma rate)
    // Slow phase rate: 0.67%/min (continued bleeding rate, = 2/3 %/min)
    //
    // Duration calculations:
    //   - Rapid duration = rapid_pct * 100 / 2.0 minutes
    //   - Slow duration = slow_pct * 100 / 0.67 = slow_pct * 150 minutes
    //
    // Grid structure (rapid + slow must be 15-60%):
    //   - Lower-left region: excluded (total < 15%, mild hemorrhage)
    //   - Diagonal band: included (total 15-60%)
    //   - Upper-right region: excluded (total > 60%, beyond study range)
    //
    // Naming convention: BP_<rapid>r_<slow>s (e.g., BP_20r_20s = 20% rapid + 20% slow)
    //----------------------------------------------------------------------------------------------
    const std::vector<HemorrhageScenario> BIPHASIC_SCENARIOS = {
        //==================================================================================
        // TOTAL 15% (4 scenarios)
        //==================================================================================
        {0.00,  0.0,  0.15, 22.5,  false, "BP_0r_15s",  "15% total (0% rapid + 15% slow)"},
        {0.05,  2.5,  0.10, 15.0,  false, "BP_5r_10s",  "15% total (5% rapid + 10% slow)"},
        {0.10,  5.0,  0.05,  7.5,  false, "BP_10r_5s",  "15% total (10% rapid + 5% slow)"},
        {0.15,  7.5,  0.00,  0.0,  false, "BP_15r_0s",  "15% total (15% rapid + 0% slow)"},

        //==================================================================================
        // TOTAL 20% (5 scenarios)
        //==================================================================================
        {0.00,  0.0,  0.20, 30.0,  false, "BP_0r_20s",  "20% total (0% rapid + 20% slow)"},
        {0.05,  2.5,  0.15, 22.5,  false, "BP_5r_15s",  "20% total (5% rapid + 15% slow)"},
        {0.10,  5.0,  0.10, 15.0,  false, "BP_10r_10s", "20% total (10% rapid + 10% slow)"},
        {0.15,  7.5,  0.05,  7.5,  false, "BP_15r_5s",  "20% total (15% rapid + 5% slow)"},
        {0.20, 10.0,  0.00,  0.0,  false, "BP_20r_0s",  "20% total (20% rapid + 0% slow)"},

        //==================================================================================
        // TOTAL 25% (6 scenarios)
        //==================================================================================
        {0.00,  0.0,  0.25, 37.5,  false, "BP_0r_25s",  "25% total (0% rapid + 25% slow)"},
        {0.05,  2.5,  0.20, 30.0,  false, "BP_5r_20s",  "25% total (5% rapid + 20% slow)"},
        {0.10,  5.0,  0.15, 22.5,  false, "BP_10r_15s", "25% total (10% rapid + 15% slow)"},
        {0.15,  7.5,  0.10, 15.0,  false, "BP_15r_10s", "25% total (15% rapid + 10% slow)"},
        {0.20, 10.0,  0.05,  7.5,  false, "BP_20r_5s",  "25% total (20% rapid + 5% slow)"},
        {0.25, 12.5,  0.00,  0.0,  false, "BP_25r_0s",  "25% total (25% rapid + 0% slow)"},

        //==================================================================================
        // TOTAL 30% (7 scenarios)
        //==================================================================================
        {0.00,  0.0,  0.30, 45.0,  false, "BP_0r_30s",  "30% total (0% rapid + 30% slow)"},
        {0.05,  2.5,  0.25, 37.5,  false, "BP_5r_25s",  "30% total (5% rapid + 25% slow)"},
        {0.10,  5.0,  0.20, 30.0,  false, "BP_10r_20s", "30% total (10% rapid + 20% slow)"},
        {0.15,  7.5,  0.15, 22.5,  false, "BP_15r_15s", "30% total (15% rapid + 15% slow)"},
        {0.20, 10.0,  0.10, 15.0,  false, "BP_20r_10s", "30% total (20% rapid + 10% slow)"},
        {0.25, 12.5,  0.05,  7.5,  false, "BP_25r_5s",  "30% total (25% rapid + 5% slow)"},
        {0.30, 15.0,  0.00,  0.0,  false, "BP_30r_0s",  "30% total (30% rapid + 0% slow)"},

        //==================================================================================
        // TOTAL 35% (8 scenarios)
        //==================================================================================
        {0.00,  0.0,  0.35, 52.5,  false, "BP_0r_35s",  "35% total (0% rapid + 35% slow)"},
        {0.05,  2.5,  0.30, 45.0,  false, "BP_5r_30s",  "35% total (5% rapid + 30% slow)"},
        {0.10,  5.0,  0.25, 37.5,  false, "BP_10r_25s", "35% total (10% rapid + 25% slow)"},
        {0.15,  7.5,  0.20, 30.0,  false, "BP_15r_20s", "35% total (15% rapid + 20% slow)"},
        {0.20, 10.0,  0.15, 22.5,  false, "BP_20r_15s", "35% total (20% rapid + 15% slow)"},
        {0.25, 12.5,  0.10, 15.0,  false, "BP_25r_10s", "35% total (25% rapid + 10% slow)"},
        {0.30, 15.0,  0.05,  7.5,  false, "BP_30r_5s",  "35% total (30% rapid + 5% slow)"},
        {0.35, 17.5,  0.00,  0.0,  false, "BP_35r_0s",  "35% total (35% rapid + 0% slow)"},

        //==================================================================================
        // TOTAL 40% (9 scenarios) - Original validation series
        //==================================================================================
        {0.00,  0.0,  0.40, 60.0,  false, "BP_0r_40s",  "40% total (0% rapid + 40% slow)"},
        {0.05,  2.5,  0.35, 52.5,  false, "BP_5r_35s",  "40% total (5% rapid + 35% slow)"},
        {0.10,  5.0,  0.30, 45.0,  false, "BP_10r_30s", "40% total (10% rapid + 30% slow)"},
        {0.15,  7.5,  0.25, 37.5,  false, "BP_15r_25s", "40% total (15% rapid + 25% slow)"},
        {0.20, 10.0,  0.20, 30.0,  false, "BP_20r_20s", "40% total (20% rapid + 20% slow) - Validation"},
        {0.25, 12.5,  0.15, 22.5,  false, "BP_25r_15s", "40% total (25% rapid + 15% slow)"},
        {0.30, 15.0,  0.10, 15.0,  false, "BP_30r_10s", "40% total (30% rapid + 10% slow)"},
        {0.35, 17.5,  0.05,  7.5,  false, "BP_35r_5s",  "40% total (35% rapid + 5% slow)"},
        {0.40, 20.0,  0.00,  0.0,  false, "BP_40r_0s",  "40% total (40% rapid + 0% slow)"},

        //==================================================================================
        // TOTAL 45% (8 scenarios)
        //==================================================================================
        {0.05,  2.5,  0.40, 60.0,  false, "BP_5r_40s",  "45% total (5% rapid + 40% slow)"},
        {0.10,  5.0,  0.35, 52.5,  false, "BP_10r_35s", "45% total (10% rapid + 35% slow)"},
        {0.15,  7.5,  0.30, 45.0,  false, "BP_15r_30s", "45% total (15% rapid + 30% slow)"},
        {0.20, 10.0,  0.25, 37.5,  false, "BP_20r_25s", "45% total (20% rapid + 25% slow)"},
        {0.25, 12.5,  0.20, 30.0,  false, "BP_25r_20s", "45% total (25% rapid + 20% slow)"},
        {0.30, 15.0,  0.15, 22.5,  false, "BP_30r_15s", "45% total (30% rapid + 15% slow)"},
        {0.35, 17.5,  0.10, 15.0,  false, "BP_35r_10s", "45% total (35% rapid + 10% slow)"},
        {0.40, 20.0,  0.05,  7.5,  false, "BP_40r_5s",  "45% total (40% rapid + 5% slow)"},

        //==================================================================================
        // TOTAL 50% (7 scenarios)
        //==================================================================================
        {0.10,  5.0,  0.40, 60.0,  false, "BP_10r_40s", "50% total (10% rapid + 40% slow)"},
        {0.15,  7.5,  0.35, 52.5,  false, "BP_15r_35s", "50% total (15% rapid + 35% slow)"},
        {0.20, 10.0,  0.30, 45.0,  false, "BP_20r_30s", "50% total (20% rapid + 30% slow)"},
        {0.25, 12.5,  0.25, 37.5,  false, "BP_25r_25s", "50% total (25% rapid + 25% slow)"},
        {0.30, 15.0,  0.20, 30.0,  false, "BP_30r_20s", "50% total (30% rapid + 20% slow)"},
        {0.35, 17.5,  0.15, 22.5,  false, "BP_35r_15s", "50% total (35% rapid + 15% slow)"},
        {0.40, 20.0,  0.10, 15.0,  false, "BP_40r_10s", "50% total (40% rapid + 10% slow)"},

        //==================================================================================
        // TOTAL 55% (6 scenarios)
        //==================================================================================
        {0.15,  7.5,  0.40, 60.0,  false, "BP_15r_40s", "55% total (15% rapid + 40% slow)"},
        {0.20, 10.0,  0.35, 52.5,  false, "BP_20r_35s", "55% total (20% rapid + 35% slow)"},
        {0.25, 12.5,  0.30, 45.0,  false, "BP_25r_30s", "55% total (25% rapid + 30% slow)"},
        {0.30, 15.0,  0.25, 37.5,  false, "BP_30r_25s", "55% total (30% rapid + 25% slow)"},
        {0.35, 17.5,  0.20, 30.0,  false, "BP_35r_20s", "55% total (35% rapid + 20% slow)"},
        {0.40, 20.0,  0.15, 22.5,  false, "BP_40r_15s", "55% total (40% rapid + 15% slow)"},

        //==================================================================================
        // TOTAL 60% (5 scenarios)
        //==================================================================================
        {0.20, 10.0,  0.40, 60.0,  false, "BP_20r_40s", "60% total (20% rapid + 40% slow)"},
        {0.25, 12.5,  0.35, 52.5,  false, "BP_25r_35s", "60% total (25% rapid + 35% slow)"},
        {0.30, 15.0,  0.30, 45.0,  false, "BP_30r_30s", "60% total (30% rapid + 30% slow)"},
        {0.35, 17.5,  0.25, 37.5,  false, "BP_35r_25s", "60% total (35% rapid + 25% slow)"},
        {0.40, 20.0,  0.20, 30.0,  false, "BP_40r_20s", "60% total (40% rapid + 20% slow)"},
    };

    //----------------------------------------------------------------------------------------------
    // STUDY 3: VALIDATION CASE (1 scenario)
    //
    // Design: Exact match to experimental swine protocol
    // Protocol: 20% over 10 min (rapid) + 20% over 30 min (slow)
    //
    // Purpose: Direct comparison with 14-subject experimental dataset
    //          for RMSE analysis and agreement assessment
    //----------------------------------------------------------------------------------------------
    const std::vector<HemorrhageScenario> VALIDATION_SCENARIOS = {
        // Matches experimental protocol exactly
        // Phase 1: 20% over 10 min = 2%/min
        // Phase 2: 20% over 30 min = 0.67%/min
        {0.20, 10.0, 0.20, 30.0, false, "Validation_40pct_Biphasic", 
         "Validation protocol: 40% hemorrhage (20%/10min + 20%/30min) - Experimental match"},
    };
}

//==================================================================================================
// COMPREHENSIVE STUDY SIMULATION CLASS
//==================================================================================================
class ComprehensiveStudySimulation : public PulseEngineThreadController::Simulation
{
public:
    ComprehensiveStudySimulation(
        const ComprehensiveStudyConfig::HemorrhageScenario& scenario,
        const std::string& outputDir,
        const std::string& patientStateFile,
        const std::string& studyName,
        Logger& status)
        : PulseEngineThreadController::Simulation(status)
        , m_Scenario(scenario)
        , m_OutputDir(outputDir)
        , m_PatientStateFile(patientStateFile)
        , m_StudyName(studyName)
    {
        m_BaseName = std::string("Study_") + scenario.label;
    }

    bool Execute() override
    {
        m_csvFilename = m_OutputDir + "/" + m_BaseName + ".csv";
        m_logFilename = m_OutputDir + "/" + m_BaseName + ".log";

        m_Pulse = CreatePulseEngine();
        m_Pulse->GetLogger()->LogToConsole(false);
        m_Pulse->GetLogger()->SetLogFile(m_logFilename);

        // Log scenario info
        std::stringstream ss;
        ss << "=== COMPREHENSIVE HEMORRHAGE STUDY ===" << "\n"
           << "Study: " << m_StudyName << "\n"
           << "Label: " << m_Scenario.label << "\n"
           << "Description: " << m_Scenario.description << "\n"
           << "Protocol: " << (m_Scenario.monophasic ? "Monophasic (constant rate)" : "Biphasic (rapid + slow)") << "\n";
        
        if (m_Scenario.monophasic) {
            double rate_pct_per_min = (m_Scenario.phase1_min > 0) ? 
                (m_Scenario.phase1_pct * 100.0) / m_Scenario.phase1_min : 0.0;
            ss << "Total Loss: " << (m_Scenario.phase1_pct * 100) << "%" << "\n"
               << "Duration: " << m_Scenario.phase1_min << " min" << "\n"
               << "Rate: " << std::fixed << std::setprecision(2) << rate_pct_per_min << " %/min" << "\n";
        } else {
            // Phase 1 (Rapid) - guard against division by zero for pure-slow scenarios
            if (m_Scenario.phase1_pct > 0 && m_Scenario.phase1_min > 0) {
                double rate1 = (m_Scenario.phase1_pct * 100.0) / m_Scenario.phase1_min;
                ss << "Phase 1 (Rapid): " << (m_Scenario.phase1_pct * 100) << "% over " 
                   << m_Scenario.phase1_min << " min (" << std::fixed << std::setprecision(2) << rate1 << " %/min)\n";
            } else {
                ss << "Phase 1 (Rapid): None (pure slow protocol)\n";
            }
            // Phase 2 (Slow) - guard against division by zero for pure-rapid scenarios
            if (m_Scenario.phase2_pct > 0 && m_Scenario.phase2_min > 0) {
                double rate2 = (m_Scenario.phase2_pct * 100.0) / m_Scenario.phase2_min;
                ss << "Phase 2 (Slow): " << (m_Scenario.phase2_pct * 100) << "% over " 
                   << m_Scenario.phase2_min << " min (" << std::fixed << std::setprecision(2) << rate2 << " %/min)\n";
            } else {
                ss << "Phase 2 (Slow): None (pure rapid protocol)\n";
            }
            ss << "Total Loss: " << ((m_Scenario.phase1_pct + m_Scenario.phase2_pct) * 100) << "%" << "\n";
        }
        ss << "Post-hemorrhage observation: " << (ComprehensiveStudyConfig::POST_HEMORRHAGE_OBSERVATION_S / 60.0) << " min" << "\n"
           << "Sampling resolution: " << ComprehensiveStudyConfig::SIMULATION_STEP_S << " s" << "\n"
           << "Death criteria: POST-HOC in MATLAB (see config_publication.m)" << "\n"
           << "Simulation stops only on engine instability (IrreversibleState, CardiovascularCollapse)" << "\n"
           << "==========================================";
        m_Pulse->GetLogger()->Info(ss.str());

        // Load patient state
        m_Pulse->GetLogger()->Info("Loading patient state: " + m_PatientStateFile);
        if (!m_Pulse->SerializeFromFile(m_PatientStateFile)) {
            m_Reports.push_back("Failed to load patient state: " + m_PatientStateFile);
            return false;
        }
        
        double state_time_min = m_Pulse->GetSimulationTime(TimeUnit::s) / 60.0;
        std::stringstream ss_info;
        ss_info << "Patient state loaded (includes " << std::fixed << std::setprecision(1) 
                << state_time_min << " min stabilization)";
        m_Pulse->GetLogger()->Info(ss_info.str());

        // Configure data requests
        ConfigureDataRequests();

        // Execute hemorrhage protocol
        if (!ExecuteHemorrhageProtocol()) {
            m_Pulse->GetLogger()->Warning("ExecuteHemorrhageProtocol returned false - logging final status");
            LogFinalStatus();
            return true;  // Return true to allow logging even on early death
        }

        // Post-hemorrhage observation period
        if (!ObservePostHemorrhage()) {
            m_Pulse->GetLogger()->Warning("ObservePostHemorrhage returned false - logging final status");
            LogFinalStatus();
            return true;
        }

        // Log final status
        LogFinalStatus();
        return true;
    }

protected:
    void StopCheck() override
    {
        using namespace ComprehensiveStudyConfig;
        
        //----------------------------------------------------------------------
        // ENGINE STABILITY CHECKS ONLY
        // Physiological death criteria are applied POST-HOC in MATLAB.
        // We only stop here if the engine encounters numerical instability.
        //----------------------------------------------------------------------
        
        // Check for fatal events from engine (numerical stability issues)
        if (CHECK_CARDIOVASCULAR_COLLAPSE && 
            m_Pulse->GetEventManager().IsEventActive(eEvent::CardiovascularCollapse)) {
            m_StopRequested = true;
            m_DeathReason = "Engine: Cardiovascular Collapse (numerical instability)";
            return;
        }
        if (CHECK_IRREVERSIBLE_STATE && 
            m_Pulse->GetEventManager().IsEventActive(eEvent::IrreversibleState)) {
            m_StopRequested = true;
            m_DeathReason = "Engine: Irreversible State (numerical instability)";
            return;
        }
        
        // No physiological death criteria checked here.
        // Full trajectory data is preserved for MATLAB analysis.
    }

    bool AdvanceAndTrackTime_s(double time_s)
    {
        if (m_StopRequested)
        {
            m_Pulse->GetLogger()->Info("AdvanceAndTrackTime_s: Skipping - stop already requested (" + m_DeathReason + ")");
            return false;
        }
            
        double dT_s = m_Pulse->GetTimeStep(TimeUnit::s);
        int count = static_cast<int>(time_s / dT_s);
        for (int i = 0; i < count; i++)
        {
            if (!m_Pulse->AdvanceModelTime())
            {
                double sim_time = m_Pulse->GetSimulationTime(TimeUnit::s);
                m_Pulse->GetLogger()->Error("AdvanceModelTime() returned false at simulation time: " + 
                    std::to_string(sim_time) + " s (iteration " + std::to_string(i) + "/" + std::to_string(count) + ")");
                m_DeathReason = "Engine Error (AdvanceModelTime failed)";
                m_DeathTime_s = sim_time;
                return false;
            }
            StopCheck();
            if (m_StopRequested)
            {
                m_DeathTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
                m_Pulse->GetLogger()->Info("AdvanceAndTrackTime_s: Stop requested during advance (" + m_DeathReason + ")");
                return false;
            }
        }
        return true;
    }

private:
    void ConfigureDataRequests()
    {
        SEDataRequestManager drm(m_Pulse->GetLogger());
        drm.Clear();

        // Cardiovascular - Core hemodynamics (7)
        drm.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
        drm.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
        drm.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::L_Per_min);
        drm.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("CentralVenousPressure", PressureUnit::mmHg);

        // Cardiac function & preload (4)
        drm.CreatePhysiologyDataRequest("HeartStrokeVolume", VolumeUnit::mL);
        drm.CreatePhysiologyDataRequest("HeartEjectionFraction");
        drm.CreatePhysiologyDataRequest("DiastolicLeftHeartPressure", PressureUnit::mmHg);   // LVEDP
        drm.CreatePhysiologyDataRequest("DiastolicRightHeartPressure", PressureUnit::mmHg);  // RVEDP

        // Pulmonary hemodynamics (3)
        drm.CreatePhysiologyDataRequest("PulmonaryMeanArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("PulmonarySystolicArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("PulmonaryDiastolicArterialPressure", PressureUnit::mmHg);

        // Vascular resistance & perfusion (3)
        drm.CreatePhysiologyDataRequest("SystemicVascularResistance", PressureTimePerVolumeUnit::mmHg_s_Per_mL);
        drm.CreatePhysiologyDataRequest("PulmonaryVascularResistance", PressureTimePerVolumeUnit::mmHg_s_Per_mL);
        drm.CreatePhysiologyDataRequest("PeripheralPerfusionIndex");

        // Hemorrhage tracking (2)
        drm.CreatePhysiologyDataRequest("TotalHemorrhageRate", VolumePerTimeUnit::mL_Per_s);
        drm.CreatePhysiologyDataRequest("TotalHemorrhagedVolume", VolumeUnit::mL);

        // Oxygen/Perfusion (4)
        drm.CreatePhysiologyDataRequest("OxygenSaturation");
        drm.CreatePhysiologyDataRequest("ArterialOxygenPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("ArterialCarbonDioxidePressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);

        // Blood chemistry (3)
        drm.CreatePhysiologyDataRequest("HemoglobinContent", MassUnit::g);
        drm.CreatePhysiologyDataRequest("BloodPH");
        drm.CreatePhysiologyDataRequest("BaseExcess", AmountPerVolumeUnit::mEq_Per_L);
        
        // Electrolytes and metabolites - Aorta compartment (7)
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Potassium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Sodium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Calcium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Chloride", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Glucose", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Lactate", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Bicarbonate", "Molarity", AmountPerVolumeUnit::mmol_Per_L);

        // Note: CSV output will be at engine timestep resolution (~0.02s)
        // Post-processing in MATLAB can downsample if needed

        drm.SetResultsFilename(m_csvFilename);
        m_Pulse->GetDataRequestTracker().SetupDataRequests(drm, m_Pulse->GetTimeStep(TimeUnit::s));
    }

    bool ExecuteHemorrhageProtocol()
    {
        const double V0_mL = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        m_InitialBloodVolume_mL = V0_mL;
        m_Pulse->GetLogger()->Info("Initial blood volume: " + std::to_string(V0_mL) + " mL");
        
        m_HemorrhageStartTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        LogCriticalTimepoint("BASELINE - Before Hemorrhage");

        if (m_Scenario.monophasic) {
            //------------------------------------------------------------------
            // MONOPHASIC: Single constant-rate hemorrhage
            //------------------------------------------------------------------
            if (!RunHemorrhagePhase("Hemorrhage", m_Scenario.phase1_pct,
                m_Scenario.phase1_min, V0_mL)) {
                m_Pulse->GetLogger()->Warning("ExecuteHemorrhageProtocol: Monophasic hemorrhage failed");
                return false;
            }
        } else {
            //------------------------------------------------------------------
            // BIPHASIC: Rapid phase then slow phase
            //------------------------------------------------------------------
            // Phase 1: Rapid
            if (m_Scenario.phase1_pct > 0.0) {
                if (!RunHemorrhagePhase("Phase1_Rapid", m_Scenario.phase1_pct,
                    m_Scenario.phase1_min, V0_mL)) {
                    m_Pulse->GetLogger()->Warning("ExecuteHemorrhageProtocol: Phase 1 (Rapid) failed");
                    return false;
                }
                LogCriticalTimepoint("TRANSITION - End of Rapid Phase");
            }
            
            // Phase 2: Slow (if present)
            if (m_Scenario.phase2_pct > 0.0) {
                if (!RunHemorrhagePhase("Phase2_Slow", m_Scenario.phase2_pct,
                    m_Scenario.phase2_min, V0_mL)) {
                    m_Pulse->GetLogger()->Warning("ExecuteHemorrhageProtocol: Phase 2 (Slow) failed");
                    return false;
                }
            }
        }

        // Stop hemorrhage
        StopHemorrhage();
        LogCriticalTimepoint("END OF HEMORRHAGE");
        
        m_HemorrhageEndTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        double hemorrhage_duration_min = (m_HemorrhageEndTime_s - m_HemorrhageStartTime_s) / 60.0;
        m_Pulse->GetLogger()->Info("Hemorrhage protocol complete. Duration: " + 
            std::to_string(hemorrhage_duration_min) + " min");

        return true;
    }

    bool RunHemorrhagePhase(const char* phase_label, double loss_pct,
        double duration_min, double V0_mL)
    {
        std::stringstream ss;
        double rate_pct_per_min = (loss_pct * 100.0) / duration_min;
        ss << "[" << phase_label << "] Starting " << (loss_pct * 100)
           << "% loss over " << duration_min << " min (" 
           << std::fixed << std::setprecision(2) << rate_pct_per_min << " %/min)";
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());

        // Calculate hemorrhage parameters
        const double current_volume_start = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double amount_to_lose_mL = loss_pct * V0_mL;
        const double target_mL = current_volume_start - amount_to_lose_mL;
        const double rate_mL_per_min = amount_to_lose_mL / duration_min;

        SEHemorrhage hemorrhage;
        hemorrhage.SetCompartment(eHemorrhage_Compartment::VenaCava);
        hemorrhage.GetFlowRate().SetValue(rate_mL_per_min, VolumePerTimeUnit::mL_Per_min);

        if (!m_Pulse->ProcessAction(hemorrhage)) {
            m_Reports.push_back(std::string(phase_label) + ": Failed to start hemorrhage");
            return false;
        }

        m_Pulse->GetLogger()->Info(std::string("  Current BV: ") + std::to_string(current_volume_start) + " mL");
        m_Pulse->GetLogger()->Info(std::string("  Target BV: ") + std::to_string(target_mL) + " mL");
        m_Pulse->GetLogger()->Info(std::string("  Amount to lose: ") + std::to_string(amount_to_lose_mL) + " mL");
        m_Pulse->GetLogger()->Info(std::string("  Hemorrhage rate: ") + std::to_string(rate_mL_per_min) + " mL/min");

        // Run hemorrhage with monitoring
        double current_volume = current_volume_start;
        int step_count = 0;
        const int log_interval = static_cast<int>(60.0 / ComprehensiveStudyConfig::SIMULATION_STEP_S);  // Log every minute

        m_Pulse->GetLogger()->Info("Starting hemorrhage loop...");
        while (current_volume > target_mL) {
            if (!AdvanceAndTrackTime_s(ComprehensiveStudyConfig::SIMULATION_STEP_S)) {
                m_Pulse->GetLogger()->Warning("RunHemorrhagePhase: AdvanceAndTrackTime_s returned false at step " + 
                    std::to_string(step_count) + ", BV=" + std::to_string(current_volume) + " mL");
                return false;
            }

            current_volume = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
            step_count++;

            // Log every minute
            if (step_count % log_interval == 0) {
                LogCurrentStatus(phase_label);
            }

            // Check for patient collapse during hemorrhage
            if (m_StopRequested) {
                m_DeathTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
                m_Pulse->GetLogger()->Warning("Patient collapsed during " + std::string(phase_label));
                m_Survived = false;
                return false;
            }
        }

        ss.str(""); ss.clear();
        ss << "[" << phase_label << "] Complete. Current BV: " << current_volume << " mL";
        m_Pulse->GetLogger()->Info(ss.str());

        return true;
    }

    bool ObservePostHemorrhage()
    {
        double obs_time_min = ComprehensiveStudyConfig::POST_HEMORRHAGE_OBSERVATION_S / 60.0;
        m_Pulse->GetLogger()->Info("Beginning post-hemorrhage observation (" + std::to_string((int)obs_time_min) + " min)...");
        m_Status.Info("Post-hemorrhage observation period (" + std::to_string((int)obs_time_min) + " min)...");

        double elapsed_s = 0.0;
        const int log_interval = static_cast<int>(120.0 / ComprehensiveStudyConfig::SIMULATION_STEP_S);  // Log every 2 min
        int step_count = 0;

        while (!m_StopRequested && elapsed_s < ComprehensiveStudyConfig::POST_HEMORRHAGE_OBSERVATION_S) {
            if (!AdvanceAndTrackTime_s(ComprehensiveStudyConfig::SIMULATION_STEP_S)) {
                return false;
            }

            elapsed_s += ComprehensiveStudyConfig::SIMULATION_STEP_S;
            step_count++;

            // Periodic status logging
            if (step_count % log_interval == 0) {
                LogCurrentStatus("Observation");
            }

            // Check for death during observation
            if (m_StopRequested) {
                m_DeathTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
                m_Survived = false;
                m_Pulse->GetLogger()->Warning("Patient died during post-hemorrhage observation");
                return false;
            }
        }

        // Survived the observation period
        if (!m_StopRequested) {
            m_Survived = true;
            m_DeathReason = "Survived (" + std::to_string((int)obs_time_min) + " min observation complete)";
            m_DeathTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
            LogCriticalTimepoint("END OF OBSERVATION - Survivor");
        }

        return true;
    }

    void LogCurrentStatus(const char* phase_label)
    {
        std::stringstream ss;
        const double sim_time_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        const double time_since_hem_start_min = (sim_time_s - m_HemorrhageStartTime_s) / 60.0;
        const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
        const double bv = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double co = m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min);

        ss << "[t=" << std::fixed << std::setprecision(1) << std::setw(5) << time_since_hem_start_min << " min] "
           << "[" << phase_label << "] "
           << "BV: " << std::setw(6) << std::setprecision(0) << bv << " mL | "
           << "MAP: " << std::setw(5) << std::setprecision(1) << map << " mmHg | "
           << "HR: " << std::setw(5) << std::setprecision(1) << hr << " bpm | "
           << "CO: " << std::setw(4) << std::setprecision(2) << co << " L/min";
        
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());
    }
    
    void LogCriticalTimepoint(const std::string& label)
    {
        std::stringstream ss;
        const double sim_time_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        const double time_since_hem_start_min = (sim_time_s - m_HemorrhageStartTime_s) / 60.0;
        
        const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
        const double bv = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double co = m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min);
        const double sv = m_Pulse->GetCardiovascularSystem()->GetHeartStrokeVolume(VolumeUnit::mL);
        const double svr = m_Pulse->GetCardiovascularSystem()->GetSystemicVascularResistance(PressureTimePerVolumeUnit::mmHg_s_Per_mL);

        ss << "\n*** " << label << " ***\n"
           << "    Time since hemorrhage start: " << std::fixed << std::setprecision(1) << time_since_hem_start_min << " min\n"
           << "    Blood Volume:    " << std::setw(7) << std::setprecision(1) << bv << " mL\n"
           << "    MAP:             " << std::setw(7) << std::setprecision(1) << map << " mmHg\n"
           << "    HR:              " << std::setw(7) << std::setprecision(1) << hr << " bpm\n"
           << "    CO:              " << std::setw(7) << std::setprecision(2) << co << " L/min\n"
           << "    SV:              " << std::setw(7) << std::setprecision(1) << sv << " mL\n"
           << "    SVR:             " << std::setw(7) << std::setprecision(3) << svr << " mmHg·s/mL";
        
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());
    }

    void LogFinalStatus()
    {
        std::stringstream ss;
        const double total_sim_time_min = m_Pulse->GetSimulationTime(TimeUnit::s) / 60.0;
        const double time_since_hem_start_min = (m_DeathTime_s - m_HemorrhageStartTime_s) / 60.0;
        
        double total_loss_pct = m_Scenario.monophasic ? 
            m_Scenario.phase1_pct : 
            (m_Scenario.phase1_pct + m_Scenario.phase2_pct);
        
        ss << "\n======================================" << "\n"
           << "        FINAL STATUS REPORT" << "\n"
           << "======================================" << "\n"
           << "Study: " << m_StudyName << "\n"
           << "Scenario: " << m_Scenario.label << "\n"
           << "Description: " << m_Scenario.description << "\n"
           << "--------------------------------------" << "\n"
           << "Outcome: " << (m_Survived ? "SURVIVED" : "DIED") << "\n"
           << "Reason: " << m_DeathReason << "\n"
           << "--------------------------------------" << "\n"
           << "Timing:" << "\n"
           << "  Total simulation time: " << std::fixed << std::setprecision(1) << total_sim_time_min << " min\n"
           << "  Time since hemorrhage start: " << time_since_hem_start_min << " min\n"
           << "--------------------------------------" << "\n"
           << "Protocol:" << "\n"
           << "  Target blood loss: " << (total_loss_pct * 100) << "%" << "\n";
        
        // Calculate actual blood loss using stored initial volume
        const double final_bv = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double actual_loss_mL = m_InitialBloodVolume_mL - final_bv;
        const double actual_loss_pct = (m_InitialBloodVolume_mL > 0) ? 
            (actual_loss_mL / m_InitialBloodVolume_mL) * 100.0 : 0.0;
        
        ss << "  Actual blood loss: " << std::setprecision(1) << actual_loss_pct << "% (" 
           << std::setprecision(0) << actual_loss_mL << " mL)" << "\n"
           << "--------------------------------------" << "\n"
           << "Final Hemodynamics:" << "\n"
           << "  MAP: " << m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg) << " mmHg\n"
           << "  HR:  " << m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min) << " bpm\n"
           << "  CO:  " << m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min) << " L/min\n"
           << "  BV:  " << final_bv << " mL\n"
           << "======================================";
        
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());
    }

    void StopHemorrhage()
    {
        SEHemorrhage hemorrhage;
        hemorrhage.SetCompartment(eHemorrhage_Compartment::VenaCava);
        hemorrhage.GetFlowRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_min);
        m_Pulse->ProcessAction(hemorrhage);
    }

    ComprehensiveStudyConfig::HemorrhageScenario m_Scenario;
    std::string m_OutputDir;
    std::string m_PatientStateFile;
    std::string m_StudyName;
    std::string m_DeathReason = "Unknown";
    double m_DeathTime_s = 0.0;
    double m_HemorrhageStartTime_s = 0.0;
    double m_HemorrhageEndTime_s = 0.0;
    double m_InitialBloodVolume_mL = 0.0;
    bool m_Survived = false;
    
    // Note: Physiological death criteria tracking removed.
    // Death determination is performed POST-HOC in MATLAB analysis.
    // Only engine stability events (IrreversibleState, CardiovascularCollapse) stop simulation.
};

//==================================================================================================
// HELPER: Check if simulation results already exist
//==================================================================================================
bool ResultsExist(const std::string& outputDir, const std::string& scenarioLabel)
{
    std::string csvPath = outputDir + "/Study_" + scenarioLabel + ".csv";
    return std::filesystem::exists(csvPath);
}

//==================================================================================================
// MAIN ENTRY POINT
//==================================================================================================
int main(int argc, char* argv[])
{
    using namespace ComprehensiveStudyConfig;

    // Resolve patient state file path
    std::string patientStateFile = ResolvePulseDataPath(PATIENT_STATE_FILE);
    
    // Verify the file exists
    if (!std::filesystem::exists(patientStateFile)) {
        std::cerr << "ERROR: Patient state file not found!" << std::endl;
        std::cerr << "  Looking for: " << PATIENT_STATE_FILE << std::endl;
        std::cerr << "  Resolved to: " << patientStateFile << std::endl;
        std::cerr << "  Current working directory: " << std::filesystem::current_path() << std::endl;
        return 1;
    }

    // Create base output directory
    std::string baseOutputDir(OUTPUT_BASE_DIR);
    if (!CreatePath(baseOutputDir)) {
        std::cerr << "Unable to create base output directory: " << baseOutputDir << std::endl;
        return 1;
    }

    // Master logger
    PulseEngineThreadController ctrl(baseOutputDir + "/ComprehensiveStudy.log");
    ctrl.GetLogger()->LogToConsole(true);

    ctrl.GetLogger()->Info("============================================================");
    ctrl.GetLogger()->Info("     COMPREHENSIVE HEMORRHAGE STUDY RUNNER");
    ctrl.GetLogger()->Info("============================================================");
    ctrl.GetLogger()->Info("Patient profile: Soldier");
    ctrl.GetLogger()->Info("Patient state file: " + patientStateFile);
    ctrl.GetLogger()->Info("Base output directory: " + baseOutputDir);
    ctrl.GetLogger()->Info("Sampling resolution: " + std::to_string(SIMULATION_STEP_S) + " s");
    ctrl.GetLogger()->Info("Post-hemorrhage observation: " + std::to_string(POST_HEMORRHAGE_OBSERVATION_S / 60.0) + " min");
    ctrl.GetLogger()->Info("Death criteria: POST-HOC in MATLAB analysis (see config_publication.m)");
    ctrl.GetLogger()->Info("Simulation stops only on engine instability (IrreversibleState, CardiovascularCollapse)");
    ctrl.GetLogger()->Info("------------------------------------------------------------");
    ctrl.GetLogger()->Info("Enabled studies:");
    ctrl.GetLogger()->Info("  [" + std::string(ENABLE_MONOPHASIC_STUDY ? "X" : " ") + "] Study 1: Monophasic Matrix (" + std::to_string(MONOPHASIC_SCENARIOS.size()) + " scenarios)");
    ctrl.GetLogger()->Info("  [" + std::string(ENABLE_BIPHASIC_STUDY ? "X" : " ") + "] Study 2: Biphasic Variations (" + std::to_string(BIPHASIC_SCENARIOS.size()) + " scenarios)");
    ctrl.GetLogger()->Info("  [" + std::string(ENABLE_VALIDATION_STUDY ? "X" : " ") + "] Study 3: Validation Case (" + std::to_string(VALIDATION_SCENARIOS.size()) + " scenarios)");
    ctrl.GetLogger()->Info("============================================================");

    // Collect all simulations to run
    std::vector<PulseEngineThreadController::Simulation*> allSimulations;
    int totalScenarios = 0;

    //--------------------------------------------------------------------------
    // STUDY 1: MONOPHASIC SEVERITY × RATE MATRIX
    //--------------------------------------------------------------------------
    int skippedScenarios = 0;
    
    if (ENABLE_MONOPHASIC_STUDY) {
        std::string monophasicDir = baseOutputDir + "/" + MONOPHASIC_SUBDIR;
        if (!CreatePath(monophasicDir)) {
            std::cerr << "Unable to create monophasic output directory: " << monophasicDir << std::endl;
            return 1;
        }

        ctrl.GetLogger()->Info("");
        ctrl.GetLogger()->Info("STUDY 1: MONOPHASIC SEVERITY × RATE MATRIX");
        ctrl.GetLogger()->Info("Output: " + monophasicDir);
        ctrl.GetLogger()->Info("Scenarios:");
        
        for (const auto& scenario : MONOPHASIC_SCENARIOS) {
            if (ResultsExist(monophasicDir, scenario.label)) {
                ctrl.GetLogger()->Info("  - " + scenario.label + ": SKIPPED (results exist)");
                skippedScenarios++;
            } else {
                ctrl.GetLogger()->Info("  - " + scenario.label + ": " + scenario.description);
                allSimulations.push_back(new ComprehensiveStudySimulation(
                    scenario, monophasicDir, patientStateFile, "Monophasic Matrix", *ctrl.GetLogger()));
                totalScenarios++;
            }
        }
    }

    //--------------------------------------------------------------------------
    // STUDY 2: BIPHASIC RAPID PHASE MAGNITUDE SERIES
    //--------------------------------------------------------------------------
    if (ENABLE_BIPHASIC_STUDY) {
        std::string biphasicDir = baseOutputDir + "/" + BIPHASIC_SUBDIR;
        if (!CreatePath(biphasicDir)) {
            std::cerr << "Unable to create biphasic output directory: " << biphasicDir << std::endl;
            return 1;
        }

        ctrl.GetLogger()->Info("");
        ctrl.GetLogger()->Info("STUDY 2: BIPHASIC RAPID PHASE MAGNITUDE SERIES");
        ctrl.GetLogger()->Info("Output: " + biphasicDir);
        ctrl.GetLogger()->Info("Scenarios:");
        
        for (const auto& scenario : BIPHASIC_SCENARIOS) {
            if (ResultsExist(biphasicDir, scenario.label)) {
                ctrl.GetLogger()->Info("  - " + scenario.label + ": SKIPPED (results exist)");
                skippedScenarios++;
            } else {
                ctrl.GetLogger()->Info("  - " + scenario.label + ": " + scenario.description);
                allSimulations.push_back(new ComprehensiveStudySimulation(
                    scenario, biphasicDir, patientStateFile, "Biphasic Magnitude Series", *ctrl.GetLogger()));
                totalScenarios++;
            }
        }
    }

    //--------------------------------------------------------------------------
    // STUDY 3: VALIDATION CASE
    //--------------------------------------------------------------------------
    if (ENABLE_VALIDATION_STUDY) {
        std::string validationDir = baseOutputDir + "/" + VALIDATION_SUBDIR;
        if (!CreatePath(validationDir)) {
            std::cerr << "Unable to create validation output directory: " << validationDir << std::endl;
            return 1;
        }

        ctrl.GetLogger()->Info("");
        ctrl.GetLogger()->Info("STUDY 3: VALIDATION CASE");
        ctrl.GetLogger()->Info("Output: " + validationDir);
        ctrl.GetLogger()->Info("Scenarios:");
        
        for (const auto& scenario : VALIDATION_SCENARIOS) {
            if (ResultsExist(validationDir, scenario.label)) {
                ctrl.GetLogger()->Info("  - " + scenario.label + ": SKIPPED (results exist)");
                skippedScenarios++;
            } else {
                ctrl.GetLogger()->Info("  - " + scenario.label + ": " + scenario.description);
                allSimulations.push_back(new ComprehensiveStudySimulation(
                    scenario, validationDir, patientStateFile, "Validation", *ctrl.GetLogger()));
                totalScenarios++;
            }
        }
    }

    //--------------------------------------------------------------------------
    // RUN ALL SIMULATIONS
    //--------------------------------------------------------------------------
    if (allSimulations.empty()) {
        if (skippedScenarios > 0) {
            ctrl.GetLogger()->Info("");
            ctrl.GetLogger()->Info("============================================================");
            ctrl.GetLogger()->Info("All " + std::to_string(skippedScenarios) + " scenarios already have results. Nothing to run.");
            ctrl.GetLogger()->Info("Delete existing CSV files to re-run simulations.");
            ctrl.GetLogger()->Info("============================================================");
        } else {
            ctrl.GetLogger()->Warning("No studies enabled! Set ENABLE_*_STUDY flags to true.");
        }
        return 0;
    }

    ctrl.GetLogger()->Info("");
    ctrl.GetLogger()->Info("============================================================");
    ctrl.GetLogger()->Info("Starting " + std::to_string(totalScenarios) + " simulations...");
    if (skippedScenarios > 0) {
        ctrl.GetLogger()->Info("(" + std::to_string(skippedScenarios) + " scenarios skipped - results already exist)");
    }
    ctrl.GetLogger()->Info("============================================================");
    
    ctrl.Run(allSimulations);
    
    ctrl.GetLogger()->Info("");
    ctrl.GetLogger()->Info("============================================================");
    ctrl.GetLogger()->Info("     COMPREHENSIVE HEMORRHAGE STUDY COMPLETE");
    ctrl.GetLogger()->Info("============================================================");
    ctrl.GetLogger()->Info("Scenarios executed: " + std::to_string(totalScenarios));
    if (skippedScenarios > 0) {
        ctrl.GetLogger()->Info("Scenarios skipped (results existed): " + std::to_string(skippedScenarios));
    }
    ctrl.GetLogger()->Info("");
    ctrl.GetLogger()->Info("Output locations:");
    if (ENABLE_MONOPHASIC_STUDY) {
        ctrl.GetLogger()->Info("  Monophasic Matrix: " + baseOutputDir + "/" + MONOPHASIC_SUBDIR);
    }
    if (ENABLE_BIPHASIC_STUDY) {
        ctrl.GetLogger()->Info("  Biphasic Variations: " + baseOutputDir + "/" + BIPHASIC_SUBDIR);
    }
    if (ENABLE_VALIDATION_STUDY) {
        ctrl.GetLogger()->Info("  Validation Case: " + baseOutputDir + "/" + VALIDATION_SUBDIR);
    }
    ctrl.GetLogger()->Info("");
    ctrl.GetLogger()->Info("File naming convention:");
    ctrl.GetLogger()->Info("  CSV: Study_<Label>.csv (35 parameters, engine timestep resolution)");
    ctrl.GetLogger()->Info("  Log: Study_<Label>.log (scenario config, phase logging, outcome)");
    ctrl.GetLogger()->Info("============================================================");

    return 0;
}
