/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once

#include "ScenarioConfig.h"
#include "TherapyManager.h"
#include "ControllerBase.h"

#include <memory>

class PhysiologyEngine;  // Forward declaration
class PULSE_DECL HemorrhageResuscitationAlgorithms: public PulseEngineThreadController::Simulation
{
public:
  HemorrhageResuscitationAlgorithms(
    const ScenarioConfig& cfg,
    const std::string& patientStateFile,
    const std::string& outDir,
    Logger& status
  );
  ~HemorrhageResuscitationAlgorithms() = default;

  bool Execute() override;

protected:
  void StopCheck() override;

private:
  ScenarioConfig m_Config;
  std::string m_PatientStateFile;
  std::string m_OutputDir;
  
  std::unique_ptr<TherapyManager> m_TherapyManager;
  std::unique_ptr<ResuscitationController> m_Controller;
  
  bool ApplyInitialTherapies();
  bool ApplyTimedTherapies(double sim_time_s);
};
