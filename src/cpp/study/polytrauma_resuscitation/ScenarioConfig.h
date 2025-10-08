/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once

#include <string>
#include <vector>
class PhysiologyEngine;  // Forward declaration

//--------------------------------------------------------------------------------------------------
// Injury Configuration
//--------------------------------------------------------------------------------------------------
struct InjuryConfig {
  double phase1_loss_pct = 0.20;           // fraction of initial blood volume
  double phase1_duration_min = 10.0;
  double phase2_loss_pct = 0.20;
  double phase2_duration_min = 30.0;
  double stabilize_gap_s = 60.0;           // pause between phases
  double delay_before_resus_s = 1800.0;    // delay before treatment starts
  std::string compartment = "VenaCava";
};

//--------------------------------------------------------------------------------------------------
// Therapy Configurations
//--------------------------------------------------------------------------------------------------

// Simple bolus of a compound (e.g., Saline, WholeBlood, Ringers)
struct CompoundBolusConfig {
  std::string compound_name;
  double volume_mL;
  double duration_s;  // infusion time
  double at_time_s = 0.0;  // when to administer (relative to resuscitation start)
};

// Simple bolus of a substance (e.g., Epinephrine, Calcium)
struct SubstanceBolusConfig {
  std::string substance_name;
  double concentration_ug_per_mL;  // or mg_per_mL, specify unit below
  std::string concentration_unit = "ug_Per_mL";  // "ug_Per_mL", "mg_Per_mL"
  double volume_mL;
  double at_time_s = 0.0;
};

// Continuous infusion at fixed rate
struct FixedInfusionConfig {
  std::string substance_name;
  double concentration_mg_per_mL;
  double rate_mL_per_hr;
  double start_time_s = 0.0;
  double stop_time_s = -1.0;  // -1 means continue indefinitely
};

// MAP-based titrated drip (like your current NE drip)
struct TitratedDripConfig {
  bool enabled = true;
  std::string substance_name = "Norepinephrine";
  double bag_concentration_mg_per_mL = 1.0;
  
  // Dose parameters
  double max_dose_mcg_kg_min = 0.5;
  double step_up_mcg_kg_min = 0.05;
  double step_down_mcg_kg_min = 0.05;
  
  // MAP thresholds (mmHg)
  int emergency_threshold_mmHg = 30;
  int rescue_threshold_mmHg = 45;
  int hypotension_threshold_mmHg = 65;
  int hypertension_threshold_mmHg = 80;
  
  // Cooldown periods (seconds) per zone
  int cooldown_emergency_s = 30;
  int cooldown_rescue_s = 30;
  int cooldown_hypotension_s = 30;
  int cooldown_hypertension_s = 300;
  
  // Hypertension step-down parameters
  int hyper_check_period_s = 120;
  int hyper_checks_needed = 3;
};

// Conditional bolus triggered by MAP threshold
struct ConditionalBolusConfig {
  enum class TriggerType { MAP_BELOW, MAP_ABOVE, TIME_ELAPSED };
  enum class CompoundOrSubstance { COMPOUND, SUBSTANCE };
  
  TriggerType trigger_type = TriggerType::MAP_BELOW;
  double trigger_value = 0.0;  // MAP threshold (mmHg) or time (s)
  double sustain_duration_s = 0.0;  // how long condition must persist
  
  CompoundOrSubstance therapy_type = CompoundOrSubstance::COMPOUND;
  std::string therapy_name;  // compound or substance name
  double volume_mL = 0.0;
  double duration_s = 0.0;
  double concentration = 0.0;  // for substances only
  std::string concentration_unit = "ug_Per_mL";
  
  int max_administrations = 1;  // how many times can this trigger
  double cooldown_s = 300.0;    // minimum time between administrations
};

//--------------------------------------------------------------------------------------------------
// Complete Scenario Configuration
//--------------------------------------------------------------------------------------------------
struct ScenarioConfig {
  std::string name = "DefaultScenario";
  
  // Injury definition
  InjuryConfig injury;
  
  // Initial therapies (at t=0 of resuscitation)
  std::vector<CompoundBolusConfig> initial_compound_boluses;
  std::vector<SubstanceBolusConfig> initial_substance_boluses;
  
  // Ongoing therapies
  std::vector<FixedInfusionConfig> fixed_infusions;
  std::vector<TitratedDripConfig> titrated_drips;
  std::vector<ConditionalBolusConfig> conditional_boluses;
  
  // Simulation parameters
  int resuscitation_duration_hours = 2;
  int timestep_s = 30;
};
