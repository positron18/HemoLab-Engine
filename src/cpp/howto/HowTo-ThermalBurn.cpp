/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "EngineHowTo.h"
#include "PulseEngine.h"

// Include the various types you will be using in your code
#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEDataRequestTracker.h"
#include "cdm/compartment/SECompartmentManager.h"
#include "cdm/patient/actions/SEThermalBurn.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/substance/SESubstanceCompound.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTemperature.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarPower.h"

//--------------------------------------------------------------------------------------------------
/// \brief
/// Usage for applying a Thermal Burn insult to the patient
///
/// \details
/// Refer to the SEThermalBurn class
//--------------------------------------------------------------------------------------------------
void HowToThermalBurn() 
{
  // Create the engine and load the patient
  std::unique_ptr<PhysiologyEngine> pe = CreatePulseEngine();
  pe->GetLogger()->SetLogFile("./test_results/howto/HowTo_ThermalBurn.cpp/HowTo_ThermalBurn.log");
  pe->GetLogger()->Info("HowTo_ThermalBurn");

  // Create data requests for each value that should be written to the output log as the engine is executing
  SEDataRequestManager drMgr(pe->GetLogger());
  drMgr.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("OxygenSaturation");
  drMgr.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
  drMgr.CreatePhysiologyDataRequest("TotalMetabolicRate", PowerUnit::kcal_Per_day);
  drMgr.CreatePhysiologyDataRequest("ExtracellularFluidVolume", VolumeUnit::mL);
  drMgr.CreateActionDataRequest("ThermalBurn", "TotalBodySurfaceArea");
  drMgr.CreateActionDataRequest("ThermalBurn", "TotalWeightedSeverity");
  drMgr.SetResultsFilename("./test_results/howto/HowTo_ThermalBurn.cpp/HowTo_ThermalBurn.csv");

  if (!pe->SerializeFromFile("./states/StandardMale@0s.json", &drMgr))
  {
    pe->GetLogger()->Error("Could not load state, check the error");
    return;
  }

  // Advance some time to get some resting data
  pe->AdvanceModelTime(20, TimeUnit::s);

  SEThermalBurn burn;
  SEBurnWound& w = burn.GetWound(eThermalBurn_Compartment::LeftHand);
  w.GetSeverity().SetValue(0.6);
  w.GetSurfaceAreaFraction().SetValue(0.5);
  pe->ProcessAction(burn);

  pe->AdvanceModelTime(300, TimeUnit::s);


}
