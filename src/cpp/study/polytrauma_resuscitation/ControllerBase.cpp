/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "engine/PulseEngineThreadController.h"
#include "ControllerBase.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTime.h"

#include <algorithm>
#include <cmath>

//--------------------------------------------------------------------------------------------------
// TitratedDripController Implementation
//--------------------------------------------------------------------------------------------------
TitratedDripController::TitratedDripController(const std::string& drip_id, const TitratedDripConfig& cfg)
  : m_DripID(drip_id)
  , m_Config(cfg)
{
}

void TitratedDripController::Initialize(PhysiologyEngine& pe, TherapyManager& tm)
{
  if (!m_Config.enabled) return;
  
  tm.InitializeTitratedDrip(m_DripID, m_Config);
  
  const double now_s = pe.GetSimulationTime(TimeUnit::s);
  m_GateUntil_s = now_s;
  m_NextHyperCheck_s = now_s + static_cast<double>(m_Config.hyper_check_period_s);
  m_HyperCounter = 0;
}

void TitratedDripController::Step(PhysiologyEngine& pe, TherapyManager& tm, double map_mmHg, double sim_time_s)
{
  if (!m_Config.enabled) return;

  if (!std::isfinite(map_mmHg) || map_mmHg < 0.0) {
      pe.GetLogger()->Warning("[TitratedDrip] Invalid MAP value: " + std::to_string(map_mmHg));
      return;
  }

  // Hypertension monitoring
  if (sim_time_s >= m_NextHyperCheck_s) {
    const bool above = (map_mmHg > m_Config.hypertension_threshold_mmHg);
    m_HyperCounter = above ? (m_HyperCounter + 1) : 0;
    
    const double overdue = sim_time_s - m_NextHyperCheck_s;
    const int n_periods = static_cast<int>(
      std::floor(overdue / static_cast<double>(m_Config.hyper_check_period_s))) + 1;
    m_NextHyperCheck_s += static_cast<double>(n_periods * m_Config.hyper_check_period_s);
  }
  
  const bool gate_open = (sim_time_s >= m_GateUntil_s);
  
  // Sustained hypertension: step down
  if (gate_open && m_HyperCounter >= m_Config.hyper_checks_needed) {
    const double current_dose = tm.GetTitratedDripDose(m_DripID);
    if (current_dose > 0.0) {
      const double new_dose = current_dose - m_Config.step_down_mcg_kg_min;
      if (tm.SetTitratedDripDose(m_DripID, new_dose)) {
        m_GateUntil_s = sim_time_s + static_cast<double>(CooldownForMode(MapMode::Hypertension));
        m_HyperCounter = 0;
        return;
      }
    }
  }
  
  // Classify current MAP
  const MapMode mode = ClassifyMAP(
    map_mmHg,
    m_Config.emergency_threshold_mmHg,
    m_Config.rescue_threshold_mmHg,
    m_Config.hypotension_threshold_mmHg,
    m_Config.hypertension_threshold_mmHg
  );
  
  // Normal: hold
  if (mode == MapMode::Normal) return;
  
  // Low pressure: titrate up
  if (mode == MapMode::Emergency || mode == MapMode::Rescue || mode == MapMode::Hypotension) {
    if (!gate_open) return;
    
    const double current_dose = tm.GetTitratedDripDose(m_DripID);
    
    if (current_dose <= 1e-6) {
      // Initialize drip if currently off
      const double init_dose = InitialDoseFromMAP(map_mmHg);
      if (tm.SetTitratedDripDose(m_DripID, init_dose)) {
        m_GateUntil_s = sim_time_s + static_cast<double>(CooldownForMode(mode));
        return;
      }
    } else {
      // Step up existing drip
      const double new_dose = current_dose + m_Config.step_up_mcg_kg_min;
      if (tm.SetTitratedDripDose(m_DripID, new_dose)) {
        m_GateUntil_s = sim_time_s + static_cast<double>(CooldownForMode(mode));
        return;
      }
    }
  }
}

double TitratedDripController::InitialDoseFromMAP(double map_mmHg)
{
  if (map_mmHg < m_Config.emergency_threshold_mmHg) return 0.15;
  if (map_mmHg < 35.0) return 0.11;
  if (map_mmHg < 40.0) return 0.07;
  return 0.03;
}

int TitratedDripController::CooldownForMode(MapMode mode)
{
  switch (mode) {
    case MapMode::Emergency:    return m_Config.cooldown_emergency_s;
    case MapMode::Rescue:       return m_Config.cooldown_rescue_s;
    case MapMode::Hypotension:  return m_Config.cooldown_hypotension_s;
    case MapMode::Hypertension: return m_Config.cooldown_hypertension_s;
    default:                    return 0;
  }
}

//--------------------------------------------------------------------------------------------------
// ConditionalBolusController Implementation
//--------------------------------------------------------------------------------------------------
ConditionalBolusController::ConditionalBolusController(const ConditionalBolusConfig& cfg)
  : m_Config(cfg)
{
}

void ConditionalBolusController::Step(PhysiologyEngine& pe, TherapyManager& tm, double map_mmHg, double sim_time_s)
{
  // Check if we've exceeded max administrations
  if (m_AdminCount >= m_Config.max_administrations) return;
  
  // Check cooldown
  if (sim_time_s < m_GateUntil_s) return;
  
  // Check trigger
  if (IsTriggered(map_mmHg, sim_time_s)) {
    ExecuteBolus(pe, tm, sim_time_s);
  }
}

bool ConditionalBolusController::IsTriggered(double map_mmHg, double sim_time_s)
{
  bool condition_met = false;
  
  switch (m_Config.trigger_type) {
    case ConditionalBolusConfig::TriggerType::MAP_BELOW:
      condition_met = (map_mmHg < m_Config.trigger_value);
      break;
    case ConditionalBolusConfig::TriggerType::MAP_ABOVE:
      condition_met = (map_mmHg > m_Config.trigger_value);
      break;
    case ConditionalBolusConfig::TriggerType::TIME_ELAPSED:
      condition_met = (sim_time_s >= m_Config.trigger_value);
      break;
  }
  
  // Handle sustain duration
  if (m_Config.sustain_duration_s <= 0.0) {
    return condition_met;
  }
  
  if (condition_met) {
    if (m_TriggerActiveSince_s < 0.0) {
      m_TriggerActiveSince_s = sim_time_s;
    }
    const double duration = sim_time_s - m_TriggerActiveSince_s;
    return (duration >= m_Config.sustain_duration_s);
  } else {
    m_TriggerActiveSince_s = -1.0;
    return false;
  }
}

void ConditionalBolusController::ExecuteBolus(PhysiologyEngine& pe, TherapyManager& tm, double sim_time_s)
{
  bool success = false;
  
  if (m_Config.therapy_type == ConditionalBolusConfig::CompoundOrSubstance::COMPOUND) {
    CompoundBolusConfig bolus;
    bolus.compound_name = m_Config.therapy_name;
    bolus.volume_mL = m_Config.volume_mL;
    bolus.duration_s = m_Config.duration_s;
    success = tm.GiveCompoundBolus(bolus);
  } else {
    SubstanceBolusConfig bolus;
    bolus.substance_name = m_Config.therapy_name;
    bolus.volume_mL = m_Config.volume_mL;
    bolus.concentration_ug_per_mL = m_Config.concentration;
    bolus.concentration_unit = m_Config.concentration_unit;
    success = tm.GiveSubstanceBolus(bolus);
  }
  
  if (success) {
    m_AdminCount++;
    m_GateUntil_s = sim_time_s + m_Config.cooldown_s;
    m_TriggerActiveSince_s = -1.0;
    
    pe.GetLogger()->Info("[Controller][ConditionalBolus] Triggered: " + m_Config.therapy_name);
  }
}

//--------------------------------------------------------------------------------------------------
// ResuscitationController Implementation
//--------------------------------------------------------------------------------------------------
ResuscitationController::ResuscitationController(const ScenarioConfig& cfg)
  : m_Config(cfg)
{
  // Build titrated drip controllers
  for (size_t i = 0; i < m_Config.titrated_drips.size(); ++i) {
    std::string drip_id = "TitratedDrip_" + std::to_string(i);
    m_TitratedDrips.push_back(
      std::make_unique<TitratedDripController>(drip_id, m_Config.titrated_drips[i])
    );
  }
  
  // Build conditional bolus controllers
  for (const auto& cond : m_Config.conditional_boluses) {
    m_ConditionalBoluses.push_back(
      std::make_unique<ConditionalBolusController>(cond)
    );
  }
}

void ResuscitationController::Initialize(PhysiologyEngine& pe, TherapyManager& tm)
{
  if (m_Initialized) return;
  
  // Initialize all titrated drips
  for (auto& drip : m_TitratedDrips) {
    drip->Initialize(pe, tm);
  }
  
  m_Initialized = true;
}

void ResuscitationController::Step(PhysiologyEngine& pe, TherapyManager& tm, double sim_time_s)
{
  const double map_mmHg = pe.GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
  
  // Update all titrated drips
  for (auto& drip : m_TitratedDrips) {
    drip->Step(pe, tm, map_mmHg, sim_time_s);
  }
  
  // Check all conditional boluses
  for (auto& bolus : m_ConditionalBoluses) {
    bolus->Step(pe, tm, map_mmHg, sim_time_s);
  }
  
  // Update fixed infusions (check stop times)
  tm.UpdateFixedInfusions(sim_time_s);
}
