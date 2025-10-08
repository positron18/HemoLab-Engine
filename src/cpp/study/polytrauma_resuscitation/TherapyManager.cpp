/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "engine/PulseEngineThreadController.h"
#include "TherapyManager.h"

#include "cdm/patient/SEPatient.h"
#include "cdm/patient/actions/SESubstanceBolus.h"
#include "cdm/patient/actions/SESubstanceCompoundInfusion.h"
#include "cdm/patient/actions/SESubstanceInfusion.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/substance/SESubstanceCompound.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarTime.h"

#include <sstream>
#include <cstring>
#include <algorithm>
#include <cmath>

TherapyManager::TherapyManager(PhysiologyEngine& pe)
  : m_Engine(pe)
  , m_PatientWeight_kg(pe.GetPatient().GetWeight(MassUnit::kg))
{
}

//--------------------------------------------------------------------------------------------------
// Compound Boluses
//--------------------------------------------------------------------------------------------------
bool TherapyManager::GiveCompoundBolus(const CompoundBolusConfig& cfg)
{
  if (cfg.volume_mL <= 0.0 || cfg.duration_s <= 0.0) {
    m_Engine.GetLogger()->Error("GiveCompoundBolus: volume and duration must be > 0");
    return false;
  }
  
  return ProcessCompoundInfusion(cfg.compound_name, cfg.volume_mL, cfg.duration_s);
}

bool TherapyManager::ProcessCompoundInfusion(const std::string& compound_name, double mL, double duration_s)
{
  const SESubstanceCompound* cmp = m_Engine.GetSubstanceManager().GetCompound(compound_name);
  
  // Fallback logic for common compound aliases
  if (!cmp && compound_name != "WholeBlood")
    cmp = m_Engine.GetSubstanceManager().GetCompound("WholeBlood");
  if (!cmp && compound_name != "Blood")
    cmp = m_Engine.GetSubstanceManager().GetCompound("Blood");
  if (!cmp && compound_name != "Saline")
    cmp = m_Engine.GetSubstanceManager().GetCompound("Saline");
  
  if (!cmp) {
    m_Engine.GetLogger()->Error("ProcessCompoundInfusion: compound not found: " + compound_name);
    return false;
  }
  
  const double rate_mL_per_hr = mL * 3600.0 / duration_s;
  
  SESubstanceCompoundInfusion inf(*cmp);
  inf.GetBagVolume().SetValue(mL, VolumeUnit::mL);
  inf.GetRate().SetValue(rate_mL_per_hr, VolumePerTimeUnit::mL_Per_hr);
  
  if (!m_Engine.ProcessAction(inf)) {
    m_Engine.GetLogger()->Error("ProcessCompoundInfusion: ProcessAction failed for " + compound_name);
    return false;
  }
  
  std::stringstream ss;
  ss << "[Therapy][Compound] " << compound_name << ": " << mL << " mL over " << duration_s << " s"
     << " | rate=" << rate_mL_per_hr << " mL/hr"
     << " | t=" << m_Engine.GetSimulationTime(TimeUnit::s) << " s";
  m_Engine.GetLogger()->Info(ss.str());
  
  return true;
}

//--------------------------------------------------------------------------------------------------
// Substance Boluses
//--------------------------------------------------------------------------------------------------
bool TherapyManager::GiveSubstanceBolus(const SubstanceBolusConfig& cfg)
{
  if (cfg.volume_mL <= 0.0 || cfg.concentration_ug_per_mL <= 0.0) {
    m_Engine.GetLogger()->Error("GiveSubstanceBolus: volume and concentration must be > 0");
    return false;
  }
  
  const SESubstance* sub = m_Engine.GetSubstanceManager().GetSubstance(cfg.substance_name);
  if (!sub) {
    m_Engine.GetLogger()->Error("GiveSubstanceBolus: substance not found: " + cfg.substance_name);
    return false;
  }
  
  SESubstanceBolus bolus(*sub);
  
  if (cfg.concentration_unit == "ug_Per_mL") {
    bolus.GetConcentration().SetValue(cfg.concentration_ug_per_mL, MassPerVolumeUnit::ug_Per_mL);
  } else if (cfg.concentration_unit == "mg_Per_mL") {
    bolus.GetConcentration().SetValue(cfg.concentration_ug_per_mL, MassPerVolumeUnit::mg_Per_mL);
  } else {
    m_Engine.GetLogger()->Error("GiveSubstanceBolus: unknown concentration unit: " + cfg.concentration_unit);
    return false;
  }
  
  bolus.GetDose().SetValue(cfg.volume_mL, VolumeUnit::mL);
  bolus.SetAdminRoute(eSubstanceAdministration_Route::Intravenous);
  
  if (!m_Engine.ProcessAction(bolus)) {
    m_Engine.GetLogger()->Error("GiveSubstanceBolus: ProcessAction failed for " + cfg.substance_name);
    return false;
  }
  
  std::stringstream ss;
  ss << "[Therapy][Substance] " << cfg.substance_name << ": " << cfg.volume_mL << " mL"
     << " @ " << cfg.concentration_ug_per_mL << " " << cfg.concentration_unit
     << " | t=" << m_Engine.GetSimulationTime(TimeUnit::s) << " s";
  m_Engine.GetLogger()->Info(ss.str());
  
  return true;
}

//--------------------------------------------------------------------------------------------------
// Fixed Infusions
//--------------------------------------------------------------------------------------------------
bool TherapyManager::StartFixedInfusion(const std::string& infusion_id, const FixedInfusionConfig& cfg)
{
  if (m_FixedInfusions.count(infusion_id) && m_FixedInfusions[infusion_id].active) {
    m_Engine.GetLogger()->Warning("StartFixedInfusion: infusion already active: " + infusion_id);
    return false;
  }
  
  const SESubstance* sub = m_Engine.GetSubstanceManager().GetSubstance(cfg.substance_name);
  if (!sub) {
    m_Engine.GetLogger()->Error("StartFixedInfusion: substance not found: " + cfg.substance_name);
    return false;
  }
  
  FixedInfusionState state;
  state.config = cfg;
  state.infusion = std::make_unique<SESubstanceInfusion>(*sub);
  state.infusion->GetConcentration().SetValue(cfg.concentration_mg_per_mL, MassPerVolumeUnit::mg_Per_mL);
  state.infusion->GetRate().SetValue(cfg.rate_mL_per_hr, VolumePerTimeUnit::mL_Per_hr);
  
  if (!m_Engine.ProcessAction(*state.infusion)) {
    m_Engine.GetLogger()->Error("StartFixedInfusion: ProcessAction failed for " + infusion_id);
    return false;
  }
  
  state.active = true;
  m_FixedInfusions[infusion_id] = std::move(state);
  
  std::stringstream ss;
  ss << "[Therapy][FixedInf] Started " << infusion_id << " (" << cfg.substance_name << ")"
     << " @ " << cfg.rate_mL_per_hr << " mL/hr"
     << " | t=" << m_Engine.GetSimulationTime(TimeUnit::s) << " s";
  m_Engine.GetLogger()->Info(ss.str());
  
  return true;
}

bool TherapyManager::StopFixedInfusion(const std::string& infusion_id)
{
  auto it = m_FixedInfusions.find(infusion_id);
  if (it == m_FixedInfusions.end() || !it->second.active) {
    return false;
  }
  
  it->second.infusion->GetRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_hr);
  if (!m_Engine.ProcessAction(*it->second.infusion)) {
    m_Engine.GetLogger()->Error("StopFixedInfusion: ProcessAction failed for " + infusion_id);
    return false;
  }
  
  it->second.active = false;
  
  std::stringstream ss;
  ss << "[Therapy][FixedInf] Stopped " << infusion_id
     << " | t=" << m_Engine.GetSimulationTime(TimeUnit::s) << " s";
  m_Engine.GetLogger()->Info(ss.str());
  
  return true;
}

bool TherapyManager::UpdateFixedInfusions(double sim_time_s)
{
  for (auto& [id, state] : m_FixedInfusions) {
    if (!state.active) continue;
    if (state.config.stop_time_s < 0.0) continue;
    
    if (sim_time_s >= state.config.stop_time_s) {
      StopFixedInfusion(id);
    }
  }
  return true;
}

//--------------------------------------------------------------------------------------------------
// Titrated Drips
//--------------------------------------------------------------------------------------------------
bool TherapyManager::InitializeTitratedDrip(const std::string& drip_id, const TitratedDripConfig& cfg)
{
  if (m_TitratedDrips.count(drip_id) && m_TitratedDrips[drip_id].initialized) {
    m_Engine.GetLogger()->Warning("InitializeTitratedDrip: drip already initialized: " + drip_id);
    return true;
  }
  
  const SESubstance* sub = m_Engine.GetSubstanceManager().GetSubstance(cfg.substance_name);
  if (!sub) {
    m_Engine.GetLogger()->Error("InitializeTitratedDrip: substance not found: " + cfg.substance_name);
    return false;
  }
  
  TitratedDripState state;
  state.config = cfg;
  state.infusion = std::make_unique<SESubstanceInfusion>(*sub);
  state.infusion->GetConcentration().SetValue(cfg.bag_concentration_mg_per_mL, MassPerVolumeUnit::mg_Per_mL);
  state.infusion->GetRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_hr);
  
  if (!m_Engine.ProcessAction(*state.infusion)) {
    m_Engine.GetLogger()->Error("InitializeTitratedDrip: ProcessAction failed for " + drip_id);
    return false;
  }
  
  state.initialized = true;
  state.current_dose_mcg_kg_min = 0.0;
  m_TitratedDrips[drip_id] = std::move(state);
  
  std::stringstream ss;
  ss << "[Therapy][TitratedDrip] Initialized " << drip_id << " (" << cfg.substance_name << ")"
     << " | t=" << m_Engine.GetSimulationTime(TimeUnit::s) << " s";
  m_Engine.GetLogger()->Info(ss.str());
  
  return true;
}

bool TherapyManager::SetTitratedDripDose(const std::string& drip_id, double dose_mcg_kg_min)
{
  auto it = m_TitratedDrips.find(drip_id);
  if (it == m_TitratedDrips.end() || !it->second.initialized) {
    m_Engine.GetLogger()->Error("SetTitratedDripDose: drip not initialized: " + drip_id);
    return false;
  }
  
  auto& state = it->second;
  const double clamped = std::clamp(dose_mcg_kg_min, 0.0, state.config.max_dose_mcg_kg_min);
  
  constexpr double EPS = 1e-6;
  if (std::fabs(clamped - state.current_dose_mcg_kg_min) < EPS) {
    return true;  // no change needed
  }
  
  const double rate_mL_per_hr = DoseToRate_mL_per_hr(
    clamped, m_PatientWeight_kg, state.config.bag_concentration_mg_per_mL);
  
  state.infusion->GetRate().SetValue(rate_mL_per_hr, VolumePerTimeUnit::mL_Per_hr);
  
  if (!m_Engine.ProcessAction(*state.infusion)) {
    m_Engine.GetLogger()->Error("SetTitratedDripDose: ProcessAction failed for " + drip_id);
    return false;
  }
  
  state.current_dose_mcg_kg_min = clamped;
  
  std::stringstream ss;
  ss << "[Therapy][TitratedDrip] " << drip_id << " SET " << clamped << " mcg/kg/min"
     << " -> " << rate_mL_per_hr << " mL/hr"
     << " | t=" << m_Engine.GetSimulationTime(TimeUnit::s) << " s";
  m_Engine.GetLogger()->Info(ss.str());
  
  return true;
}

double TherapyManager::GetTitratedDripDose(const std::string& drip_id) const
{
  auto it = m_TitratedDrips.find(drip_id);
  if (it == m_TitratedDrips.end()) return 0.0;
  return it->second.current_dose_mcg_kg_min;
}

//--------------------------------------------------------------------------------------------------
// Helper Functions
//--------------------------------------------------------------------------------------------------
double TherapyManager::DoseToRate_mL_per_hr(double dose_mcg_kg_min, double weight_kg, double bag_conc_mg_per_mL)
{
  if (dose_mcg_kg_min <= 0.0 || weight_kg <= 0.0 || bag_conc_mg_per_mL <= 0.0)
    return 0.0;
  
  const double mcg_per_min = dose_mcg_kg_min * weight_kg;
  const double mcg_per_mL = bag_conc_mg_per_mL * 1000.0;

  if (mcg_per_mL < 1e-9) {
      m_Engine.GetLogger()->Error("DoseToRate_mL_per_hr: bag concentration too low");
      return 0.0;
  }

  const double mL_per_min = mcg_per_min / mcg_per_mL;
  return mL_per_min * 60.0;
}
