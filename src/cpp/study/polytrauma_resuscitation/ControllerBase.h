/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once

#include "ScenarioConfig.h"
#include "TherapyManager.h"

#include <memory>
#include <vector>

class PhysiologyEngine;  // Forward declaration
//--------------------------------------------------------------------------------------------------
// MAP Classification (reused from your original code)
//--------------------------------------------------------------------------------------------------
enum class MapMode { Emergency, Rescue, Hypotension, Normal, Hypertension };

inline std::string ToString(MapMode m) {
  switch (m) {
    case MapMode::Emergency:    return "Emergency";
    case MapMode::Rescue:       return "Rescue";
    case MapMode::Hypotension:  return "Hypotension";
    case MapMode::Normal:       return "Normal";
    case MapMode::Hypertension: return "Hypertension";
  }
  return "Unknown";
}

inline MapMode ClassifyMAP(double map_mmHg, int emergency_thr, int rescue_thr, int hypo_thr, int hyper_thr)
{
  if (map_mmHg <= emergency_thr) return MapMode::Emergency;
  if (map_mmHg <= rescue_thr)    return MapMode::Rescue;
  if (map_mmHg <= hypo_thr)      return MapMode::Hypotension;
  if (map_mmHg <= hyper_thr)     return MapMode::Normal;
  return MapMode::Hypertension;
}

//--------------------------------------------------------------------------------------------------
// Titrated Drip Controller
//--------------------------------------------------------------------------------------------------
class TitratedDripController {
public:
  explicit TitratedDripController(const std::string& drip_id, const TitratedDripConfig& cfg);
  
  void Initialize(PhysiologyEngine& pe, TherapyManager& tm);
  void Step(PhysiologyEngine& pe, TherapyManager& tm, double map_mmHg, double sim_time_s);
  
private:
  std::string m_DripID;
  TitratedDripConfig m_Config;
  
  double m_GateUntil_s = 0.0;
  double m_NextHyperCheck_s = 0.0;
  int m_HyperCounter = 0;
  
  double InitialDoseFromMAP(double map_mmHg);
  int CooldownForMode(MapMode mode);
};

//--------------------------------------------------------------------------------------------------
// Conditional Bolus Controller
//--------------------------------------------------------------------------------------------------
class ConditionalBolusController {
public:
  explicit ConditionalBolusController(const ConditionalBolusConfig& cfg);
  
  void Step(PhysiologyEngine& pe, TherapyManager& tm, double map_mmHg, double sim_time_s);
  
private:
  ConditionalBolusConfig m_Config;
  
  int m_AdminCount = 0;
  double m_GateUntil_s = 0.0;
  double m_TriggerActiveSince_s = -1.0;  // when condition first became true
  
  bool IsTriggered(double map_mmHg, double sim_time_s);
  void ExecuteBolus(PhysiologyEngine& pe, TherapyManager& tm, double sim_time_s);
};

//--------------------------------------------------------------------------------------------------
// Unified Resuscitation Controller
//--------------------------------------------------------------------------------------------------
class ResuscitationController {
public:
  explicit ResuscitationController(const ScenarioConfig& cfg);
  
  void Initialize(PhysiologyEngine& pe, TherapyManager& tm);
  void Step(PhysiologyEngine& pe, TherapyManager& tm, double sim_time_s);
  
private:
  ScenarioConfig m_Config;
  
  std::vector<std::unique_ptr<TitratedDripController>> m_TitratedDrips;
  std::vector<std::unique_ptr<ConditionalBolusController>> m_ConditionalBoluses;
  
  bool m_Initialized = false;
};
