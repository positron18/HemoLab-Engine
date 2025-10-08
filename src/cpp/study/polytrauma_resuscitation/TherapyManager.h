/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "cdm/patient/actions/SESubstanceInfusion.h" 
#include "ScenarioConfig.h"
#include <memory>
#include <map>

class PhysiologyEngine;  // Forward declaration


//--------------------------------------------------------------------------------------------------
// TherapyManager - Executes all therapy actions on the Pulse engine
//--------------------------------------------------------------------------------------------------
class TherapyManager {
public:
  explicit TherapyManager(PhysiologyEngine& pe);
  ~TherapyManager() = default;

  // Compound boluses (Saline, WholeBlood, etc.)
  bool GiveCompoundBolus(const CompoundBolusConfig& cfg);
  
  // Substance boluses (Epinephrine, Calcium, etc.)
  bool GiveSubstanceBolus(const SubstanceBolusConfig& cfg);
  
  // Fixed-rate infusions
  bool StartFixedInfusion(const std::string& infusion_id, const FixedInfusionConfig& cfg);
  bool StopFixedInfusion(const std::string& infusion_id);
  bool UpdateFixedInfusions(double sim_time_s);  // check stop times
  
  // Titrated drip management
  bool InitializeTitratedDrip(const std::string& drip_id, const TitratedDripConfig& cfg);
  bool SetTitratedDripDose(const std::string& drip_id, double dose_mcg_kg_min);
  double GetTitratedDripDose(const std::string& drip_id) const;
  
  // Utilities
  double GetPatientWeight_kg() const { return m_PatientWeight_kg; }

private:
  PhysiologyEngine& m_Engine;
  double m_PatientWeight_kg;
  
  // Active infusion tracking
  struct FixedInfusionState {
    FixedInfusionConfig config;
    std::unique_ptr<SESubstanceInfusion> infusion;
    bool active = false;
  };
  std::map<std::string, FixedInfusionState> m_FixedInfusions;
  
  struct TitratedDripState {
    TitratedDripConfig config;
    std::unique_ptr<SESubstanceInfusion> infusion;
    double current_dose_mcg_kg_min = 0.0;
    bool initialized = false;
  };
  std::map<std::string, TitratedDripState> m_TitratedDrips;
  
  // Helper functions
  double DoseToRate_mL_per_hr(double dose_mcg_kg_min, double weight_kg, double bag_conc_mg_per_mL);
  bool ProcessCompoundInfusion(const std::string& compound_name, double mL, double duration_s);
};
