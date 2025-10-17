/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#define _USE_MATH_DEFINES
#include <cmath>
#include "Objective3Config.h"
#include <random>
#include <algorithm>
#include <fstream>
#include <numeric>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace Objective3 {

std::vector<ParameterInfo> GetParameterInfo() {
    return {
        ParameterInfo(Parameter::HeartRate, "HeartRate", "Baseline heart rate variation"),
        ParameterInfo(Parameter::StrokeVolume, "StrokeVolume", "Ventricular contractility/filling"),
        ParameterInfo(Parameter::SystemicResistance, "SystemicResistance", "Total peripheral resistance"),
        ParameterInfo(Parameter::SystemicCompliance, "SystemicCompliance", "Arterial elasticity/stiffness"),
        ParameterInfo(Parameter::VenousCompliance, "VenousCompliance", "Venous capacitance"),
        ParameterInfo(Parameter::VenousResistance, "VenousResistance", "Venous return dynamics"),
        ParameterInfo(Parameter::ArterialCompliance, "ArterialCompliance", "Large vessel distensibility"),
        ParameterInfo(Parameter::ArterialResistance, "ArterialResistance", "Arterial resistance contribution"),
        ParameterInfo(Parameter::PulmonaryCompliance, "PulmonaryCompliance", "RV afterload effects"),
        ParameterInfo(Parameter::PulmonaryResistance, "PulmonaryResistance", "Pulmonary vascular pressure")
    };
}

std::string GetParameterName(Parameter param) {
    auto params = GetParameterInfo();
    return params[static_cast<int>(param)].name;
}

std::vector<eFASTSample> GenerateeFASTSamples() {
    std::vector<eFASTSample> samples;
    std::mt19937 rng(RANDOM_SEED);
    std::uniform_real_distribution<double> dist(PARAM_MIN, PARAM_MAX);
    
    // For eFAST, we use a search curve through parameter space
    // Simplified implementation: stratified sampling with frequency encoding
    const double omega_max = (NUM_SAMPLES - 1.0) / 2.0;
    
    for (int i = 0; i < NUM_SAMPLES; ++i) {
        eFASTSample sample;
        sample.sample_id = i + 1;
        
        // Generate parameter values using eFAST frequency assignment
        for (int p = 0; p < NUM_PARAMETERS; ++p) {
            Parameter param = static_cast<Parameter>(p);
            
            // Assign different frequencies to different parameters
            int omega_i = (p + 1) * 4;  // Frequency for parameter i
            double phase = 2.0 * M_PI * i / NUM_SAMPLES;
            
            // Transform using search curve
            double s = std::sin(omega_i * phase);
            
            // Map from [-1,1] to [PARAM_MIN, PARAM_MAX]
            double value = PARAM_MIN + (s + 1.0) / 2.0 * (PARAM_MAX - PARAM_MIN);
            
            sample.parameter_values[param] = value;
        }
        
        samples.push_back(sample);
    }
    
    return samples;
}

std::vector<SobolIndices> CalculateSobolIndices(
    const std::vector<double>& outputs,
    const std::vector<eFASTSample>& samples)
{
    std::vector<SobolIndices> indices;
    
    if (outputs.size() != samples.size()) {
        return indices;  // Error: size mismatch
    }
    
    // Calculate mean and variance of outputs
    double mean = std::accumulate(outputs.begin(), outputs.end(), 0.0) / outputs.size();
    
    double variance = 0.0;
    for (double val : outputs) {
        variance += (val - mean) * (val - mean);
    }
    variance /= outputs.size();
    
    if (variance < 1e-10) {
        // No variance - all parameters have zero sensitivity
        for (int p = 0; p < NUM_PARAMETERS; ++p) {
            SobolIndices idx;
            idx.parameter = static_cast<Parameter>(p);
            idx.first_order = 0.0;
            idx.total_order = 0.0;
            indices.push_back(idx);
        }
        return indices;
    }
    
    // Perform Fourier analysis for each parameter
    for (int p = 0; p < NUM_PARAMETERS; ++p) {
        SobolIndices idx;
        idx.parameter = static_cast<Parameter>(p);
        
        int omega_i = (p + 1) * 4;
        
        // Calculate Fourier coefficients at frequency omega_i
        double A = 0.0, B = 0.0;
        for (size_t i = 0; i < outputs.size(); ++i) {
            double phase = 2.0 * M_PI * i / NUM_SAMPLES;
            A += outputs[i] * std::cos(omega_i * phase);
            B += outputs[i] * std::sin(omega_i * phase);
        }
        A *= (2.0 / NUM_SAMPLES);
        B *= (2.0 / NUM_SAMPLES);
        
        // First-order index (main effect)
        double V_i = (A * A + B * B) / 2.0;
        idx.first_order = V_i / variance;
        
        // Total-order index (main + interactions)
        // Sum power at all frequencies except omega_i
        double V_total = variance;
        double V_not_i = variance - V_i;
        idx.total_order = 1.0 - (V_not_i / variance);
        
        // Clamp to [0,1]
        idx.first_order = std::max(0.0, std::min(1.0, idx.first_order));
        idx.total_order = std::max(0.0, std::min(1.0, idx.total_order));
        
        indices.push_back(idx);
    }
    
    return indices;
}

void BootstrapConfidenceIntervals(
    std::vector<SobolIndices>& indices,
    const std::vector<double>& outputs,
    const std::vector<eFASTSample>& samples)
{
    std::mt19937 rng(RANDOM_SEED + 1);
    std::uniform_int_distribution<int> dist(0, outputs.size() - 1);
    
    // Bootstrap matrices to store resampled indices
    std::vector<std::vector<double>> first_order_bootstrap(NUM_PARAMETERS);
    std::vector<std::vector<double>> total_order_bootstrap(NUM_PARAMETERS);
    
    for (int boot = 0; boot < NUM_BOOTSTRAP; ++boot) {
        // Resample with replacement
        std::vector<double> resampled_outputs;
        std::vector<eFASTSample> resampled_samples;
        
        for (size_t i = 0; i < outputs.size(); ++i) {
            int idx = dist(rng);
            resampled_outputs.push_back(outputs[idx]);
            resampled_samples.push_back(samples[idx]);
        }
        
        // Calculate Sobol indices on resampled data
        auto boot_indices = CalculateSobolIndices(resampled_outputs, resampled_samples);
        
        for (int p = 0; p < NUM_PARAMETERS; ++p) {
            first_order_bootstrap[p].push_back(boot_indices[p].first_order);
            total_order_bootstrap[p].push_back(boot_indices[p].total_order);
        }
    }
    
    // Calculate 95% confidence intervals (2.5th and 97.5th percentiles)
    for (int p = 0; p < NUM_PARAMETERS; ++p) {
        std::sort(first_order_bootstrap[p].begin(), first_order_bootstrap[p].end());
        std::sort(total_order_bootstrap[p].begin(), total_order_bootstrap[p].end());
        
        int lower_idx = static_cast<int>(NUM_BOOTSTRAP * 0.025);
        int upper_idx = static_cast<int>(NUM_BOOTSTRAP * 0.975);
        
        indices[p].first_order_ci_low = first_order_bootstrap[p][lower_idx];
        indices[p].first_order_ci_high = first_order_bootstrap[p][upper_idx];
        indices[p].total_order_ci_low = total_order_bootstrap[p][lower_idx];
        indices[p].total_order_ci_high = total_order_bootstrap[p][upper_idx];
    }
}

void SaveSensitivityResults(
    const std::vector<SobolIndices>& indices,
    const std::string& output_name,
    double time_point_s,
    const std::string& filepath)
{
    std::ofstream file(filepath, std::ios::app);
    
    // Write header if file is empty/new
    file.seekp(0, std::ios::end);
    if (file.tellp() == 0) {
        file << "OutputVariable,TimePoint_s,TimePoint_min,Parameter,"
             << "FirstOrderIndex,FirstOrder_CI_Low,FirstOrder_CI_High,"
             << "TotalOrderIndex,TotalOrder_CI_Low,TotalOrder_CI_High\n";
    }
    
    for (const auto& idx : indices) {
        file << output_name << ","
             << time_point_s << ","
             << (time_point_s / 60.0) << ","
             << GetParameterName(idx.parameter) << ","
             << idx.first_order << ","
             << idx.first_order_ci_low << ","
             << idx.first_order_ci_high << ","
             << idx.total_order << ","
             << idx.total_order_ci_low << ","
             << idx.total_order_ci_high << "\n";
    }
    
    file.close();
}

void SaveSampleManifest(
    const std::vector<eFASTSample>& samples,
    const std::string& filepath)
{
    std::ofstream file(filepath);
    
    // Write header
    file << "SampleID";
    for (int p = 0; p < NUM_PARAMETERS; ++p) {
        file << "," << GetParameterName(static_cast<Parameter>(p));
    }
    file << "\n";
    
    // Write data
    for (const auto& sample : samples) {
        file << sample.sample_id;
        for (int p = 0; p < NUM_PARAMETERS; ++p) {
            Parameter param = static_cast<Parameter>(p);
            file << "," << sample.parameter_values.at(param);
        }
        file << "\n";
    }
    
    file.close();
}

} // namespace Objective3
