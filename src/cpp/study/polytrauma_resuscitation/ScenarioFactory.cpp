/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "ScenarioFactory.h"

#include <sstream>
#include <iomanip>
#include <map>
#include <algorithm>

std::vector<ScenarioConfig> ScenarioFactory::GenerateFactorialScenarios(
  const std::vector<InjuryConfig>& injuries,
  const std::vector<std::vector<CompoundBolusConfig>>& fluid_protocols,
  const std::vector<TitratedDripConfig>& ne_protocols)
{
  std::vector<ScenarioConfig> scenarios;
  
  for (const auto& injury : injuries) {
    for (const auto& fluids : fluid_protocols) {
      for (const auto& ne : ne_protocols) {
        ScenarioConfig cfg;
        cfg.injury = injury;
        cfg.initial_compound_boluses = fluids;
        cfg.titrated_drips.push_back(ne);
        cfg.name = GenerateScenarioName(cfg);
        
        scenarios.push_back(cfg);
      }
    }
  }
  
  return scenarios;
}

std::vector<ScenarioConfig> ScenarioFactory::GenerateCustomScenarios(
  const std::vector<InjuryConfig>& injuries,
  const std::vector<std::vector<CompoundBolusConfig>>& fluids,
  const std::vector<std::vector<SubstanceBolusConfig>>& substances,
  const std::vector<TitratedDripConfig>& ne_drips,
  const std::vector<std::vector<ConditionalBolusConfig>>& conditional_boluses)
{
  std::vector<ScenarioConfig> scenarios;
  
  for (const auto& injury : injuries) {
    for (const auto& fluid_set : fluids) {
      for (const auto& substance_set : substances) {
        for (const auto& ne : ne_drips) {
          for (const auto& cond_set : conditional_boluses) {
            ScenarioConfig cfg;
            cfg.injury = injury;
            cfg.initial_compound_boluses = fluid_set;
            cfg.initial_substance_boluses = substance_set;
            cfg.titrated_drips.push_back(ne);
            cfg.conditional_boluses = cond_set;
            cfg.name = GenerateScenarioName(cfg);
            
            scenarios.push_back(cfg);
          }
        }
      }
    }
  }
  
  return scenarios;
}

std::string ScenarioFactory::GenerateScenarioName(const ScenarioConfig& cfg)
{
    std::stringstream ss;

    // ========== INJURY PATTERN ==========
    // Use total loss percentage
    const double total_loss = cfg.injury.phase1_loss_pct + cfg.injury.phase2_loss_pct;
    ss << "S" << static_cast<int>(total_loss * 100);

    // Add delay descriptor
    const int delay_min = static_cast<int>(cfg.injury.delay_before_resus_s / 60.0);
    ss << "_D" << delay_min;

    // ========== FLUID PROTOCOL ==========
    if (!cfg.initial_compound_boluses.empty()) {
        ss << "_";

        // Identify fluid composition
        std::map<std::string, double> fluid_composition;
        double total_fluid_mL = 0.0;

        for (const auto& bolus : cfg.initial_compound_boluses) {
            fluid_composition[bolus.compound_name] += bolus.volume_mL;
            total_fluid_mL += bolus.volume_mL;
        }

        // Create compact fluid descriptor
        bool first = true;
        for (const auto& [name, vol] : fluid_composition) {
            if (!first) ss << "+";
            first = false;

            // Abbreviate common names
            if (name == "Saline") ss << "NS";
            else if (name == "WholeBlood") ss << "WB";
            else if (name == "PlasmaLyte") ss << "PL";
            else if (name == "Ringers" || name == "LactatedRingers") ss << "LR";
            else ss << name.substr(0, 2);  // First 2 chars for unknown

            ss << static_cast<int>(vol);
        }

        // Add total volume for quick reference
        ss << "_T" << static_cast<int>(total_fluid_mL);
    }
    else {
        ss << "_NoFluid";
    }

    // ========== NE DRIP PARAMETERS ==========
    if (!cfg.titrated_drips.empty() && cfg.titrated_drips[0].enabled) {
        const auto& ne = cfg.titrated_drips[0];

        ss << "_NE";

        // Max dose (use integer if possible for cleaner names)
        if (std::fabs(ne.max_dose_mcg_kg_min - std::round(ne.max_dose_mcg_kg_min * 10) / 10.0) < 0.01) {
            ss << std::fixed << std::setprecision(1) << ne.max_dose_mcg_kg_min;
        }
        else {
            ss << std::fixed << std::setprecision(2) << ne.max_dose_mcg_kg_min;
        }

        // Step size
        ss << "s" << std::fixed << std::setprecision(2) << ne.step_up_mcg_kg_min;

        // Hypotension threshold
        ss << "t" << ne.hypotension_threshold_mmHg;
    }
    else {
        ss << "_NoNE";
    }

    // ========== ADDITIONAL SUBSTANCES ==========
    if (!cfg.initial_substance_boluses.empty()) {
        ss << "_Plus";
        for (const auto& sub : cfg.initial_substance_boluses) {
            ss << sub.substance_name.substr(0, 2);  // First 2 chars (e.g., "Ca" for Calcium)
        }
    }

    // ========== CONDITIONAL BOLUSES ==========
    if (!cfg.conditional_boluses.empty()) {
        ss << "_Cond" << cfg.conditional_boluses.size();
    }

    return ss.str();
}