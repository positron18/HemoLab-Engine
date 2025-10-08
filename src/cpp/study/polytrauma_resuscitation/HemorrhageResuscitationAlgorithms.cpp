/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "engine/PulseEngineThreadController.h"
#include "HemorrhageResuscitationAlgorithms.h"
#include "InjuryProtocol.h"

#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEEngineTracker.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/utils/FileUtils.h"

#include <sstream>

HemorrhageResuscitationAlgorithms::HemorrhageResuscitationAlgorithms(
  const ScenarioConfig& cfg,
  const std::string& patientStateFile,
  const std::string& outDir,
  Logger& status)
  : PulseEngineThreadController::Simulation(status)
  , m_Config(cfg)
  , m_PatientStateFile(patientStateFile)
  , m_OutputDir(outDir)
{
  m_BaseName = m_Config.name;
}

bool HemorrhageResuscitationAlgorithms::Execute()
{
  m_csvFilename = m_OutputDir + "/" + m_BaseName + ".csv";
  m_logFilename = m_OutputDir + "/" + m_BaseName + ".log";
  
  m_Pulse = CreatePulseEngine();
  m_Pulse->GetLogger()->LogToConsole(false);
  m_Pulse->GetLogger()->SetLogFile(m_logFilename);
  
  std::stringstream ss;
  ss << "=== SCENARIO START ===" << "\n"
      << "Name: " << m_Config.name << "\n"
      << "Injury: " << (m_Config.injury.phase1_loss_pct + m_Config.injury.phase2_loss_pct) * 100 << "% blood loss\n"
      << "Delay: " << m_Config.injury.delay_before_resus_s << " s\n"
      << "Initial Compounds: " << m_Config.initial_compound_boluses.size() << "\n"
      << "Titrated Drips: " << m_Config.titrated_drips.size() << "\n"
      << "Resuscitation Duration: " << m_Config.resuscitation_duration_hours << " hours\n"
      << "======================";
  m_Pulse->GetLogger()->Info(ss.str());

  // Load post-hemorrhage state first (engine must be initialized before requests)
  if (!m_Pulse->SerializeFromFile(m_PatientStateFile)) {
      m_Reports.push_back("Failed to load patient state: " + m_PatientStateFile);
      return false;
  }

  // Configure data requests
  auto& drm = m_Pulse->GetEngineTracker()->GetDataRequestManager();
  drm.Clear();
  drm.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
  drm.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
  drm.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::mL_Per_min);
  drm.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
  drm.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
  drm.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
  drm.CreatePhysiologyDataRequest("HemoglobinContent", MassUnit::g);
  drm.CreatePhysiologyDataRequest("TotalHemorrhageRate", VolumePerTimeUnit::mL_Per_s);
  drm.CreatePhysiologyDataRequest("TotalHemorrhagedVolume", VolumeUnit::mL);
  drm.SetResultsFilename(m_csvFilename);
  drm.SetSamplesPerSecond(1.0);

  // First time advance — this will create the CSV header
  if (!AdvanceAndTrackTime_s(1.0)) {
      m_Reports.push_back("Failed to start tracking after initialization.");
      return false;
  }

  // Load post-hemorrhage state
  if (!m_Pulse->SerializeFromFile(m_PatientStateFile)) {
    m_Reports.push_back("Failed to load patient state: " + m_PatientStateFile);
    return false;
  }
  m_Pulse->AdvanceModelTime();
  
  // Initialize therapy manager and controller
  m_TherapyManager = std::make_unique<TherapyManager>(*m_Pulse);
  m_Controller = std::make_unique<ResuscitationController>(m_Config);
  m_Controller->Initialize(*m_Pulse, *m_TherapyManager);
  
  // Apply initial therapies (t=0)
  if (!ApplyInitialTherapies()) {
    m_Reports.push_back("Failed to apply initial therapies.");
    return false;
  }
  
  // Resuscitation loop
  const int total_s = m_Config.resuscitation_duration_hours * 60 * 60;
  const int step_s = m_Config.timestep_s;
  
  for (int t = 0; t < total_s; t += step_s) {
    const double sim_time_s = m_Pulse->GetSimulationTime(TimeUnit::s);
    
    // Apply any timed therapies
    ApplyTimedTherapies(sim_time_s);
    
    // Run controller
    m_Controller->Step(*m_Pulse, *m_TherapyManager, sim_time_s);
    
    // Breadcrumb logging every 5 minutes
    if ((t % (5 * 60)) == 0) {
      const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
      std::stringstream ss;
      ss << "Status:\n"
         << "  MAP: " << map << " mmHg\n"
         << "  Time: " << (sim_time_s / 60.0) << " min";
      m_Pulse->GetLogger()->Info(ss.str());
      m_Status.Info(m_BaseName + " @ " + pulse::cdm::to_string(sim_time_s / 60.0) + " min\n" + ss.str());
    }
    
    if (!AdvanceAndTrackTime_s(step_s)) {
      m_Reports.push_back("AdvanceAndTrackTime_s failed.");
      return false;
    }
  }
  
  return true;
}

bool HemorrhageResuscitationAlgorithms::ApplyInitialTherapies()
{
  // Apply initial compound boluses
  for (const auto& bolus : m_Config.initial_compound_boluses) {
    if (bolus.at_time_s <= 1e-6) {  // At t=0
      if (!m_TherapyManager->GiveCompoundBolus(bolus)) {
        return false;
      }
    }
  }
  
  // Apply initial substance boluses
  for (const auto& bolus : m_Config.initial_substance_boluses) {
    if (bolus.at_time_s <= 1e-6) {  // At t=0
      if (!m_TherapyManager->GiveSubstanceBolus(bolus)) {
        return false;
      }
    }
  }
  
  // Start fixed infusions scheduled for t=0
  for (size_t i = 0; i < m_Config.fixed_infusions.size(); ++i) {
    const auto& inf = m_Config.fixed_infusions[i];
    if (inf.start_time_s <= 1e-6) {
      std::string id = "FixedInf_" + std::to_string(i);
      if (!m_TherapyManager->StartFixedInfusion(id, inf)) {
        return false;
      }
    }
  }
  
  return true;
}

bool HemorrhageResuscitationAlgorithms::ApplyTimedTherapies(double sim_time_s)
{
    // Apply timed compound boluses
    for (const auto& bolus : m_Config.initial_compound_boluses) {
        const double time_diff = sim_time_s - bolus.at_time_s;
        if (time_diff >= 0.0 && time_diff < m_Config.timestep_s) {
            m_TherapyManager->GiveCompoundBolus(bolus);
        }
    }

    // Apply timed substance boluses
    for (const auto& bolus : m_Config.initial_substance_boluses) {
        const double time_diff = sim_time_s - bolus.at_time_s;
        if (time_diff >= 0.0 && time_diff < m_Config.timestep_s) {
            m_TherapyManager->GiveSubstanceBolus(bolus);
        }
    }

    // Start timed fixed infusions
    for (size_t i = 0; i < m_Config.fixed_infusions.size(); ++i) {
        const auto& inf = m_Config.fixed_infusions[i];
        const double time_diff = sim_time_s - inf.start_time_s;
        if (time_diff >= 0.0 && time_diff < m_Config.timestep_s) {
            std::string id = "FixedInf_" + std::to_string(i);
            m_TherapyManager->StartFixedInfusion(id, inf);
        }
    }

    return true;
}

void HemorrhageResuscitationAlgorithms::StopCheck()
{
  if (m_Pulse->GetEventManager().IsEventActive(eEvent::CardiovascularCollapse)) {
    m_StopRequested = true;
    m_Reports.push_back("Patient cardiovascular collapse.");
  }
}
