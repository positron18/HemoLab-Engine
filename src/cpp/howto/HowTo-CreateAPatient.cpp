/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "EngineHowTo.h"
#include "PulseEngine.h"

// Include the various types you will be using in your code
#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/patient/conditions/SEAcuteRespiratoryDistressSyndrome.h"
#include "cdm/compartment/SECompartmentManager.h"
#include "cdm/system/physiology/SEBloodChemistrySystem.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/system/physiology/SEEnergySystem.h"
#include "cdm/system/physiology/SERespiratorySystem.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/engine/SEConditionManager.h"
#include "cdm/engine/SEDataRequestTracker.h"
#include "cdm/engine/SEPatientConfiguration.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTemperature.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEFunctionVolumeVsTime.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarLength.h"

#include "cdm/utils/FileUtils.h"

bool PatientAPI(PhysiologyEngine& pe, SEDataRequestManager& drMgr)
{
  pe.GetLogger()->Info("Creating a patient using the patient API");
  SEPatientConfiguration pc;
  SEPatient& patient = pc.GetPatient();
  patient.SetName("Patient");
  //Patient sex is the only thing that is absolutely required to be set.
  //All value not explicitly set based or standard values or calculations.
  //If you do something out of bounds or set something you're not allowed to, it will alert you with a warning/error.
  patient.SetSex(ePatient_Sex::Female);
  // Jane
  //patient.GetAge().SetValue(18, TimeUnit::yr);
  //patient.GetWeight().SetValue(81, MassUnit::lb);
  //patient.GetHeight().SetValue(60, LengthUnit::in);
  //patient.GetBodyFatFraction().SetValue(0.179);
  //patient.GetDiastolicArterialPressureBaseline().SetValue(75, PressureUnit::mmHg);
  //patient.GetHeartRateBaseline().SetValue(58, FrequencyUnit::Per_min);
  //patient.GetRespirationRateBaseline().SetValue(19.5, FrequencyUnit::Per_min);
  //patient.GetSystolicArterialPressureBaseline().SetValue(118, PressureUnit::mmHg);

  // Carol
  //patient.GetAge().SetValue(49, TimeUnit::yr);
  //patient.GetWeight().SetValue(120, MassUnit::lb);
  //patient.GetHeight().SetValue(63, LengthUnit::in);
  //patient.GetBodyFatFraction().SetValue(0.219);
  //patient.GetDiastolicArterialPressureBaseline().SetValue(75, PressureUnit::mmHg);
  //patient.GetHeartRateBaseline().SetValue(58, FrequencyUnit::Per_min);
  //patient.GetRespirationRateBaseline().SetValue(19.5, FrequencyUnit::Per_min);
  //patient.GetSystolicArterialPressureBaseline().SetValue(118, PressureUnit::mmHg);

  // Pulse enforces  patient parameters according to the model chosen
  // If these bounds are exceeded the engine will not initialize
  // If you would like to experiment and disable the bounds, you may do so with the following flag
  //patient.GetWeight().SetValue(380, MassUnit::lb);
  //pc.DisableBounds(true);

  // You can save off the patient if you want to use it later
  patient.SerializeToFile("./test_results/howto/HowToCreateAPatient.cpp/patient.json");

  SEAcuteRespiratoryDistressSyndrome& ards = pc.GetConditions().GetAcuteRespiratoryDistressSyndrome();
  ards.GetSeverity(eLungCompartment::LeftLung).SetValue(0.9);
  ards.GetSeverity(eLungCompartment::RightLung).SetValue(0.9);

  drMgr.SetResultsFilename("./test_results/howto/HowToCreateAPatient.cpp/PatientAPI.csv");
  if (!pe.InitializeEngine(pc, &drMgr))
  {
    pe.GetLogger()->Error("Could not load state, check the error");
    return false;
  }

  // You can save off the initial patient state if you want to use it later
  pe.SerializeToFile("./states/HowToCreateAPatient@0s.json");

  if (!pe.AdvanceModelTime(30, TimeUnit::s))
  {
    pe.GetLogger()->Fatal("Unable to advance engine time");
    return false;
  }
  return true;
}

void PatientFile(PhysiologyEngine& pe, SEDataRequestManager& drMgr, const std::string& patientFile)
{
  pe.GetLogger()->Info("Creating a patient using patient file: " + patientFile);

  std::string base, ext;
  SplitFilenameExt(patientFile, base, ext);
  drMgr.SetResultsFilename("./test_results/howto/CreateAPatient.cpp/" + base + ".csv");

  SEPatientConfiguration pc;
  pc.SetPatientFile(patientFile);
  if (!pe.InitializeEngine(pc, &drMgr))
  {
    pe.GetLogger()->Fatal("Could stabilize this patient file");
    return;
  }

  if (!pe.AdvanceModelTime(30, TimeUnit::s))
  {
    pe.GetLogger()->Fatal("Unable to advance engine time");
    return;
  }
}

//--------------------------------------------------------------------------------------------------
/// \brief
/// Creating a patient
///
/// \details
/// Creating a customized patient in Pulse
//--------------------------------------------------------------------------------------------------
void HowToCreateAPatient()
{
  std::unique_ptr<PhysiologyEngine> pe = CreatePulseEngine();
  pe->GetLogger()->SetLogFile("./test_results/howto/CreateAPatient.cpp/HowTo_CreateAPatient.log");

  SEDataRequestManager drMgr(pe->GetLogger());
  drMgr.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("TidalVolume", VolumeUnit::mL);
  drMgr.CreatePhysiologyDataRequest("TotalLungVolume", VolumeUnit::mL);
  drMgr.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);

  // Create patients using the Pulse patient API
  if (!PatientAPI(*pe.get(), drMgr))
  {
    pe->GetLogger()->Fatal("Unable to create engine to specified patient parameters.");
    return;
  }

  // Use a patient file
  std::vector<std::string> patientFiles;
  ListFiles("./patients/", patientFiles, false);
  // ListFiles("./patients/Hemorrhage", patientFiles, false, "Group");
  for (std::string patientFile : patientFiles)
  {
    PatientFile(*pe.get(), drMgr, patientFile);
  }
}
