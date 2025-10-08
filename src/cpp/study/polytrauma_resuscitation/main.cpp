/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "engine/PulseEngineThreadController.h"
#include "HemorrhageResuscitationAlgorithms.h"
#include "InjuryProtocol.h"
#include "ScenarioFactory.h"

#include "cdm/utils/FileUtils.h"

//==================================================================================================
// EXPERIMENT CONFIGURATION SECTION
// Edit these parameters to define factorial experiment
//==================================================================================================

namespace ExperimentConfig {

    // Output paths
    constexpr const char* OUTPUT_DIR = "./test_results/studies/polytrauma_resuscitation/hemorrhage_algo_data";
    constexpr const char* INITIAL_PATIENT_STATE = "./states/StandardMale@0s.json";
    constexpr double SIMULATION_STEP_S = 30.0;

    // ========== INJURY SEVERITY PARAMETERS ==========
    struct InjuryParams {
        double phase1_pct;
        double phase1_min;
        double phase2_pct;
        double phase2_min;
        double stabilize_gap_s;
        double delay_s;
        const char* label;
    };

    const std::vector<InjuryParams> INJURIES_TO_TEST = {
        // Format: {phase1_pct, phase1_min, phase2_pct, phase2_min, stabilize_gap_s, delay_s, label}

        // ========== MILD HEMORRHAGE (20-30% total blood loss) ==========
        {0.10, 5.0,  0.10, 20.0, 60.0, 900.0,  "Mild20_ShortDelay"},   // 20% loss, 15 min delay
        {0.15, 10.0, 0.15, 30.0, 60.0, 1800.0, "Mild30_MedDelay"},     // 30% loss, 30 min delay

        // ========== MODERATE HEMORRHAGE (30-40% total blood loss) ==========
        //{0.15, 10.0, 0.20, 30.0, 60.0, 1800.0, "Moderate35"},          // 35% loss
        {0.20, 10.0, 0.20, 30.0, 60.0, 1800.0, "Moderate40"},          // 40% loss
        {0.20, 10.0, 0.20, 30.0, 60.0, 3600.0, "Moderate40_LongDelay"},// 40% loss, 60 min delay
        //{0.20, 5.0,  0.20, 15.0, 30.0, 1800.0, "Moderate40_Fast"},     // 40% loss, rapid bleeding

        //// ========== SEVERE HEMORRHAGE (40-50% total blood loss) ==========
        //{0.20, 10.0, 0.25, 30.0, 60.0, 1800.0, "Severe45"},            // 45% loss
        {0.25, 10.0, 0.25, 30.0, 60.0, 1800.0, "Severe50"},            // 50% loss
        //{0.25, 10.0, 0.25, 30.0, 60.0, 900.0,  "Severe50_ShortDelay"}, // 50% loss, 15 min delay
        //{0.30, 10.0, 0.20, 30.0, 60.0, 1800.0, "Severe50_FrontLoaded"},// 50% loss, more in phase 1
        //{0.25, 5.0,  0.25, 15.0, 30.0, 1800.0, "Severe50_Rapid"},      // 50% loss, very fast

        //// ========== CRITICAL HEMORRHAGE (50-55% total blood loss) ==========
        //{0.25, 10.0, 0.28, 30.0, 60.0, 1800.0, "Critical53"},          // 53% loss
        //{0.28, 10.0, 0.27, 30.0, 60.0, 1800.0, "Critical55"},          // 55% loss (near maximum safe)
        //{0.30, 10.0, 0.25, 30.0, 60.0, 900.0,  "Critical55_ShortDelay"},// 55% loss, 15 min delay

        //// ========== VARIABLE DELAY SCENARIOS (for time-to-treatment studies) ==========
        //{0.20, 10.0, 0.20, 30.0, 60.0, 0.0,    "Moderate40_NoDelay"},  // Immediate treatment
        //{0.20, 10.0, 0.20, 30.0, 60.0, 600.0,  "Moderate40_D10"},      // 10 min delay
        //{0.20, 10.0, 0.20, 30.0, 60.0, 2700.0, "Moderate40_D45"},      // 45 min delay
        {0.20, 10.0, 0.20, 30.0, 60.0, 5400.0, "Moderate40_D90"},      // 90 min delay
    };

    // ========== FLUID RESUSCITATION PARAMETERS ==========
    struct FluidProtocolParams {
        std::vector<std::tuple<const char*, double, double>> compounds;  // {name, volume_mL, duration_s}
        const char* label;
    };

    const std::vector<FluidProtocolParams> FLUID_PROTOCOLS_TO_TEST = {
        // Format: {{compound_name, volume_mL, duration_s}, ...}, label

        // ========== CRYSTALLOID-DOMINANT PROTOCOLS ==========
        // High crystalloid, minimal blood (traditional approach)
        {{{"Saline", 2000.0, 600.0}, {"WholeBlood", 500.0, 300.0}}, "HighCrystalloid"},
        {{{"Saline", 1000.0, 300.0}, {"WholeBlood", 500.0, 300.0}}, "HighSaline"},
        {{{"PlasmaLyte", 1000.0, 300.0}, {"WholeBlood", 500.0, 300.0}}, "HighPlasmaLyte"},
        {{{"Ringers", 1000.0, 300.0}, {"WholeBlood", 500.0, 300.0}}, "HighRingers"},

        // ========== BALANCED RESUSCITATION (1:1 to 1:2 ratios) ==========
        {{{"Saline", 500.0, 300.0}, {"WholeBlood", 1000.0, 300.0}}, "Balanced"},
        {{{"PlasmaLyte", 500.0, 300.0}, {"WholeBlood", 1000.0, 300.0}}, "BalancedPlasmaLyte"},
        {{{"Ringers", 500.0, 300.0}, {"WholeBlood", 1000.0, 300.0}}, "BalancedRingers"},
        {{{"Saline", 750.0, 300.0}, {"WholeBlood", 750.0, 300.0}}, "TrueBalanced"}, 

        // ========== BLOOD-DOMINANT PROTOCOLS (DCR - Damage Control Resuscitation) ==========
        {{{"Saline", 250.0, 180.0}, {"WholeBlood", 1500.0, 600.0}}, "BloodHeavy"},
        {{{"PlasmaLyte", 250.0, 180.0}, {"WholeBlood", 1500.0, 600.0}}, "BloodHeavyPlasmaLyte"},
        {{{"Ringers", 250.0, 180.0}, {"WholeBlood", 1500.0, 600.0}}, "BloodHeavyRingers"},
        {{{"WholeBlood", 2000.0, 600.0}}, "BloodOnly"},  // Whole blood only (military/austere)

        // ========== MINIMAL CRYSTALLOID PROTOCOLS (Hypotensive Resuscitation) ==========
        {{{"Saline", 500.0, 300.0}, {"WholeBlood", 500.0, 300.0}}, "MinimalFluid"},
        {{{"PlasmaLyte", 500.0, 300.0}, {"WholeBlood", 500.0, 300.0}}, "MinimalFluidPlasmaLyte"},
        {{{"Ringers", 500.0, 300.0}, {"WholeBlood", 500.0, 300.0}}, "MinimalFluidRingers"},

        // ========== MASSIVE TRANSFUSION PROTOCOLS ==========
        {{{"Saline", 500.0, 180.0}, {"WholeBlood", 2000.0, 600.0}}, "MassiveTransfusion"},
        {{{"PlasmaLyte", 500.0, 180.0}, {"WholeBlood", 2000.0, 600.0}}, "MassiveTransfusionPlasmaLyte"},
        {{{"Ringers", 500.0, 180.0}, {"WholeBlood", 2000.0, 600.0}}, "MassiveTransfusionRingers"},

        //// ========== SEQUENTIAL PROTOCOLS (phased approach) ==========
        //// Initial crystalloid prime, then blood
        //{{{"Saline", 1000.0, 180.0}, {"WholeBlood", 1000.0, 480.0}}, "SequentialPrime"},
        //{{{"PlasmaLyte", 1000.0, 180.0}, {"WholeBlood", 1000.0, 480.0}}, "SequentialPrimePlasmaLyte"},
        //{{{"Ringers", 1000.0, 180.0}, {"WholeBlood", 1000.0, 480.0}}, "SequentialPrimeRingers"},

        //// ========== CRYSTALLOID COMPARISON PROTOCOLS (same total volume) ==========
        //{{{"Saline", 1500.0, 600.0}}, "SalineOnly"},
        //{{{"PlasmaLyte", 1500.0, 600.0}}, "PlasmaLyteOnly"},
        //{{{"Ringers", 1500.0, 600.0}}, "RingersOnly"},

        //// ========== MIXED CRYSTALLOID PROTOCOLS ==========
        //{{{"Saline", 500.0, 180.0}, {"PlasmaLyte", 500.0, 180.0}, {"WholeBlood", 1000.0, 480.0}}, "MixedCrystalloid"},
        //{{{"Ringers", 500.0, 180.0}, {"PlasmaLyte", 500.0, 180.0}, {"WholeBlood", 1000.0, 480.0}}, "MixedBalanced"},

        //// ========== VARIABLE INFUSION RATE PROTOCOLS ==========
        //// Same volumes, different speeds
        //{{{"Saline", 1000.0, 600.0}, {"WholeBlood", 500.0, 600.0}}, "SlowInfusion"},  // 10 min each
        //{{{"Saline", 1000.0, 120.0}, {"WholeBlood", 500.0, 120.0}}, "RapidBolus"},    // 2 min each
        //{{{"PlasmaLyte", 1000.0, 900.0}, {"WholeBlood", 500.0, 900.0}}, "VerySlowInfusion"},  // 15 min each

        //// ========== VOLUME-VARIABLE PROTOCOLS (for dose-response studies) ==========
        //// Low volume
        //{{{"Saline", 500.0, 300.0}, {"WholeBlood", 250.0, 300.0}}, "LowVolume"},
        //{{{"PlasmaLyte", 500.0, 300.0}, {"WholeBlood", 250.0, 300.0}}, "LowVolumePlasmaLyte"},

        //// High volume
        //{{{"Saline", 2000.0, 600.0}, {"WholeBlood", 1000.0, 600.0}}, "HighVolume"},
        //{{{"PlasmaLyte", 2000.0, 600.0}, {"WholeBlood", 1000.0, 600.0}}, "HighVolumePlasmaLyte"},

        //// Very high volume
        //{{{"Saline", 3000.0, 900.0}, {"WholeBlood", 1500.0, 900.0}}, "VeryHighVolume"},

        //// ========== PERMISSIVE HYPOTENSION PROTOCOLS ==========
        //{{{"Ringers", 250.0, 300.0}, {"WholeBlood", 250.0, 300.0}}, "Permissive"},
        //{{{"PlasmaLyte", 250.0, 300.0}, {"WholeBlood", 250.0, 300.0}}, "PermissivePlasmaLyte"},

        // ========== NO INITIAL FLUID (vasopressor-only baseline) ==========
        {{}, "NoFluid"},  // Empty - for testing pure vasopressor strategies
    };

    // ========== NOREPINEPHRINE (NE) PARAMETERS ==========
    struct NEProtocolParams {
        bool enabled;
        double max_dose;
        double step_up;
        double step_down;
        int hypo_threshold;
        int hyper_threshold;
        int cooldown_low;
        int cooldown_high;
        const char* label;
    };

    const std::vector<NEProtocolParams> NE_PROTOCOLS_TO_TEST = {
      {true, 0.5, 0.05, 0.05, 55, 80, 30, 300, "Aggressive"},
      {true, 0.3, 0.02, 0.02, 60, 85, 60, 300, "Conservative"},
      {false, 0.0, 0.0, 0.0, 0, 0, 0, 0, "None"},
      // Add more NE protocols here
    };

    // ========== ADDITIONAL SUBSTANCES ==========
    struct SubstanceParams {
        const char* name;
        double concentration;
        const char* unit;
        double volume_mL;
        double at_time_s;
    };

    const std::vector<std::vector<SubstanceParams>> SUBSTANCE_PROTOCOLS_TO_TEST = {
      {},  // No additional substances
      {{"Calcium", 1000.0, "ug_Per_mL", 10.0, 0.0}},  // Calcium bolus
      // Add more substance protocols here
    };

    // ========== CONDITIONAL RESCUE BOLUSES ==========
    struct ConditionalBolusParams {
        double map_threshold;
        double sustain_s;
        const char* therapy_name;
        double volume_mL;
        double duration_s;
        int max_admin;
        double cooldown_s;
    };

    const std::vector<std::vector<ConditionalBolusParams>> CONDITIONAL_PROTOCOLS_TO_TEST = {
      {},  // No conditional boluses
      // {{45.0, 120.0, "Saline", 500.0, 300.0, 2, 600.0}},  // MAP<45 rescue
      // Add more conditional protocols here
    };

    // ========== CONTROL FLAGS ==========
    constexpr bool USE_SIMPLE_FACTORIAL = true;   // Set to false to use advanced scenarios
    constexpr bool INCLUDE_ADVANCED_SCENARIOS = false;
}

int main(int argc, char* argv[])
{
    using namespace ExperimentConfig;

    // Create output directories
    if (!CreatePath(OUTPUT_DIR)) {
        std::cerr << "Unable to create output directory: " << OUTPUT_DIR << std::endl;
        return 1;
    }

    PulseEngineThreadController ctrl(std::string(OUTPUT_DIR) + "/HemorrhageResuscitation.log");
    ctrl.GetLogger()->LogToConsole(true);

    std::string outputsDir = std::string(OUTPUT_DIR) + "/outputs";
    if (!CreatePath(outputsDir)) {
        std::cerr << "Unable to create outputs directory: " << outputsDir << std::endl;
        return 1;
    }

    //------------------------------------------------------------------------------------------------
    // Convert parameter structs to actual configs
    //------------------------------------------------------------------------------------------------
    std::vector<InjuryConfig> injuries;
    for (const auto& params : INJURIES_TO_TEST) {
        InjuryConfig cfg;
        cfg.phase1_loss_pct = params.phase1_pct;
        cfg.phase1_duration_min = params.phase1_min;
        cfg.phase2_loss_pct = params.phase2_pct;
        cfg.phase2_duration_min = params.phase2_min;
        cfg.stabilize_gap_s = params.stabilize_gap_s;
        cfg.delay_before_resus_s = params.delay_s;
        injuries.push_back(cfg);
    }

    std::vector<std::vector<CompoundBolusConfig>> fluid_protocols;
    for (const auto& params : FLUID_PROTOCOLS_TO_TEST) {
        std::vector<CompoundBolusConfig> protocol;
        for (const auto& [name, vol, dur] : params.compounds) {
            protocol.push_back({ name, vol, dur, 0.0 });
        }
        fluid_protocols.push_back(protocol);
    }

    std::vector<TitratedDripConfig> ne_protocols;
    for (const auto& params : NE_PROTOCOLS_TO_TEST) {
        TitratedDripConfig cfg;
        cfg.enabled = params.enabled;
        cfg.max_dose_mcg_kg_min = params.max_dose;
        cfg.step_up_mcg_kg_min = params.step_up;
        cfg.step_down_mcg_kg_min = params.step_down;
        cfg.hypotension_threshold_mmHg = params.hypo_threshold;
        cfg.hypertension_threshold_mmHg = params.hyper_threshold;
        cfg.cooldown_rescue_s = params.cooldown_low;
        cfg.cooldown_hypotension_s = params.cooldown_low;
        cfg.cooldown_hypertension_s = params.cooldown_high;
        ne_protocols.push_back(cfg);
    }

    std::vector<std::vector<SubstanceBolusConfig>> substance_protocols;
    for (const auto& params_vec : SUBSTANCE_PROTOCOLS_TO_TEST) {
        std::vector<SubstanceBolusConfig> protocol;
        for (const auto& params : params_vec) {
            SubstanceBolusConfig cfg;
            cfg.substance_name = params.name;
            cfg.concentration_ug_per_mL = params.concentration;
            cfg.concentration_unit = params.unit;
            cfg.volume_mL = params.volume_mL;
            cfg.at_time_s = params.at_time_s;
            protocol.push_back(cfg);
        }
        substance_protocols.push_back(protocol);
    }

    std::vector<std::vector<ConditionalBolusConfig>> conditional_protocols;
    for (const auto& params_vec : CONDITIONAL_PROTOCOLS_TO_TEST) {
        std::vector<ConditionalBolusConfig> protocol;
        for (const auto& params : params_vec) {
            ConditionalBolusConfig cfg;
            cfg.trigger_type = ConditionalBolusConfig::TriggerType::MAP_BELOW;
            cfg.trigger_value = params.map_threshold;
            cfg.sustain_duration_s = params.sustain_s;
            cfg.therapy_type = ConditionalBolusConfig::CompoundOrSubstance::COMPOUND;
            cfg.therapy_name = params.therapy_name;
            cfg.volume_mL = params.volume_mL;
            cfg.duration_s = params.duration_s;
            cfg.max_administrations = params.max_admin;
            cfg.cooldown_s = params.cooldown_s;
            protocol.push_back(cfg);
        }
        conditional_protocols.push_back(protocol);
    }

    //------------------------------------------------------------------------------------------------
    // Create hemorrhage states
    //------------------------------------------------------------------------------------------------
    std::vector<std::string> hemorrhage_states;
    for (size_t i = 0; i < injuries.size(); ++i) {
        // Generate descriptive filename from injury parameters
        const auto& inj_params = INJURIES_TO_TEST[i];
        std::stringstream ss;
        ss << "hemorrhage_state_"
           << "S" << static_cast<int>((inj_params.phase1_pct + inj_params.phase2_pct) * 100)  // Total severity
           << "_D" << static_cast<int>(inj_params.delay_s / 60.0)  // Delay in minutes
           << "_" << inj_params.label  // User-defined label
           << ".json";
        std::string state_file = std::string(OUTPUT_DIR) + "/" + ss.str();

        if (!InjuryProtocol::CreateHemorrhageState(
            injuries[i], state_file, INITIAL_PATIENT_STATE, SIMULATION_STEP_S, *ctrl.GetLogger()))
        {
            ctrl.Fatal("Unable to create hemorrhage state: " + state_file);
            return 1;
        }
        hemorrhage_states.push_back(state_file);
    }

    //------------------------------------------------------------------------------------------------
    // Generate scenarios
    //------------------------------------------------------------------------------------------------
    std::vector<ScenarioConfig> all_scenarios;

    if (USE_SIMPLE_FACTORIAL) {
        all_scenarios = ScenarioFactory::GenerateFactorialScenarios(
            injuries, fluid_protocols, ne_protocols
        );
    }

    if (INCLUDE_ADVANCED_SCENARIOS) {
        auto advanced = ScenarioFactory::GenerateCustomScenarios(
            injuries, fluid_protocols, substance_protocols, ne_protocols, conditional_protocols
        );
        all_scenarios.insert(all_scenarios.end(), advanced.begin(), advanced.end());
    }

    //------------------------------------------------------------------------------------------------
    // Create simulations
    //------------------------------------------------------------------------------------------------
    std::vector<PulseEngineThreadController::Simulation*> sims;
    for (const auto& scenario : all_scenarios) {
        size_t injury_idx = 0;
        for (size_t i = 0; i < injuries.size(); ++i) {
            if (std::fabs(scenario.injury.phase1_loss_pct - injuries[i].phase1_loss_pct) < 1e-6 &&
                std::fabs(scenario.injury.phase2_loss_pct - injuries[i].phase2_loss_pct) < 1e-6) {
                injury_idx = i;
                break;
            }
        }
        sims.push_back(new HemorrhageResuscitationAlgorithms(
            scenario, hemorrhage_states[injury_idx], outputsDir, *ctrl.GetLogger()
        ));
    }

    //------------------------------------------------------------------------------------------------
    // Run
    //------------------------------------------------------------------------------------------------
    ctrl.GetLogger()->Info("Starting " + std::to_string(sims.size()) + " simulations...");
    ctrl.Run(sims);
    ctrl.GetLogger()->Info("All simulations complete.");

    return 0;
}
