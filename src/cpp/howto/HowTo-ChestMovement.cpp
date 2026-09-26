/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "EngineHowTo.h"
#include "PulseEngine.h"

// Include the various types you will be using in your code
#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEDataRequestTracker.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/system/physiology/SERespiratorySystem.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarLength.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarPower.h"
#include "cdm/properties/SEScalarAmountPerVolume.h"
#include "cdm/properties/SEScalar0To1.h"

//--------------------------------------------------------------------------------------------------
/// \brief
/// Usage for the getting data to animate chest breathing
//--------------------------------------------------------------------------------------------------
void HowToChestMovement()
{
  std::stringstream ss;
  // Create a Pulse Engine and load the standard patient
  std::unique_ptr<PhysiologyEngine> pe = CreatePulseEngine();
  pe->GetLogger()->SetLogFile("./test_results/howto/HowToChestMovement.cpp/HowToChestMovement.log");
  pe->GetLogger()->Info("HowToChestMovement");

  // Take a look at the lung volume image on wikipedia
  // https://en.wikipedia.org/wiki/Functional_residual_capacity

  // Create data requests for each value that should be written to the output log as the engine is executing
  SEDataRequestManager drMgr(pe->GetLogger());
  // You can pull them into your csv file, but they are static, so you only need to read the first time step
  drMgr.CreatePatientDataRequest("FunctionalResidualCapacity", VolumeUnit::mL);
  drMgr.CreatePatientDataRequest("TotalLungCapacity", VolumeUnit::mL);
  drMgr.CreatePatientDataRequest("VitalCapacity", VolumeUnit::mL);
  drMgr.CreatePatientDataRequest("ResidualVolume", VolumeUnit::mL);
  drMgr.CreatePatientDataRequest("InspiratoryCapacity", VolumeUnit::mL);
  drMgr.CreatePatientDataRequest("InspiratoryReserveVolume", VolumeUnit::mL);
  drMgr.CreatePatientDataRequest("ExpiratoryReserveVolume", VolumeUnit::mL);
  drMgr.CreatePatientDataRequest("RightLungRatio");
  // These are dynamic and will change during simulation
  drMgr.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("TidalVolume", VolumeUnit::mL);
  drMgr.CreatePhysiologyDataRequest("TotalLungVolume", VolumeUnit::mL);
  drMgr.CreateGasCompartmentDataRequest(pulse::PulmonaryCompartment::LeftLung, "Volume", VolumeUnit::mL);
  drMgr.CreateGasCompartmentDataRequest(pulse::PulmonaryCompartment::RightLung, "Volume", VolumeUnit::mL);
  drMgr.SetResultsFilename("./test_results/howto/HowToChestMovement.cpp/HowToChestMovement.csv");

  if (!pe->SerializeFromFile("./states/StandardMale@0s.json", &drMgr))
  {
    pe->GetLogger()->Error("Could not load state, check the error");
    return;
  }

  // You can pull these parameters from the patient, they will not change once the engine stabilizes
  double tlc = pe->GetPatient().GetTotalLungCapacity(VolumeUnit::mL);
  double vc = pe->GetPatient().GetVitalCapacity(VolumeUnit::mL);
  double ic = pe->GetPatient().GetInspiratoryCapacity(VolumeUnit::mL);
  double frc = pe->GetPatient().GetFunctionalResidualCapacity(VolumeUnit::mL);
  double irv = pe->GetPatient().GetInspiratoryReserveVolume(VolumeUnit::mL);
  double erv = pe->GetPatient().GetExpiratoryReserveVolume(VolumeUnit::mL);
  double rv = pe->GetPatient().GetResidualVolume(VolumeUnit::mL);

  pe->AdvanceModelTime(120, TimeUnit::s);

}
