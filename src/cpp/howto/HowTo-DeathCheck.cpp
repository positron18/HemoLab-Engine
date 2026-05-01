/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "EngineHowTo.h"
#include "PulseEngine.h"

// Include the various types you will be using in your code
#include "cdm/engine/SEAdvanceHandler.h"
#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEDataRequestTracker.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/compartment/SECompartmentManager.h"
#include "cdm/patient/actions/SESubstanceBolus.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/system/physiology/SEBloodChemistrySystem.h"
#include "cdm/system/physiology/SERespiratorySystem.h"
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

class DeathCheck : public SEAdvanceHandler, public SEEventHandler
{
public:

  DeathCheck(PhysiologyEngine& pe)
  {
    m_Pulse = &pe;
  }
  void HandleEvent(eEvent e, bool active, const SEScalarTime* simTime) override
  {
    if (e == eEvent::BrainOxygenDeficit)
    {
      if (active)
      {
        m_BrainO2Deficit = true;
        m_StartOfBrainO2Deficit_s = simTime->GetValue(TimeUnit::s);
      }
      else
      {
        m_BrainO2Deficit = false;
        m_StartOfBrainO2Deficit_s = 0;
      }
    }
    
    if (e == eEvent::MyocardiumOxygenDeficit && active)
    {
      if (active)
      {
        m_MyocardiumO2Deficit = true;
        m_StartOfMyocardiumO2Deficit_s = simTime->GetValue(TimeUnit::s);
      }
      else
      {
        m_MyocardiumO2Deficit = false;
        m_StartOfMyocardiumO2Deficit_s = 0;
      }
    }
  }

  void OnAdvance(double time_s) override
  {
    if (m_BrainO2Deficit && (time_s - m_StartOfBrainO2Deficit_s) > 180)
    {
      m_TimeOfDeath_s = time_s;
      m_CauseOfDeath = "Death from a brain O2 deficit";
      m_Pulse->Warning(m_CauseOfDeath);
    }
    if (m_MyocardiumO2Deficit && (time_s - m_StartOfMyocardiumO2Deficit_s) > 180)
    {
      m_TimeOfDeath_s = time_s;
      m_CauseOfDeath = "Death from a myocardium O2 deficit";
      m_Pulse->Warning(m_CauseOfDeath);
    }
    double spO2 = m_Pulse->GetBloodChemistrySystem()->GetOxygenSaturation();
    if (spO2 < 0.55)
      m_SpO2Deficit = true;
    else
      m_SpO2Deficit = false;

    double rr = m_Pulse->GetRespiratorySystem()->GetRespirationRate(FrequencyUnit::Per_min);

  }

protected:
  PhysiologyEngine* m_Pulse;
  double m_TimeOfDeath_s = 0;
  std::string m_CauseOfDeath = "";
  bool m_BrainO2Deficit = false;
  double m_StartOfBrainO2Deficit_s = 0;
  bool m_MyocardiumO2Deficit = false;
  double m_StartOfMyocardiumO2Deficit_s = 0;
  bool m_SpO2Deficit = false;
  double m_StartOfSpO2Deficit_s = 0;

};

//--------------------------------------------------------------------------------------------------
/// \brief
/// Usage for checking for death of a patient
//--------------------------------------------------------------------------------------------------
void HowToDeathCheck()
{
  // Create the engine and load the patient
  std::unique_ptr<PhysiologyEngine> pe = CreatePulseEngine();
  pe->GetLogger()->SetLogFile("./test_results/howto/HowTo_DeathCheck.cpp/HowTo_DeathCheck.log");
  pe->GetLogger()->Info("HowTo_DeathCheck");

  // Create data requests for each value that should be written to the output log as the engine is executing
  SEDataRequestManager drMgr(pe->GetLogger());
  drMgr.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::mL_Per_min);
  drMgr.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("OxygenSaturation");
  drMgr.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Brain, "Oxygen", "PartialPressure");

  drMgr.SetResultsFilename("./test_results/howto/HowTo_DeathCheck.cpp/HowTo_DeathCheck.csv");

  if (!pe->SerializeFromFile("./states/StandardMale@0s.json", &drMgr))
  {
    pe->GetLogger()->Error("Could not load state, check the error");
    return;
  }
  DeathCheck deathCheck(*pe);
  pe->SetAdvanceHandler(&deathCheck);
  pe->GetEventManager().ForwardEvents(&deathCheck);

  // Advance some time to get some resting data
  pe->AdvanceModelTime(30, TimeUnit::s);

  SESubstanceBolus bolus(*pe->GetSubstanceManager().GetSubstance("Oversedation"));
  bolus.GetConcentration().SetValue(500, MassPerVolumeUnit::ug_Per_mL);
  bolus.GetDose().SetValue(0.1, VolumeUnit::mL);
  bolus.SetAdminRoute(eSubstanceAdministration_Route::Intravenous);
  pe->ProcessAction(bolus);

  pe->AdvanceModelTime(900, TimeUnit::s);
  pe->GetLogger()->Info("Finished");
}
