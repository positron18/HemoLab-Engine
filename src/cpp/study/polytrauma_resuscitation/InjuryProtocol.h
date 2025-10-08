/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once

#include "ScenarioConfig.h"
class PhysiologyEngine;  // Forward declaration

//--------------------------------------------------------------------------------------------------
// InjuryProtocol - Applies injuries to create patient states
//--------------------------------------------------------------------------------------------------
class InjuryProtocol {
public:
  // Create hemorrhagic shock state and save to file
  static bool CreateHemorrhageState(
    const InjuryConfig& cfg,
    const std::string& outputStateFile,
    const std::string& initialPatientState,
    double step_s,
    Logger& log
  );
  
private:
  // Helper to run hemorrhage phase until target volume
  static bool RunHemorrhagePhase(
    PhysiologyEngine& pe,
    const char* phase_label,
    double flow_rate_mL_per_min,
    double target_volume_mL,
    double initial_volume_mL,
    double step_s,
    Logger& log
  );
};
