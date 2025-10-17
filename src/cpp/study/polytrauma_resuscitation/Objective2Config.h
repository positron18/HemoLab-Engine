/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once

#include <vector>
#include <string>

//==================================================================================================
// OBJECTIVE 2: Injury Diversity Parameter Space Configuration
// Latin Hypercube Sampling for bi-phasic hemorrhage scenarios
//==================================================================================================

namespace Objective2 {

    // Configuration constants
    constexpr int NUM_SCENARIOS = 200;
    constexpr unsigned int RANDOM_SEED = 42;
    constexpr double BASELINE_BLOOD_VOLUME_ML = 5300.0;
    
    // Parameter space boundaries
    constexpr double TOTAL_LOSS_MIN = 0.10;      // 10% - ATLS Class I
    constexpr double TOTAL_LOSS_MAX = 0.60;      // 60% - Lethal
    constexpr double PHASE1_FRACTION_MIN = 0.20; // 20% of total in Phase 1
    constexpr double PHASE1_FRACTION_MAX = 0.80; // 80% of total in Phase 1
    constexpr double PHASE1_RATE_MIN = 100.0;    // mL/min - major arterial
    constexpr double PHASE1_RATE_MAX = 500.0;    // mL/min - moderate arterial
    constexpr double PHASE2_RATE_MIN = 20.0;     // mL/min - venous
    constexpr double PHASE2_RATE_MAX = 100.0;    // mL/min - controlled arterial
    
    // Constraints
    constexpr double MIN_TOTAL_DURATION_MIN = 5.0;
    constexpr double MAX_PHASE_DURATION_MIN = 120.0;
    
    // Scenario structure
    struct InjuryScenario {
        // Primary parameters (LHS sampled)
        int scenario_id;
        double total_loss_pct;        // Total blood loss percentage
        double phase1_fraction;       // Fraction of total loss in Phase 1
        double phase1_rate_ml_min;    // Phase 1 hemorrhage rate
        double phase2_rate_ml_min;    // Phase 2 hemorrhage rate
        
        // Derived quantities
        double phase1_loss_pct;
        double phase2_loss_pct;
        double phase1_duration_min;
        double phase2_duration_min;
        double phase1_loss_ml;
        double phase2_loss_ml;
        
        std::string label;
        bool is_valid;
        
        InjuryScenario();
    };
    
    // Latin Hypercube Sampling
    std::vector<std::vector<double>> GenerateLHS(int n_samples, int n_dimensions, unsigned int seed);
    
    // Generate all scenarios
    std::vector<InjuryScenario> GenerateScenarios();
    
    // Save scenario manifest to CSV
    void SaveScenarioManifest(const std::vector<InjuryScenario>& scenarios, const std::string& filepath);
}
