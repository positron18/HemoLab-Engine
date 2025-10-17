/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "Objective2Config.h"
#include <random>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <fstream>

namespace Objective2 {

InjuryScenario::InjuryScenario() 
    : scenario_id(0), total_loss_pct(0), phase1_fraction(0),
      phase1_rate_ml_min(0), phase2_rate_ml_min(0),
      phase1_loss_pct(0), phase2_loss_pct(0),
      phase1_duration_min(0), phase2_duration_min(0),
      phase1_loss_ml(0), phase2_loss_ml(0),
      is_valid(false) {}

std::vector<std::vector<double>> GenerateLHS(int n_samples, int n_dimensions, unsigned int seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    
    std::vector<std::vector<double>> lhs_samples(n_samples, std::vector<double>(n_dimensions));
    
    // Generate LHS for each dimension
    for (int dim = 0; dim < n_dimensions; ++dim) {
        // Create stratified intervals
        std::vector<int> intervals(n_samples);
        for (int i = 0; i < n_samples; ++i) {
            intervals[i] = i;
        }
        
        // Shuffle intervals randomly
        std::shuffle(intervals.begin(), intervals.end(), rng);
        
        // Sample within each interval
        for (int i = 0; i < n_samples; ++i) {
            double interval_start = static_cast<double>(intervals[i]) / n_samples;
            double interval_end = static_cast<double>(intervals[i] + 1) / n_samples;
            lhs_samples[i][dim] = interval_start + dist(rng) * (interval_end - interval_start);
        }
    }
    
    return lhs_samples;
}

std::vector<InjuryScenario> GenerateScenarios() {
    std::vector<InjuryScenario> scenarios;
    
    // Generate LHS samples in unit hypercube [0,1]^4
    auto lhs_samples = GenerateLHS(NUM_SCENARIOS, 4, RANDOM_SEED);
    
    for (int i = 0; i < NUM_SCENARIOS; ++i) {
        InjuryScenario scenario;
        scenario.scenario_id = i + 1;
        
        // Map LHS samples [0,1] to parameter ranges
        scenario.total_loss_pct = TOTAL_LOSS_MIN + lhs_samples[i][0] * (TOTAL_LOSS_MAX - TOTAL_LOSS_MIN);
        scenario.phase1_fraction = PHASE1_FRACTION_MIN + lhs_samples[i][1] * (PHASE1_FRACTION_MAX - PHASE1_FRACTION_MIN);
        scenario.phase1_rate_ml_min = PHASE1_RATE_MIN + lhs_samples[i][2] * (PHASE1_RATE_MAX - PHASE1_RATE_MIN);
        scenario.phase2_rate_ml_min = PHASE2_RATE_MIN + lhs_samples[i][3] * (PHASE2_RATE_MAX - PHASE2_RATE_MIN);
        
        // Calculate derived quantities
        scenario.phase1_loss_pct = scenario.total_loss_pct * scenario.phase1_fraction;
        scenario.phase2_loss_pct = scenario.total_loss_pct * (1.0 - scenario.phase1_fraction);
        
        scenario.phase1_loss_ml = scenario.phase1_loss_pct * BASELINE_BLOOD_VOLUME_ML;
        scenario.phase2_loss_ml = scenario.phase2_loss_pct * BASELINE_BLOOD_VOLUME_ML;
        
        scenario.phase1_duration_min = scenario.phase1_loss_ml / scenario.phase1_rate_ml_min;
        scenario.phase2_duration_min = scenario.phase2_loss_ml / scenario.phase2_rate_ml_min;
        
        // Generate descriptive label
        std::stringstream ss;
        ss << "LHS" << std::setfill('0') << std::setw(3) << scenario.scenario_id
           << "_TL" << std::setfill('0') << std::setw(2) << static_cast<int>(scenario.total_loss_pct * 100)
           << "_P1F" << std::setfill('0') << std::setw(2) << static_cast<int>(scenario.phase1_fraction * 100)
           << "_R1_" << static_cast<int>(scenario.phase1_rate_ml_min)
           << "_R2_" << static_cast<int>(scenario.phase2_rate_ml_min);
        scenario.label = ss.str();
        
        // Validate constraints
        scenario.is_valid = true;
        
        double total_duration_min = scenario.phase1_duration_min + scenario.phase2_duration_min;
        
        // Constraint 1: Phase 1 rate must exceed Phase 2 rate (bi-phasic structure)
        if (scenario.phase1_rate_ml_min <= scenario.phase2_rate_ml_min) {
            scenario.is_valid = false;
        }
        
        // Constraint 2: Minimum total duration
        if (total_duration_min < MIN_TOTAL_DURATION_MIN) {
            scenario.is_valid = false;
        }
        
        // Constraint 3: Maximum phase duration
        if (scenario.phase1_duration_min > MAX_PHASE_DURATION_MIN || 
            scenario.phase2_duration_min > MAX_PHASE_DURATION_MIN) {
            scenario.is_valid = false;
        }
        
        // Constraint 4: Physiological realism - avoid extreme combinations
        if (scenario.total_loss_pct >= 0.60 && total_duration_min < 10.0) {
            scenario.is_valid = false;
        }
        
        scenarios.push_back(scenario);
    }
    
    return scenarios;
}

void SaveScenarioManifest(const std::vector<InjuryScenario>& scenarios, const std::string& filepath) {
    std::ofstream manifest(filepath);
    
    // Write header
    manifest << "ScenarioID,Label,TotalLoss_pct,Phase1Fraction,Phase1Rate_mL_min,Phase2Rate_mL_min,"
             << "Phase1Loss_pct,Phase2Loss_pct,Phase1Duration_min,Phase2Duration_min,"
             << "Phase1Loss_mL,Phase2Loss_mL,Valid\n";
    
    // Write data
    for (const auto& sc : scenarios) {
        manifest << sc.scenario_id << ","
                 << sc.label << ","
                 << sc.total_loss_pct << ","
                 << sc.phase1_fraction << ","
                 << sc.phase1_rate_ml_min << ","
                 << sc.phase2_rate_ml_min << ","
                 << sc.phase1_loss_pct << ","
                 << sc.phase2_loss_pct << ","
                 << sc.phase1_duration_min << ","
                 << sc.phase2_duration_min << ","
                 << sc.phase1_loss_ml << ","
                 << sc.phase2_loss_ml << ","
                 << (sc.is_valid ? 1 : 0) << "\n";
    }
    
    manifest.close();
}

} // namespace Objective2
