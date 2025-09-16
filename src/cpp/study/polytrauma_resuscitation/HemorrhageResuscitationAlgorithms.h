/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
/* Developed in conjuction with Johns Hopkins University, ASPIRE Lab, Mingfeng Cao*/

#pragma once

#include "engine/PulseEngineThreadController.h"

class PULSE_DECL HemorrhageResuscitationAlgorithms : public PulseEngineThreadController::Simulation
{
public:
  struct Configuration
  {
    // ---------- Sim config ----------
    int RESUS_HOURS = 6;             // 6-hour resuscitation
    int STEP_S = 30;
    int TOTAL_S = RESUS_HOURS * 60 * 60;
    double bag_conc_mg_per_mL = 1.0; // NE bag concentration

    double saline_mL = 500;
    int saline_dur_s = 5*60;
    int drip_gap_s = 30;
    double ne_max = 0.05;
    double ne_step = 0.01;
    int hyper_thr_mmHg = 80;
    int hypo_thr_mmHg = 55;
  };

  HemorrhageResuscitationAlgorithms(const std::string& patientState, const std::string& outDir, const Configuration& cfg, Logger& status);
  ~HemorrhageResuscitationAlgorithms() = default;

  static bool CreateInitialHemorrhageState(
    Logger& log,
    const std::string& stateFilename,
    double phase1_pct = 0.20,  // target blood volume % loss for phase
    double phase1_min = 10,    // phase duration
    double phase2_pct = 0.20,  // target blood volume % loss for phase
    double phase2_min = 30,    // phase duration
    double step_s = 30.0,      // advance the engine per 30 seconds
    double stabilize_s = 60.0, // Time to simulate between phase 1 and 2
    double delay_s = 1800.0,   // half an hour delay period prior to start of the resuscitation
    const std::string& initialPatientState = "./states/StandardMale@0s.json"
  );

  bool Execute() override;

protected:
  void StopCheck() override;

  Configuration m_Config;
  std::string   m_PatientState;
  std::string   m_OutputDir;
};
