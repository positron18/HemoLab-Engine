/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once

#include <vector>
#include <string>
#include <map>

//==================================================================================================
// OBJECTIVE 3: Biological Variability via Sensitivity Analysis (eFAST)
// Global sensitivity analysis of 10 cardiovascular parameters
//==================================================================================================

namespace Objective3 {

    // Configuration constants
    constexpr int NUM_SAMPLES = 4096;        // eFAST sample size
    constexpr int NUM_PARAMETERS = 10;       // Number of varied parameters
    constexpr int NUM_BOOTSTRAP = 500;       // Bootstrap iterations for CI
    constexpr unsigned int RANDOM_SEED = 123;
    
    // Fixed injury protocol (validation scenario: 40% total, bi-phasic)
    constexpr double PHASE1_LOSS_PCT = 0.20;
    constexpr double PHASE1_DURATION_MIN = 10.0;
    constexpr double PHASE2_LOSS_PCT = 0.20;
    constexpr double PHASE2_DURATION_MIN = 30.0;
    
    // Time points for time-varying sensitivity analysis (seconds post-hemorrhage)
    const std::vector<double> ANALYSIS_TIME_POINTS_S = {
        300.0,   // 5 min
        600.0,   // 10 min
        1200.0,  // 20 min
        1800.0,  // 30 min
        2700.0,  // 45 min
        3600.0,  // 60 min
        5400.0,  // 90 min
        7200.0   // 120 min
    };
    
    // Parameter variation ranges (multipliers around baseline)
    constexpr double PARAM_MIN = 0.70;  // 30% decrease
    constexpr double PARAM_MAX = 1.30;  // 30% increase
    
    // Parameter enumeration
    enum class Parameter {
        HeartRate = 0,
        StrokeVolume,
        SystemicResistance,
        SystemicCompliance,
        VenousCompliance,
        VenousResistance,
        ArterialCompliance,
        ArterialResistance,
        PulmonaryCompliance,
        PulmonaryResistance
    };
    
    // Parameter metadata
    struct ParameterInfo {
        Parameter id;
        std::string name;
        std::string description;
        double baseline_multiplier;
        
        ParameterInfo(Parameter p, std::string n, std::string d)
            : id(p), name(n), description(d), baseline_multiplier(1.0) {}
    };
    
    // Get parameter information
    std::vector<ParameterInfo> GetParameterInfo();
    std::string GetParameterName(Parameter param);
    
    // eFAST sample structure
    struct eFASTSample {
        int sample_id;
        std::map<Parameter, double> parameter_values;
        
        eFASTSample() : sample_id(0) {}
    };
    
    // Generate eFAST samples
    std::vector<eFASTSample> GenerateeFASTSamples();
    
    // Sobol indices structure
    struct SobolIndices {
        Parameter parameter;
        double first_order;         // Main effect
        double total_order;         // Main + interactions
        double first_order_ci_low;  // Bootstrap CI
        double first_order_ci_high;
        double total_order_ci_low;
        double total_order_ci_high;
        
        SobolIndices() : parameter(Parameter::HeartRate),
                        first_order(0), total_order(0),
                        first_order_ci_low(0), first_order_ci_high(0),
                        total_order_ci_low(0), total_order_ci_high(0) {}
    };
    
    // Calculate Sobol indices from simulation outputs
    std::vector<SobolIndices> CalculateSobolIndices(
        const std::vector<double>& outputs,
        const std::vector<eFASTSample>& samples
    );
    
    // Bootstrap confidence intervals
    void BootstrapConfidenceIntervals(
        std::vector<SobolIndices>& indices,
        const std::vector<double>& outputs,
        const std::vector<eFASTSample>& samples
    );
    
    // Save results
    void SaveSensitivityResults(
        const std::vector<SobolIndices>& indices,
        const std::string& output_name,
        double time_point_s,
        const std::string& filepath
    );
    
    // Save sample manifest
    void SaveSampleManifest(
        const std::vector<eFASTSample>& samples,
        const std::string& filepath
    );
}
