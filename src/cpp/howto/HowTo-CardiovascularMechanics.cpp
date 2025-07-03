/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "EngineHowTo.h"
#include "PulseEngine.h"

// Include the various types you will be using in your code
#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEEngineTracker.h"
#include "cdm/patient/actions/SECardiovascularMechanicsConfiguration.h"
#include "cdm/system/physiology/SECardiovascularMechanics.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarPressurePerVolume.h"
#include "cdm/properties/SEScalarPressureTimePerVolume.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerPressure.h"
#include "cdm/properties/SEScalarVolumePerTime.h"

//--------------------------------------------------------------------------------------------------
/// \brief
/// Custom driver settings for our cardiovascular system
/// Drive cardiovascular mechanics with direct elastance control
///
/// \details
/// Refer to the SECardiovascularMechanics class
/// Uses separate left and right heart peak elastance parameters for direct cardiac control
//--------------------------------------------------------------------------------------------------
void HowToCardiovascularMechanics()
{
  // Create a Pulse Engine and load the standard patient
  std::unique_ptr<PhysiologyEngine> pe = CreatePulseEngine();
  pe->GetLogger()->SetLogFile("./test_results/howto/HowTo_CardiovascularMechanics.cpp.log");
  pe->GetLogger()->Info("HowTo_CardiovascularMechanics");

  // With this engine, you do not initialize it, its already ready to go at construction time

  // You can load a previously saved state, but this is optional!
  if (!pe->SerializeFromFile("./states/StandardMale@0s.json"))// Select patient
  {
    pe->GetLogger()->Error("Could not load state, check the error");
    return;
  }

  // Setup data requests to write to a csv file so we can plot data
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("HeartStrokeVolume", VolumeUnit::mL);
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::L_Per_min);
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("ArterialPressure", PressureUnit::mmHg);
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("PulmonaryArterialPressure", PressureUnit::mmHg);
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("CentralVenousPressure", PressureUnit::mmHg);
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("SystemicVascularResistance", PressureTimePerVolumeUnit::mmHg_s_Per_mL);
  pe->GetEngineTracker()->GetDataRequestManager().CreatePhysiologyDataRequest("PulmonaryVascularResistance", PressureTimePerVolumeUnit::mmHg_s_Per_mL);
  pe->GetEngineTracker()->GetDataRequestManager().SetResultsFilename("./test_results/howto/HowTo_CardiovascularMechanics.cpp.csv");

  // Run for 60 seconds to establish baseline
  for (size_t i = 0; i < 6; i++)
  {
    AdvanceAndTrackTime_s(10, *pe);
    pe->GetEngineTracker()->LogRequestedValues();
  }

  // Create a cardiovascular mechanics configuration
  SECardiovascularMechanicsConfiguration config;
  SECardiovascularMechanics& mechanics = config.GetSettings();
  mechanics.SetActive(eSwitch::On);
  
  // Define cardiovascular mechanics parameters
  // These values are examples and can be adjusted for different scenarios
  
  // Heart parameters
  double heartRate_bpm = 100.0;
  // Peak elastance values control maximum ventricular contractility
  // Left ventricle typically has higher elastance than right ventricle
  double leftHeartPeakElastance_mmHg_Per_mL = 10.0;
  double rightHeartPeakElastance_mmHg_Per_mL = 5.0;
  
  // Arterial system parameters
  double arterialCompliance_mL_Per_mmHg = 1.7;
  double arterialResistance_mmHg_s_Per_mL = 0.2;
  
  // Systemic circulation parameters
  double systemicCompliance_mL_Per_mmHg = 65.0;
  double systemicResistance_mmHg_s_Per_mL = 1.3;
  
  // Venous system parameters
  double venousCompliance_mL_Per_mmHg = 100.0;
  double venousResistance_mmHg_s_Per_mL = 0.05;
  
  // Pulmonary circulation parameters
  double pulmonaryCompliance_mL_Per_mmHg = 10.0;
  double pulmonaryResistance_mmHg_s_Per_mL = 0.15;
  
  // Set heart parameters
  mechanics.GetHeartRate().SetValue(heartRate_bpm, FrequencyUnit::Per_min);
  mechanics.GetLeftHeartPeakElastance().SetValue(leftHeartPeakElastance_mmHg_Per_mL, PressurePerVolumeUnit::mmHg_Per_mL);
  mechanics.GetRightHeartPeakElastance().SetValue(rightHeartPeakElastance_mmHg_Per_mL, PressurePerVolumeUnit::mmHg_Per_mL);
  
  // Set arterial system parameters
  mechanics.GetArterialCompliance().SetValue(arterialCompliance_mL_Per_mmHg, VolumePerPressureUnit::mL_Per_mmHg);
  mechanics.GetArterialResistance().SetValue(arterialResistance_mmHg_s_Per_mL, PressureTimePerVolumeUnit::mmHg_s_Per_mL);
  
  // Set systemic circulation parameters
  mechanics.GetSystemicCompliance().SetValue(systemicCompliance_mL_Per_mmHg, VolumePerPressureUnit::mL_Per_mmHg);
  mechanics.GetSystemicResistance().SetValue(systemicResistance_mmHg_s_Per_mL, PressureTimePerVolumeUnit::mmHg_s_Per_mL);
  
  // Set venous system parameters
  mechanics.GetVenousCompliance().SetValue(venousCompliance_mL_Per_mmHg, VolumePerPressureUnit::mL_Per_mmHg);
  mechanics.GetVenousResistance().SetValue(venousResistance_mmHg_s_Per_mL, PressureTimePerVolumeUnit::mmHg_s_Per_mL);
  
  // Set pulmonary circulation parameters
  mechanics.GetPulmonaryCompliance().SetValue(pulmonaryCompliance_mL_Per_mmHg, VolumePerPressureUnit::mL_Per_mmHg);
  mechanics.GetPulmonaryResistance().SetValue(pulmonaryResistance_mmHg_s_Per_mL, PressureTimePerVolumeUnit::mmHg_s_Per_mL);

  pe->GetLogger()->Info("Applying cardiovascular mechanics configuration...");
  pe->ProcessAction(config);

  // Run for 120 seconds to observe the effects of cardiovascular mechanics
  for (size_t i = 0; i < 12; i++)
  {
    AdvanceAndTrackTime_s(10, *pe);
    pe->GetEngineTracker()->LogRequestedValues();
  }

  pe->GetLogger()->Info("Cardiovascular mechanics demonstration completed");
  
  // Log final cardiovascular state
  pe->GetLogger()->Info(std::string("Final Heart Rate: ") + std::to_string(pe->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min)) + " bpm");
  pe->GetLogger()->Info(std::string("Final Stroke Volume: ") + std::to_string(pe->GetCardiovascularSystem()->GetHeartStrokeVolume(VolumeUnit::mL)) + " mL");
  pe->GetLogger()->Info(std::string("Final Cardiac Output: ") + std::to_string(pe->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min)) + " L/min");
  pe->GetLogger()->Info(std::string("Final Mean Arterial Pressure: ") + std::to_string(pe->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg)) + " mmHg");
  pe->GetLogger()->Info("Cardiovascular mechanics configured with direct elastance control:");
}