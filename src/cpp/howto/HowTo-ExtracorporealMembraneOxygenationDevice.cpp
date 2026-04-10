/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
#define _USE_MATH_DEFINES

#include "EngineHowTo.h"
#include "PulseEngine.h"

// Include the various types you will be using in your code
#include "cdm/compartment/SECompartmentManager.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/engine/SEConditionManager.h"
#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEDataRequestTracker.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/engine/SEPatientConfiguration.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/substance/SESubstanceFraction.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/SEExtracorporealMembraneOxygenationDevice.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/actions/SEExtracorporealMembraneOxygenationDeviceConfiguration.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarMassPerAmount.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarPressurePerVolume.h"
#include "cdm/properties/SEScalarPressureTimePerVolume.h"
#include "cdm/properties/SEScalarPressureTimePerVolumeArea.h"
#include "cdm/properties/SEScalarTemperature.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerPressure.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarVolumePerTimeArea.h"
#include "cdm/properties/SEScalarLengthPerTime.h"

//--------------------------------------------------------------------------------------------------
/// \brief
/// Usage for the ECMO
///
/// \details
/// Refer to the SEExtracorporealMembraneOxygenationDevice class
//--------------------------------------------------------------------------------------------------
void HowToExtracorporealMembraneOxygenationDevice()
{
  std::stringstream ss;
  // Create a Pulse Engine and load the standard patient
  std::unique_ptr<PhysiologyEngine> pe = CreatePulseEngine();
  pe->GetLogger()->SetLogFile("./test_results/howto/HowTo_ExtracorporealMembraneOxygenationDevice.cpp/HowTo_ExtracorporealMembraneOxygenationDevice.log");

  SEDataRequestManager drMgr(pe->GetLogger());
  drMgr.CreatePhysiologyDataRequest("BloodPH");
  drMgr.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
  drMgr.CreatePhysiologyDataRequest("CarbonDioxideSaturation", VolumeUnit::mL);
  drMgr.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::L_Per_min);
  drMgr.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("EndTidalCarbonDioxidePressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("Hematocrit");
  drMgr.CreatePhysiologyDataRequest("OxygenSaturation");
  drMgr.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("TidalVolume", VolumeUnit::mL);
  drMgr.CreatePhysiologyDataRequest("TotalPulmonaryVentilation", VolumePerTimeUnit::L_Per_min);
  drMgr.CreateSubstanceDataRequest("CarbonDioxide", "AlveolarTransfer", VolumePerTimeUnit::mL_Per_s);
  drMgr.CreateSubstanceDataRequest("Oxygen", "AlveolarTransfer", VolumePerTimeUnit::mL_Per_s);

  drMgr.CreateSubstanceDataRequest("Albumin", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("Bicarbonate", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("Calcium", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("CarbonDioxide", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("Chloride", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("Creatinine", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("Glucose", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("Lactate", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("Oxygen", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("Potassium", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("Sodium", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateSubstanceDataRequest("Urea", "BloodConcentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "CarbonDioxide", "PartialPressure", PressureUnit::mmHg);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Oxygen", "PartialPressure", PressureUnit::mmHg);

  // ECMO Data
  drMgr.CreateExtracorporealMembraneOxygenationDeviceDataRequest("BagVolume", VolumeUnit::mL);
  drMgr.CreateExtracorporealMembraneOxygenationDeviceDataRequest("BloodFlow", VolumePerTimeUnit::L_Per_s);
  drMgr.CreateExtracorporealMembraneOxygenationDeviceDataRequest("DrainagePressure", PressureUnit::mmHg);
  drMgr.CreateExtracorporealMembraneOxygenationDeviceDataRequest("HemoglobinConcentration", MassPerVolumeUnit::g_Per_dL);
  drMgr.CreateExtracorporealMembraneOxygenationDeviceDataRequest("InletOxygenSaturation");
  drMgr.CreateExtracorporealMembraneOxygenationDeviceDataRequest("InletPressure", PressureUnit::mmHg);
  drMgr.CreateExtracorporealMembraneOxygenationDeviceDataRequest("MembraneLungOxygenContribution", VolumePerTimeUnit::mL_Per_min);
  drMgr.CreateExtracorporealMembraneOxygenationDeviceDataRequest("MembraneLungCarbonDioxideContribution", VolumePerTimeUnit::mL_Per_min);
  drMgr.CreateExtracorporealMembraneOxygenationDeviceDataRequest("OutletOxygenSaturation");
  drMgr.CreateExtracorporealMembraneOxygenationDeviceDataRequest("TransmembranePressureGradient", PressureUnit::mmHg);

  // ECMO Compartment Data
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Inflow");
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Outflow");
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Volume", VolumeUnit::mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "PH");
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Albumin", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Bicarbonate", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Calcium", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "CarbonDioxide", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Chloride", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Creatinine", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Glucose", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Lactate", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Oxygen", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Potassium", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Sodium", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Urea", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "CarbonDioxide", "PartialPressure", PressureUnit::mmHg);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::InletProbe, "Oxygen", "PartialPressure", PressureUnit::mmHg);

  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Inflow");
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Outflow");
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Volume", VolumeUnit::mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "PH");
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Albumin", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Bicarbonate", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Calcium", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "CarbonDioxide", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Chloride", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Creatinine", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Glucose", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Lactate", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Oxygen", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Potassium", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Sodium", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Urea", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "CarbonDioxide", "PartialPressure", PressureUnit::mmHg);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Oxygen", "PartialPressure", PressureUnit::mmHg);

  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OxygenatorLiquid, "Inflow");
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OxygenatorLiquid, "Outflow");
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OxygenatorLiquid, "Volume", VolumeUnit::mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OxygenatorLiquid, "Sodium", "Concentration", MassPerVolumeUnit::g_Per_mL);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OxygenatorLiquid, "Oxygen", "Concentration", MassPerVolumeUnit::g_Per_L);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OxygenatorLiquid, "CarbonDioxide", "Concentration", MassPerVolumeUnit::g_Per_L);

  // Various Hb concentrations
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Hemoglobin", "Concentration", MassPerVolumeUnit::g_Per_L);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Carbaminohemoglobin", "Concentration", MassPerVolumeUnit::g_Per_L);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Carboxyhemoglobin", "Concentration", MassPerVolumeUnit::g_Per_L);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "OxyCarbaminohemoglobin", "Concentration", MassPerVolumeUnit::g_Per_L);
  drMgr.CreateLiquidCompartmentDataRequest(pulse::ExtracorporealMembraneOxygenationDeviceCompartment::OutletProbe, "Oxyhemoglobin", "Concentration", MassPerVolumeUnit::g_Per_L);

  drMgr.SetResultsFilename("./test_results/HowTo/HowTo_ExtracorporealMembraneOxygenationDevice.cpp/HowTo_ExtracorporealMembraneOxygenationDevice.csv");


  if (!pe->SerializeFromFile("./states/StandardMale@0s.json", &drMgr))
  {
    pe->GetLogger()->Error("Unable to load initial state file");
    return;
  }

  // Let's run for 30s to get a normal baseline
  pe->AdvanceModelTime(30.0, TimeUnit::s);
  pe->GetDataRequestTracker().LogRequestedValues();

  // Setup a VV ECMO device for respiratory support
  SEExtracorporealMembraneOxygenationDeviceConfiguration cfg(pe->GetLogger());
  SEExtracorporealMembraneOxygenationDeviceSettings& settings = cfg.GetSettings();
  settings.SetInletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation::RightFemoralVein);
  settings.SetOutletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation::InternalJugular);
  settings.GetPumpFlow().SetValue(4.5, VolumePerTimeUnit::L_Per_min);
  settings.GetOxygenRate().SetValue(250, VolumePerTimeUnit::L_Per_min);
  settings.GetCarbonDioxideRate().SetValue(200, VolumePerTimeUnit::L_Per_min);
  // Provide blood
  settings.GetBagVolume().SetValue(500, VolumeUnit::mL);
  settings.GetInfuserRate().SetValue(100.0, VolumePerTimeUnit::mL_Per_hr);
  const SESubstanceCompound* blood = pe->GetSubstanceManager().GetCompound("Blood");
  settings.SetBagCompound(*blood);
  // Set volumes
  settings.GetDrainageCannulaVolume().SetValue(40, VolumeUnit::mL);
  settings.GetReturnCannulaVolume().SetValue(50, VolumeUnit::mL);
  settings.GetDrainageLimbVolume().SetValue(100, VolumeUnit::mL);
  settings.GetReturnLimbVolume().SetValue(120, VolumeUnit::mL);
  settings.GetInfuserVolume().SetValue(1000, VolumeUnit::mL);
  settings.GetPumpVolume().SetValue(200, VolumeUnit::mL);
  settings.GetOxygenatorLiquidVolume().SetValue(300, VolumeUnit::mL);
  settings.GetInletProbeVolume().SetValue(5, VolumeUnit::mL);
  settings.GetOutletProbeVolume().SetValue(5, VolumeUnit::mL);
  // Set resistances
  settings.GetDrainageCannulaResistance().SetValue(1.0, PressureTimePerVolumeUnit::mmHg_s_Per_mL);
  settings.GetDrainageLimbResistance().SetValue(0.5, PressureTimePerVolumeUnit::mmHg_s_Per_mL);
  settings.GetOxygenatorResistance().SetValue(0.1, PressureTimePerVolumeUnit::mmHg_s_Per_mL);
  settings.GetReturnCannulaResistance().SetValue(1.0, PressureTimePerVolumeUnit::mmHg_s_Per_mL);
  settings.GetReturnLimbResistance().SetValue(0.5, PressureTimePerVolumeUnit::mmHg_s_Per_mL);

  pe->ProcessAction(cfg);

  pe->AdvanceModelTime(60.0, TimeUnit::s);
  pe->GetDataRequestTracker().LogRequestedValues();

  // Change to a VA ECMO device for cardiac and respiratory support
  settings.SetInletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation::RightFemoralVein);
  settings.SetOutletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation::RightSubclavianVein);
  settings.GetPumpFlow().SetValue(1.0, VolumePerTimeUnit::L_Per_min);
  settings.GetOxygenRate().SetValue(100, VolumePerTimeUnit::L_Per_min);
  settings.GetCarbonDioxideRate().SetValue(50, VolumePerTimeUnit::L_Per_min);
  // Provide saline
  settings.GetBagVolume().SetValue(500, VolumeUnit::mL);
  settings.GetInfuserRate().SetValue(100.0, VolumePerTimeUnit::mL_Per_hr);
  const SESubstanceCompound* saline = pe->GetSubstanceManager().GetCompound("Saline");
  settings.SetBagCompound(*saline);

  pe->ProcessAction(cfg);

  pe->AdvanceModelTime(60.0, TimeUnit::s);
  pe->GetDataRequestTracker().LogRequestedValues();

  pe->GetLogger()->Info("Finished");
}
