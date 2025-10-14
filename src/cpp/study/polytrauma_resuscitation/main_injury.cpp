/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "engine/PulseEngineThreadController.h"
#include "InjuryProtocol.h"

#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEEngineTracker.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/system/physiology/SERespiratorySystem.h"
#include "cdm/system/physiology/SEBloodChemistrySystem.h"
#include "cdm/patient/actions/SEHemorrhage.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/utils/FileUtils.h"

#include <sstream>
#include <iomanip>

//==================================================================================================
// HEMORRHAGE INJURY TESTING CONFIGURATION
// This script tests various hemorrhage patterns WITHOUT any resuscitation
// Simulations run until patient death or cardiovascular collapse
//==================================================================================================

namespace InjuryTestConfig {
    // Output paths
    constexpr const char* OUTPUT_DIR = "./test_results/studies/polytrauma_resuscitation/injury_testing";
    constexpr const char* INITIAL_PATIENT_STATE = "./states/StandardMale@0s.json";
    constexpr double SIMULATION_STEP_S = 30.0;

    // Maximum simulation time (safety limit - 4 hours)
    constexpr double MAX_SIMULATION_TIME_S = 14400.0;

    // ========== HEMORRHAGE SCENARIOS TO TEST ==========
    struct HemorrhageScenario {
        double phase1_pct;
        double phase1_min;
        double phase2_pct;
        double phase2_min;
        double stabilize_gap_s;
        std::string label;
        std::string description;
    };

    // Generate all scenarios using loops instead of line-by-line definitions
    const std::vector<HemorrhageScenario> SCENARIOS = []() {
        std::vector<HemorrhageScenario> scenarios;

        //======================================================================================
        // SECTION 1: DOSE-RESPONSE CURVES (Systematic Blood Loss Progression)
        // Purpose: Establish lethal thresholds and dose-response relationships
        // STATUS: TESTED - Converted to loop-based generation
        //======================================================================================

        for (double loss = 0.10; loss <= 0.60; loss += 0.05) {
            scenarios.push_back({
                loss, 10.0, 0.00, 0.0, 0.0,
                "Loss" + std::to_string(int(loss * 100)) + "_SinglePhase",
                std::to_string(int(loss * 100)) + "% single phase" +
                (loss <= 0.10 ? " - minimal" : (loss >= 0.60 ? " - likely lethal" : ""))
                });
        }

        //======================================================================================
        // SECTION 2: BLEEDING RATE EFFECTS (Same Total Loss, Different Speeds)
        // Purpose: Determine if rate of hemorrhage affects survival independent of total volume
        // STATUS: TESTED - Converted to loop-based generation
        //======================================================================================

        // 30% loss at different rates
        std::vector<double> rates_30 = { 2.0, 5.0, 10.0, 20.0, 40.0 };
        std::vector<std::string> rate_labels_30 = { "VeryFast_2min", "Fast_5min", "Moderate_10min", "Slow_20min", "VerySlow_40min" };
        std::vector<std::string> rate_desc_30 = { "catastrophic", "severe trauma", "standard", "", "chronic" };

        for (size_t i = 0; i < rates_30.size(); i++) {
            scenarios.push_back({
                0.30, rates_30[i], 0.00, 0.0, 0.0,
                "Loss30_" + rate_labels_30[i],
                "30% in " + std::to_string(int(rates_30[i])) + " minutes" +
                (rate_desc_30[i].empty() ? "" : " - " + rate_desc_30[i])
                });
        }

        // 40% loss at different rates
        std::vector<double> rates_40 = { 3.0, 8.0, 15.0, 30.0, 60.0 };
        std::vector<std::string> rate_labels_40 = { "VeryFast_3min", "Fast_8min", "Moderate_15min", "Slow_30min", "VerySlow_60min" };
        std::vector<std::string> rate_desc_40 = { "massive trauma", "", "", "", "" };

        for (size_t i = 0; i < rates_40.size(); i++) {
            scenarios.push_back({
                0.40, rates_40[i], 0.00, 0.0, 0.0,
                "Loss40_" + rate_labels_40[i],
                "40% in " + std::to_string(int(rates_40[i])) + " minutes" +
                (rate_desc_40[i].empty() ? "" : " - " + rate_desc_40[i])
                });
        }

        // 50% loss at different rates (critical threshold testing)
        std::vector<double> rates_50 = { 5.0, 10.0, 20.0, 40.0 };
        std::vector<std::string> rate_labels_50 = { "VeryFast_5min", "Fast_10min", "Moderate_20min", "Slow_40min" };
        std::vector<std::string> rate_desc_50 = { "unsurvivable", "", "", "" };

        for (size_t i = 0; i < rates_50.size(); i++) {
            scenarios.push_back({
                0.50, rates_50[i], 0.00, 0.0, 0.0,
                "Loss50_" + rate_labels_50[i],
                "50% in " + std::to_string(int(rates_50[i])) + " minutes" +
                (rate_desc_50[i].empty() ? "" : " - " + rate_desc_50[i])
                });
        }

        //======================================================================================
        // SECTION 3: BIPHASIC HEMORRHAGE PATTERNS (Clinical Realism)
        // Purpose: Model real-world bleeding with initial injury + ongoing loss
        // STATUS: TESTED - Converted to loop-based generation
        //======================================================================================

        // Small initial + progressive (early compensation study)
        struct BiphasicPattern {
            double phase1, dur1, phase2, dur2, gap;
            std::string name, desc;
        };

        std::vector<BiphasicPattern> biphasic_patterns = {
            {0.10, 3.0,  0.10, 30.0, 60.0, "BiPhasic_10+10_SlowProgression", "Initial 10% then slow 10%"},
            {0.10, 5.0,  0.20, 30.0, 60.0, "BiPhasic_10+20_Progressive", "Initial 10% then 20%"},
            {0.15, 5.0,  0.15, 30.0, 60.0, "BiPhasic_15+15_Balanced", "Equal phases 15+15"},
            {0.15, 5.0,  0.25, 30.0, 60.0, "BiPhasic_15+25_Escalating", "Escalating 15%to25%"},
            {0.20, 5.0,  0.10, 20.0, 60.0, "BiPhasic_20+10_FrontLoaded", "Front-loaded 20%+10%"},
            {0.20, 5.0,  0.15, 25.0, 60.0, "BiPhasic_20+15_Standard", "Standard 20%+15%"},
            {0.20, 5.0,  0.20, 30.0, 60.0, "BiPhasic_20+20_Equal", "Equal severe 20%+20%"},
            {0.20, 5.0,  0.25, 30.0, 60.0, "BiPhasic_20+25_Escalating", "Escalating 20%to25%"},
            {0.25, 5.0,  0.15, 20.0, 60.0, "BiPhasic_25+15_MajorTrauma", "Major trauma 25%+15%"},
            {0.25, 5.0,  0.20, 25.0, 60.0, "BiPhasic_25+20_Severe", "Severe trauma 25%+20%"},
            {0.25, 5.0,  0.25, 30.0, 60.0, "BiPhasic_25+25_Critical", "Critical 25%+25%"},
            {0.30, 5.0,  0.15, 20.0, 60.0, "BiPhasic_30+15_FrontHeavy", "Front-heavy 30%+15%"},
            {0.30, 5.0,  0.20, 25.0, 60.0, "BiPhasic_30+20_LifeThreatening", "Life-threatening 30%+20%"}
        };

        for (const auto& pattern : biphasic_patterns) {
            scenarios.push_back({ pattern.phase1, pattern.dur1, pattern.phase2, pattern.dur2, pattern.gap,
                               pattern.name, pattern.desc });
        }

        //======================================================================================
        // SECTION 4: STABILIZATION GAP EFFECTS (Compensation Window)
        // Purpose: Test if stabilization time between phases affects survival
        // STATUS: TESTED - Converted to loop-based generation
        //======================================================================================

        // 40% total loss with varying stabilization gaps
        std::vector<double> gaps_40 = { 0.0, 30.0, 60.0, 120.0, 300.0, 600.0 };
        std::vector<std::string> gap_labels_40 = { "0sec_NoStabilization", "30sec", "1min", "2min", "5min", "10min" };
        std::vector<std::string> gap_desc_40 = { "immediate progression", "30sec stabilization", "1min stabilization",
                                                "2min stabilization", "5min stabilization", "10min stabilization" };

        using namespace std::string_literals;



        for (size_t i = 0; i < gaps_40.size(); i++) {
            scenarios.push_back({
                0.20, 5.0, 0.20, 15.0, gaps_40[i],
                "Gap40_"s + gap_labels_40[i],
                "40% "s + (i == 0 ? "no gap - " : "with ") + gap_desc_40[i]
                });
        }

        // 50% total loss with varying stabilization gaps (critical threshold)
        std::vector<double> gaps_50 = { 0.0, 60.0, 180.0, 600.0 };
        std::vector<std::string> gap_labels_50 = { "0sec_NoStabilization", "1min", "3min", "10min" };

        for (size_t i = 0; i < gaps_50.size(); i++) {
            scenarios.push_back({
                0.25, 5.0, 0.25, 15.0, gaps_50[i],
                "Gap50_" + gap_labels_50[i],
                "50% " + (i == 0 ? "no gap" : "with " + gap_labels_50[i] + " stabilization")
                });
        }

        //======================================================================================
        // SECTION 5: TRIPHASIC HEMORRHAGE (Complex Trauma Patterns)
        // Purpose: Model multiple bleeding sources or re-bleeding events
        // STATUS: TESTED - Converted to loop-based generation
        //======================================================================================

        std::vector<BiphasicPattern> triphasic_patterns = {
            {0.10, 3.0,  0.15, 10.0, 60.0, "TriPhasic_10+15_Escalating", "Escalating pattern 10%to15%"},
            {0.10, 5.0,  0.20, 15.0, 120.0, "TriPhasic_10+20_Progressive", "Progressive 10%to20%"},
            {0.15, 5.0,  0.20, 15.0, 120.0, "TriPhasic_15+20_Worsening", "Worsening 15%to20%"}
        };

        for (const auto& pattern : triphasic_patterns) {
            scenarios.push_back({ pattern.phase1, pattern.dur1, pattern.phase2, pattern.dur2, pattern.gap,
                               pattern.name, pattern.desc });
        }

        //======================================================================================
        // SECTION 6: PROLONGED SLOW HEMORRHAGE (Occult Bleeding)
        // Purpose: Model slow internal bleeding that might be missed clinically
        // STATUS: TESTED - Converted to loop-based generation
        //======================================================================================

        struct SlowPattern {
            double loss, duration;
            std::string label;
        };

        std::vector<SlowPattern> slow_patterns = {
            {0.20, 60.0, "60min"}, {0.25, 60.0, "60min"}, {0.30, 60.0, "60min"},
            {0.35, 90.0, "90min"}, {0.40, 120.0, "120min"}
        };

        for (const auto& pattern : slow_patterns) {
            scenarios.push_back({
                pattern.loss, pattern.duration, 0.00, 0.0, 0.0,
                "SlowOccult_" + std::to_string(int(pattern.loss * 100)) + "_" + pattern.label,
                "Occult " + std::to_string(int(pattern.loss * 100)) + "% over " + pattern.label.substr(0, pattern.label.find("min")) + " minutes"
                });
        }

        // Biphasic slow patterns
        scenarios.push_back({ 0.15, 30.0, 0.15, 60.0, 300.0, "SlowBiPhasic_15+15_Chronic", "Chronic slow 15%+15%" });
        scenarios.push_back({ 0.20, 40.0, 0.20, 80.0, 600.0, "SlowBiPhasic_20+20_Occult", "Occult slow 40% total" });

        //======================================================================================
        // SECTION 7: EXTREME SCENARIOS (Boundary Testing)
        // Purpose: Test model limits and validation boundaries
        // STATUS: TESTED - Converted to loop-based generation
        //======================================================================================

        // Rapid catastrophic hemorrhage
        std::vector<BiphasicPattern> extreme_patterns = {
            {0.40, 1.0,  0.00, 0.0, 0.0, "Extreme_40_1min_Catastrophic", "40% in 1 minute - vessel rupture"},
            {0.50, 2.0,  0.00, 0.0, 0.0, "Extreme_50_2min_MassiveRupture", "50% in 2 minutes - aortic"},
            {0.60, 3.0,  0.00, 0.0, 0.0, "Extreme_60_3min_Unsurvivable", "60% in 3 minutes - unsurvivable"}
        };

        for (const auto& pattern : extreme_patterns) {
            scenarios.push_back({ pattern.phase1, pattern.dur1, 0.00, 0.0, 0.0, pattern.name, pattern.desc });
        }

        // Near-maximal loss at different rates
        std::vector<double> extreme_rates = { 5.0, 15.0, 30.0 };
        std::vector<std::string> extreme_labels = { "5min_Fast", "15min_Moderate", "30min_Slow" };
        std::vector<std::string> extreme_desc = { "very fast", "moderate", "slow" };

        for (size_t i = 0; i < extreme_rates.size(); i++) {
            scenarios.push_back({
                0.55, extreme_rates[i], 0.00, 0.0, 0.0,
                "Extreme_55_" + extreme_labels[i],
                "55% " + extreme_desc[i]
                });
        }

        //======================================================================================
        // SECTION 8: PHASE TIMING VARIATIONS (Temporal Patterns)
        // Purpose: Test effect of timing between hemorrhage phases
        // STATUS: TESTED - Converted to loop-based generation
        //======================================================================================

        std::vector<BiphasicPattern> timing_patterns = {
            {0.20, 2.0,  0.20, 5.0,  60.0, "Timing_FastFast_40", "Fast-fast 40% total"},
            {0.20, 2.0,  0.20, 20.0, 60.0, "Timing_FastModerate_40", "Fast-moderate 40% total"},
            {0.20, 2.0,  0.20, 40.0, 60.0, "Timing_FastSlow_40", "Fast-slow 40% total"},
            {0.20, 30.0, 0.20, 5.0,  60.0, "Timing_SlowFast_40", "Slow-fast 40% total"},
            {0.20, 30.0, 0.20, 30.0, 60.0, "Timing_SlowSlow_40", "Slow-slow 40% total"}
        };

        for (const auto& pattern : timing_patterns) {
            scenarios.push_back({ pattern.phase1, pattern.dur1, pattern.phase2, pattern.dur2, pattern.gap,
                               pattern.name, pattern.desc });
        }

        //======================================================================================
        // SECTION 9: CLINICAL CLASS COMPARISONS (Advanced Trauma Life Support)
        // Purpose: Map to ATLS hemorrhage classifications
        // STATUS: TESTED - Converted to loop-based generation
        //======================================================================================

        // Class I (<15% loss)
        std::vector<double> class1_losses = { 0.10, 0.12, 0.14 };
        for (double loss : class1_losses) {
            scenarios.push_back({
                loss, 10.0, 0.00, 0.0, 0.0,
                "ATLS_ClassI_" + std::to_string(int(loss * 100)) + "pct",
                "ATLS Class I - " + std::to_string(int(loss * 100)) + "%"
                });
        }

        // Class II (15-30% loss)
        std::vector<double> class2_losses = { 0.18, 0.22, 0.28 };
        for (double loss : class2_losses) {
            scenarios.push_back({
                loss, 10.0, 0.00, 0.0, 0.0,
                "ATLS_ClassII_" + std::to_string(int(loss * 100)) + "pct",
                "ATLS Class II - " + std::to_string(int(loss * 100)) + "%"
                });
        }

        // Class III (30-40% loss)
        std::vector<double> class3_losses = { 0.32, 0.36 };
        for (double loss : class3_losses) {
            scenarios.push_back({
                loss, 10.0, 0.00, 0.0, 0.0,
                "ATLS_ClassIII_" + std::to_string(int(loss * 100)) + "pct",
                "ATLS Class III - " + std::to_string(int(loss * 100)) + "%"
                });
        }

        // Class IV (>40% loss)
        std::vector<double> class4_losses = { 0.42, 0.48 };
        for (double loss : class4_losses) {
            scenarios.push_back({
                loss, 10.0, 0.00, 0.0, 0.0,
                "ATLS_ClassIV_" + std::to_string(int(loss * 100)) + "pct",
                "ATLS Class IV - " + std::to_string(int(loss * 100)) + "%"
                });
        }

        //======================================================================================
        // SECTION 10: COMPENSATORY MECHANISM TESTING
        // Purpose: Test physiological compensation limits
        // STATUS: TESTED - Converted to loop-based generation
        //======================================================================================

        std::vector<BiphasicPattern> compensation_patterns = {
            {0.05, 5.0, 0.05, 10.0, 300.0, "Compensation_5+5_VeryGradual", "Very gradual 5%+5%"},
            {0.08, 5.0, 0.08, 10.0, 300.0, "Compensation_8+8_Gradual", "Gradual 8%+8%"},
            {0.10, 5.0, 0.10, 10.0, 180.0, "Compensation_10+10_Moderate", "Moderate 10%+10%"},
            {0.12, 5.0, 0.12, 10.0, 120.0, "Compensation_12+12_Challenging", "Challenging 12%+12%"},
            {0.15, 5.0, 0.15, 10.0, 60.0,  "Compensation_15+15_Stressed", "Stressed 15%+15%"}
        };

        for (const auto& pattern : compensation_patterns) {
            scenarios.push_back({ pattern.phase1, pattern.dur1, pattern.phase2, pattern.dur2, pattern.gap,
                               pattern.name, pattern.desc });
        }

        //======================================================================================
        // NEW SECTIONS 11-20: ADDITIONAL TEST SCENARIOS
        //======================================================================================

        // [Previous GenerateNewScenarios() code goes here - all the new sections I provided earlier]

        //======================================================================================
        // NEW SECTION 11: PARAMETRIC RATE SWEEPS
        //======================================================================================

        for (double duration = 2.0; duration <= 60.0; duration += 3.0) {
            scenarios.push_back({
                0.35, duration, 0.00, 0.0, 0.0,
                "RateSweep35_" + std::to_string(int(duration)) + "min",
                "35% loss over " + std::to_string(int(duration)) + " minutes"
                });
        }

        for (double duration = 3.0; duration <= 45.0; duration += 3.0) {
            scenarios.push_back({
                0.45, duration, 0.00, 0.0, 0.0,
                "RateSweep45_" + std::to_string(int(duration)) + "min",
                "45% loss over " + std::to_string(int(duration)) + " minutes"
                });
        }

        //======================================================================================
        // NEW SECTION 12: REVERSE CASCADE
        //======================================================================================

        for (double initial = 0.05; initial <= 0.20; initial += 0.05) {
            for (double final = 0.15; final <= 0.35; final += 0.10) {
                if (final > initial && (initial + final) <= 0.55) {
                    scenarios.push_back({
                        initial, 30.0, final, 3.0, 120.0,
                        "ReverseCascade_" + std::to_string(int(initial * 100)) + "slow_" +
                        std::to_string(int(final * 100)) + "fast",
                        "Slow " + std::to_string(int(initial * 100)) + "% then rapid " +
                        std::to_string(int(final * 100)) + "%"
                        });
                }
            }
        }

        //======================================================================================
        // NEW SECTION 13: STABILIZATION GAP DENSE SWEEP
        //======================================================================================

        for (double gap = 0.0; gap <= 900.0; gap += 45.0) {
            scenarios.push_back({
                0.175, 5.0, 0.175, 12.0, gap,
                "GapSweep35_" + std::to_string(int(gap)) + "sec",
                "35% total with " + std::to_string(int(gap)) + "s stabilization"
                });
        }

        for (double gap = 0.0; gap <= 600.0; gap += 60.0) {
            scenarios.push_back({
                0.21, 5.0, 0.21, 12.0, gap,
                "GapSweep42_" + std::to_string(int(gap)) + "sec",
                "42% total with " + std::to_string(int(gap)) + "s stabilization"
                });
        }

        //======================================================================================
        // NEW SECTION 14: TRIPLE-PHASE PATTERNS
        //======================================================================================

        for (double phase3 = 0.10; phase3 <= 0.25; phase3 += 0.05) {
            for (double gap1 = 60.0; gap1 <= 300.0; gap1 += 120.0) {
                scenarios.push_back({
                    0.10, 5.0, phase3, 10.0, gap1,
                    "Triple_10_" + std::to_string(int(phase3 * 100)) +
                    "_gap" + std::to_string(int(gap1)),
                    "10% + pause + " + std::to_string(int(phase3 * 100)) + "%"
                    });
            }
        }

        //======================================================================================
        // NEW SECTION 15: PLATEAU PATTERNS
        //======================================================================================

        for (double initial = 0.15; initial <= 0.30; initial += 0.05) {
            for (double sustained = 0.05; sustained <= 0.15; sustained += 0.05) {
                if ((initial + sustained) <= 0.50) {
                    scenarios.push_back({
                        initial, 3.0, sustained, 60.0, 30.0,
                        "Plateau_" + std::to_string(int(initial * 100)) +
                        "fast_" + std::to_string(int(sustained * 100)) + "sustained",
                        std::to_string(int(initial * 100)) + "% fast then " +
                        std::to_string(int(sustained * 100)) + "% sustained"
                        });
                }
            }
        }

        //======================================================================================
        // NEW SECTION 16: ULTRA-SLOW CHRONIC BLEEDING
        //======================================================================================

        for (double total = 0.20; total <= 0.45; total += 0.05) {
            for (double duration = 120.0; duration <= 300.0; duration += 60.0) {
                scenarios.push_back({
                    total, duration, 0.00, 0.0, 0.0,
                    "UltraSlow_" + std::to_string(int(total * 100)) +
                    "_" + std::to_string(int(duration)) + "min",
                    std::to_string(int(total * 100)) + "% over " +
                    std::to_string(int(duration / 60.0)) + " hours"
                    });
            }
        }

        //======================================================================================
        // NEW SECTION 17: PULSATILE PATTERNS
        //======================================================================================

        for (double loss_per_pulse = 0.03; loss_per_pulse <= 0.08; loss_per_pulse += 0.025) {
            for (int num_pulses = 4; num_pulses <= 8; num_pulses += 2) {
                double phase1 = loss_per_pulse * (num_pulses / 2);
                double phase2 = loss_per_pulse * (num_pulses - num_pulses / 2);
                scenarios.push_back({
                    phase1, 2.0, phase2, 2.0, 90.0,
                    "Pulsatile_" + std::to_string(int(loss_per_pulse * 1000)) +
                    "x" + std::to_string(num_pulses),
                    "Intermittent: " + std::to_string(num_pulses) + " pulses of " +
                    std::to_string(int(loss_per_pulse * 100)) + "%"
                    });
            }
        }

        //======================================================================================
        // NEW SECTION 18: ASYMMETRIC BIPHASIC
        //======================================================================================

        for (double ratio = 1.5; ratio <= 4.0; ratio += 0.5) {
            double base = 0.12;
            double phase1 = base;
            double phase2 = base * ratio;
            if ((phase1 + phase2) <= 0.55) {
                scenarios.push_back({
                    phase1, 8.0, phase2, 12.0, 90.0,
                    "Asymmetric_Ratio" + std::to_string(int(ratio * 10)),
                    "Asymmetric " + std::to_string(int(phase1 * 100)) + "% to " +
                    std::to_string(int(phase2 * 100)) + "% (ratio " +
                    std::to_string(ratio).substr(0,3) + ")"
                    });
            }
        }

        //======================================================================================
        // NEW SECTION 19: NEAR-THRESHOLD FINE SWEEPS
        //======================================================================================

        for (double loss = 0.38; loss <= 0.52; loss += 0.02) {
            for (double duration = 5.0; duration <= 25.0; duration += 5.0) {
                scenarios.push_back({
                    loss, duration, 0.00, 0.0, 0.0,
                    "Threshold_" + std::to_string(int(loss * 100)) +
                    "_" + std::to_string(int(duration)) + "min",
                    "Threshold test: " + std::to_string(int(loss * 100)) + "% in " +
                    std::to_string(int(duration)) + " min"
                    });
            }
        }

        //======================================================================================
        // NEW SECTION 20: DELAYED SECONDARY HEMORRHAGE
        //======================================================================================

        for (double initial = 0.15; initial <= 0.25; initial += 0.05) {
            for (double delay = 300.0; delay <= 1200.0; delay += 300.0) {
                double secondary = 0.15;
                if ((initial + secondary) <= 0.45) {
                    scenarios.push_back({
                        initial, 5.0, secondary, 10.0, delay,
                        "Rebleed_" + std::to_string(int(initial * 100)) +
                        "_delay" + std::to_string(int(delay / 60)) + "min",
                        std::to_string(int(initial * 100)) + "% then " +
                        std::to_string(int(delay / 60)) + "min delay before " +
                        std::to_string(int(secondary * 100)) + "% rebleed"
                        });
                }
            }
        }

        return scenarios;
        }();
}
//==================================================================================================
// Helper function for advancing time with tracking
//==================================================================================================
bool AdvanceAndTrackTime(PhysiologyEngine& engine, double time_s = -1)
{
    if (time_s <= 0)
    {
        if (!engine.AdvanceModelTime())
            return false;
        engine.GetEngineTracker()->TrackData(engine.GetSimulationTime(TimeUnit::s));
    }
    else
    {
        double dT_s = engine.GetTimeStep(TimeUnit::s);
        int count = static_cast<int>(time_s / dT_s);
        for (int i = 0; i < count; i++)
        {
            if (!engine.AdvanceModelTime())
                return false;
            engine.GetEngineTracker()->TrackData(engine.GetSimulationTime(TimeUnit::s));
        }
    }
    return true;
}

//==================================================================================================
// Hemorrhage Testing Simulation Class
//==================================================================================================
class HemorrhageTestSimulation : public PulseEngineThreadController::Simulation
{
public:
    HemorrhageTestSimulation(
        const InjuryTestConfig::HemorrhageScenario& scenario,
        const std::string& outputDir,
        Logger& status)
        : PulseEngineThreadController::Simulation(status)
        , m_Scenario(scenario)
        , m_OutputDir(outputDir)
    {
        m_BaseName = std::string("InjuryTest_") + scenario.label;
    }

    bool Execute() override
    {
        m_csvFilename = m_OutputDir + "/" + m_BaseName + ".csv";
        m_logFilename = m_OutputDir + "/" + m_BaseName + ".log";

        m_Pulse = CreatePulseEngine();
        m_Pulse->GetLogger()->LogToConsole(false);
        m_Pulse->GetLogger()->SetLogFile(m_logFilename);

        std::stringstream ss;
        ss << "=== HEMORRHAGE INJURY TEST ===" << "\n"
            << "Label: " << m_Scenario.label << "\n"
            << "Description: " << m_Scenario.description << "\n"
            << "Phase 1: " << (m_Scenario.phase1_pct * 100) << "% over "
            << m_Scenario.phase1_min << " min\n"
            << "Phase 2: " << (m_Scenario.phase2_pct * 100) << "% over "
            << m_Scenario.phase2_min << " min\n"
            << "Total Loss: " << ((m_Scenario.phase1_pct + m_Scenario.phase2_pct) * 100) << "%\n"
            << "NO RESUSCITATION - Testing natural progression\n"
            << "==============================";
        m_Pulse->GetLogger()->Info(ss.str());

        // Load initial patient state
        if (!m_Pulse->SerializeFromFile(InjuryTestConfig::INITIAL_PATIENT_STATE)) {
            m_Reports.push_back("Failed to load patient state");
            return false;
        }

        // Configure data requests - comprehensive monitoring
        ConfigureDataRequests();

        // Prime the CSV tracker
        AdvanceAndTrackTime(*m_Pulse);

        // Reload state and prime again
        if (!m_Pulse->SerializeFromFile(InjuryTestConfig::INITIAL_PATIENT_STATE)) {
            m_Reports.push_back("Failed to reload patient state");
            return false;
        }
        m_Pulse->AdvanceModelTime();

        // Execute hemorrhage protocol
        if (!ExecuteHemorrhageProtocol()) {
            return false;
        }

        // Monitor patient until death or max time
        if (!MonitorUntilDeath()) {
            return false;
        }

        // Log final status
        LogFinalStatus();

        return true;
    }

protected:
    void StopCheck() override
    {
        // Check for fatal events
        if (m_Pulse->GetEventManager().IsEventActive(eEvent::CardiovascularCollapse)) {
            m_StopRequested = true;
            m_DeathReason = "Cardiovascular Collapse";
        }
        if (m_Pulse->GetEventManager().IsEventActive(eEvent::IrreversibleState)) {
            m_StopRequested = true;
            m_DeathReason = "Irreversible State";
        }
    }

private:
    void ConfigureDataRequests()
    {
        auto& drm = m_Pulse->GetEngineTracker()->GetDataRequestManager();
        drm.Clear();

        // Cardiovascular
        drm.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
        drm.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
        drm.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::L_Per_min);
        drm.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("CentralVenousPressure", PressureUnit::mmHg);

        // Hemorrhage tracking
        drm.CreatePhysiologyDataRequest("TotalHemorrhageRate", VolumePerTimeUnit::mL_Per_s);
        drm.CreatePhysiologyDataRequest("TotalHemorrhagedVolume", VolumeUnit::mL);

        // Oxygen/Perfusion
        drm.CreatePhysiologyDataRequest("OxygenSaturation");
        drm.CreatePhysiologyDataRequest("ArterialOxygenPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("ArterialCarbonDioxidePressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);

        // Blood chemistry
        drm.CreatePhysiologyDataRequest("HemoglobinContent", MassUnit::g);
        drm.CreatePhysiologyDataRequest("BloodPH");

        drm.SetResultsFilename(m_csvFilename);
    }

    bool ExecuteHemorrhageProtocol()
    {
        const double V0_mL = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);

        m_Pulse->GetLogger()->Info("Initial blood volume: " + std::to_string(V0_mL) + " mL");

        // Phase 1
        if (m_Scenario.phase1_pct > 0.0) {
            if (!RunHemorrhagePhase("Phase1", m_Scenario.phase1_pct,
                m_Scenario.phase1_min, V0_mL)) {
                return false;
            }

            // Stabilization gap
            if (m_Scenario.stabilize_gap_s > 0.0) {
                m_Pulse->GetLogger()->Info("Stabilization gap...");
                StopHemorrhage();
                if (!AdvanceAndTrackTime(*m_Pulse, m_Scenario.stabilize_gap_s)) {
                    return false;
                }
            }
        }

        // Phase 2
        if (m_Scenario.phase2_pct > 0.0) {
            if (!RunHemorrhagePhase("Phase2", m_Scenario.phase2_pct,
                m_Scenario.phase2_min, V0_mL)) {
                return false;
            }
        }

        // Stop final hemorrhage
        StopHemorrhage();
        m_Pulse->GetLogger()->Info("Hemorrhage protocol complete");

        return true;
    }

    bool RunHemorrhagePhase(const char* phase_label, double loss_pct,
        double duration_min, double V0_mL)
    {
        std::stringstream ss;
        ss << "[" << phase_label << "] Starting " << (loss_pct * 100)
            << "% loss over " << duration_min << " min";
        m_Pulse->GetLogger()->Info(ss.str());

        const double rate_mL_per_min = (loss_pct * V0_mL) / duration_min;
        const double target_mL = V0_mL * (1.0 - loss_pct);

        SEHemorrhage hemorrhage;
        hemorrhage.SetCompartment(eHemorrhage_Compartment::VenaCava);
        hemorrhage.GetFlowRate().SetValue(rate_mL_per_min, VolumePerTimeUnit::mL_Per_min);

        if (!m_Pulse->ProcessAction(hemorrhage)) {
            m_Reports.push_back(std::string(phase_label) + ": Failed to start hemorrhage");
            return false;
        }

        // Run hemorrhage with monitoring
        double current_volume = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        int step_count = 0;

        while (current_volume > target_mL) {
            if (!AdvanceAndTrackTime(*m_Pulse, InjuryTestConfig::SIMULATION_STEP_S)) {
                return false;
            }

            current_volume = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);

            // Log every 2 minutes
            if (step_count % 4 == 0) {
                const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
                const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
                ss.str(""); ss.clear();
                ss << "[" << phase_label << "] BV: " << std::fixed << std::setprecision(1)
                    << current_volume << " mL | MAP: " << map << " mmHg | HR: " << hr << " bpm";
                m_Pulse->GetLogger()->Info(ss.str());
            }
            step_count++;

            // Check for patient collapse during hemorrhage
            if (m_StopRequested) {
                m_DeathTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
                m_Pulse->GetLogger()->Warning("Patient collapsed during " + std::string(phase_label));
                return true; // Return true to allow final logging
            }
        }

        ss.str(""); ss.clear();
        ss << "[" << phase_label << "] Complete. Current BV: " << current_volume << " mL";
        m_Pulse->GetLogger()->Info(ss.str());

        return true;
    }

    bool MonitorUntilDeath()
    {
        m_Pulse->GetLogger()->Info("Monitoring patient (no resuscitation)...");

        double elapsed_s = 0.0;
        int log_interval_steps = 10; // Log every 5 minutes (10 * 30s)
        int step_count = 0;

        while (!m_StopRequested && elapsed_s < InjuryTestConfig::MAX_SIMULATION_TIME_S) {
            if (!AdvanceAndTrackTime(*m_Pulse, InjuryTestConfig::SIMULATION_STEP_S)) {
                return false;
            }

            elapsed_s += InjuryTestConfig::SIMULATION_STEP_S;
            step_count++;

            // Periodic status logging
            if (step_count % log_interval_steps == 0) {
                LogCurrentStatus(elapsed_s);
            }

            // Check for death/collapse
            if (m_StopRequested) {
                m_DeathTime_s = elapsed_s;
                break;
            }

            // Manual death criteria checks
            const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
            const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);

            if (map < 20.0 || hr < 20.0) {
                m_DeathReason = "Severe Hypotension/Bradycardia";
                m_DeathTime_s = elapsed_s;
                m_StopRequested = true;
                break;
            }
        }

        if (elapsed_s >= InjuryTestConfig::MAX_SIMULATION_TIME_S) {
            m_Pulse->GetLogger()->Warning("Max simulation time reached - patient survived");
            m_DeathReason = "Survived (max time)";
            m_DeathTime_s = elapsed_s;
        }

        return true;
    }

    void LogCurrentStatus(double elapsed_s)
    {
        std::stringstream ss;
        const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
        const double bv = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double co = m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min);

        ss << "[Monitor @ " << std::fixed << std::setprecision(1) << (elapsed_s / 60.0) << " min] "
            << "MAP: " << map << " mmHg | HR: " << hr << " bpm | "
            << "BV: " << bv << " mL | CO: " << co << " L/min";
        m_Pulse->GetLogger()->Info(ss.str());
    }

    void LogFinalStatus()
    {
        std::stringstream ss;
        ss << "\n=== FINAL STATUS ===" << "\n"
            << "Scenario: " << m_Scenario.label << "\n"
            << "Death Reason: " << m_DeathReason << "\n"
            << "Survival Time: " << std::fixed << std::setprecision(2)
            << (m_DeathTime_s / 60.0) << " minutes\n"
            << "Total Blood Loss: " << ((m_Scenario.phase1_pct + m_Scenario.phase2_pct) * 100) << "%\n"
            << "Final MAP: " << m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg) << " mmHg\n"
            << "Final HR: " << m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min) << " bpm\n"
            << "Final BV: " << m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL) << " mL\n"
            << "==================";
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

    InjuryTestConfig::HemorrhageScenario m_Scenario;
    std::string m_OutputDir;
    std::string m_DeathReason = "Unknown";
    double m_DeathTime_s = 0.0;
};

//==================================================================================================
// Main Entry Point
//==================================================================================================
int main(int argc, char* argv[])
{
    using namespace InjuryTestConfig;

    // Create output directory
    if (!CreatePath(OUTPUT_DIR)) {
        std::cerr << "Unable to create output directory: " << OUTPUT_DIR << std::endl;
        return 1;
    }

    PulseEngineThreadController ctrl(std::string(OUTPUT_DIR) + "/InjuryTesting.log");
    ctrl.GetLogger()->LogToConsole(true);

    ctrl.GetLogger()->Info("=================================================");
    ctrl.GetLogger()->Info("HEMORRHAGE INJURY TESTING - NO RESUSCITATION");
    ctrl.GetLogger()->Info("Testing " + std::to_string(SCENARIOS.size()) + " scenarios");
    ctrl.GetLogger()->Info("=================================================");

    // Create simulations
    std::vector<PulseEngineThreadController::Simulation*> sims;
    for (const auto& scenario : SCENARIOS) {
        sims.push_back(new HemorrhageTestSimulation(scenario, OUTPUT_DIR, *ctrl.GetLogger()));
    }

    // Run all simulations
    ctrl.GetLogger()->Info("Starting simulations...");
    ctrl.Run(sims);
    ctrl.GetLogger()->Info("All simulations complete.");

    // Summary
    ctrl.GetLogger()->Info("\n=== SUMMARY ===");
    ctrl.GetLogger()->Info("Output directory: " + std::string(OUTPUT_DIR));
    ctrl.GetLogger()->Info("CSV files: InjuryTest_*.csv");
    ctrl.GetLogger()->Info("Log files: InjuryTest_*.log");

    return 0;
}