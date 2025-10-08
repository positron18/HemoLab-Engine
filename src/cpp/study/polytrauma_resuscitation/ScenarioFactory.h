/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once

#include "ScenarioConfig.h"

#include <vector>
#include <memory>
#include <string>

//--------------------------------------------------------------------------------------------------
// ScenarioFactory - Generates factorial scenario combinations
//--------------------------------------------------------------------------------------------------
class ScenarioFactory {
public:
  // Generate all combinations from parameter grids
  static std::vector<ScenarioConfig> GenerateFactorialScenarios(
    const std::vector<InjuryConfig>& injuries,
    const std::vector<std::vector<CompoundBolusConfig>>& fluid_protocols,
    const std::vector<TitratedDripConfig>& ne_protocols
  );
  
  // Add more parameter dimensions as needed
  static std::vector<ScenarioConfig> GenerateCustomScenarios(
    const std::vector<InjuryConfig>& injuries,
    const std::vector<std::vector<CompoundBolusConfig>>& fluids,
    const std::vector<std::vector<SubstanceBolusConfig>>& substances,
    const std::vector<TitratedDripConfig>& ne_drips,
    const std::vector<std::vector<ConditionalBolusConfig>>& conditional_boluses
  );
  
  // Helper to create descriptive names
  static std::string GenerateScenarioName(const ScenarioConfig& cfg);
};
