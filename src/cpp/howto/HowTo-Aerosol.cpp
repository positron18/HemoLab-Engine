/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "EngineHowTo.h"
#include "PulseEngine.h"

// Include the various types you will be using in your code
#include "cdm/compartment/SECompartmentManager.h"
#include "cdm/compartment/fluid/SEGasCompartment.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/compartment/tissue/SETissueCompartment.h"
#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEDataRequestTracker.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/engine/SELiquidCompartmentsSubstanceModification.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/system/physiology/SEBloodChemistrySystem.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/system/physiology/SERespiratorySystem.h"
#include "cdm/system/environment/SEEnvironmentalConditions.h"
#include "cdm/system/environment/conditions/SEInitialEnvironmentalConditions.h"
#include "cdm/system/environment/actions/SEChangeEnvironmentalConditions.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/substance/SESubstanceAerosol.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarLength.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTemperature.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "properties/SEHistogramFractionVsLength.h"

#include <numeric> // Required for std::accumulate

//--------------------------------------------------------------------------------------------------
/// \brief
/// Usage for the providing an breathable substance in the environment
///
/// \details
/// Refer to the SEEnvironment class
//--------------------------------------------------------------------------------------------------

class BreathHandler : public SEEventHandler
{
public:
  BreathHandler(PhysiologyEngine& pe) : SEEventHandler(), Pulse(pe) {}
  void HandleEvent(eEvent type, bool active) override
  {
    if (type == eEvent::StartOfInhale && active)
    {
      LeftMassPerBreath_ug.push_back(LeftMass_ug);
      RightMassPerBreath_ug.push_back(RightMass_ug);
      LeftMass_ug = 0;
      RightMass_ug = 0;
      RespirationRate_bpm.push_back(Pulse.GetRespiratorySystem()->GetRespirationRate(FrequencyUnit::Per_min));
      TidalVolume_mL.push_back(Pulse.GetRespiratorySystem()->GetTidalVolume(VolumeUnit::mL));
    }
  }
  PhysiologyEngine& Pulse;

  double LeftMass_ug=0;
  double RightMass_ug=0;

  std::vector<double> LeftMassPerBreath_ug;
  std::vector<double> RightMassPerBreath_ug;
  std::vector<double> RespirationRate_bpm;
  std::vector<double> TidalVolume_mL;
};

void HowToAerosol()
{
  std::stringstream ss;
  // Create a Pulse Engine and load the standard patient
  std::unique_ptr<PhysiologyEngine> pe = CreatePulseEngine();
  pe->GetLogger()->SetLogFile("./test_results/howto/HowToAerosol.cpp/HowToAerosol.log");
  pe->GetLogger()->Info("HowToAerosol");

  std::string subName = "Fentanyl";
  SEDataRequestManager drMgr(pe->GetLogger());
  drMgr.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
  drMgr.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);
  drMgr.CreatePhysiologyDataRequest("TidalVolume", VolumeUnit::mL);
  drMgr.CreatePhysiologyDataRequest("TotalLungVolume", VolumeUnit::mL);
  drMgr.CreatePhysiologyDataRequest("OxygenSaturation");

  drMgr.CreateLiquidCompartmentDataRequest("Mouth", subName, "MassDeposited", MassUnit::ug);
  drMgr.CreateLiquidCompartmentDataRequest("NasalCavity", subName, "MassDeposited", MassUnit::ug);
  drMgr.CreateLiquidCompartmentDataRequest("Pharynx", subName, "MassDeposited", MassUnit::ug);
  drMgr.CreateLiquidCompartmentDataRequest("Larynx", subName, "MassDeposited", MassUnit::ug);
  drMgr.CreateLiquidCompartmentDataRequest("Trachea", subName, "MassDeposited", MassUnit::ug);
  // Only leaf compartments have an aerosol counterpart
  drMgr.CreateLiquidCompartmentDataRequest("LeftConductingAirways", subName, "MassDeposited", MassUnit::ug);
  drMgr.CreateLiquidCompartmentDataRequest("RightConductingAirways", subName, "MassDeposited", MassUnit::ug);
  drMgr.CreateLiquidCompartmentDataRequest("LeftAlveoli", subName, "MassDeposited", MassUnit::ug);
  drMgr.CreateLiquidCompartmentDataRequest("RightAlveoli", subName, "MassDeposited", MassUnit::ug);

  drMgr.CreateSubstanceDataRequest(subName, "PlasmaConcentration", MassPerVolumeUnit::ug_Per_L);
  drMgr.CreateLiquidCompartmentDataRequest("LeftLungTissueIntracellular", subName, "Mass", MassUnit::ug);
  drMgr.CreateLiquidCompartmentDataRequest("RightLungTissueIntracellular", subName, "Mass", MassUnit::ug);
  drMgr.CreateLiquidCompartmentDataRequest("LeftLungTissueIntracellular", subName, "MassDeposited", MassUnit::ug);
  drMgr.CreateLiquidCompartmentDataRequest("RightLungTissueIntracellular", subName, "MassDeposited", MassUnit::ug);

  // Data to share between, get out of each run
  std::vector<double> leftDepositedMasses_ug;
  std::vector<double> rightDepositedMasses_ug;
  std::vector<double> leftDepositedPerBreathMasses_ug;
  std::vector<double> rightDepositedPerBreathMasses_ug;
  double envTV, envSys, envDia, envHR, envRR, envSpO2, envLDM, envRDM, envLTM, envRTM;
  double depTV, depSys, depDia, depHR, depRR, depSpO2, depLDM, depRDM, depLTM, depRTM;

  // Do a run using the environment to do deposition
  {
    drMgr.SetResultsFilename("./test_results/howto/HowToAerosol.cpp/HowToAerosol.env.csv");
    if (!pe->SerializeFromFile("./states/StandardMale@0s.json", &drMgr))
    {
      pe->GetLogger()->Error("Could not load state, check the error");
      return;
    }

    std::cout << "Mouth Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::Mouth)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "NasalCavity Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::NasalCavity)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "Pharynx Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::Pharynx)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "Larynx Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::Larynx)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "Trachea Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::Trachea)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "Left Anatomic Deadspace Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::LeftConductingAirways)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "Left Alveolar Deadspace Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::LeftAlveolarDeadSpace)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "Left Alveolar Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::LeftAlveoli)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "Right Anatomic Deadspace Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::RightConductingAirways)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "Right Alveolar Deadspace Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::RightAlveolarDeadSpace)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "Right Alveolar Volume(mL) " << pe->GetCompartments().GetGasCompartment(pulse::PulmonaryCompartment::RightAlveoli)->GetVolume(VolumeUnit::mL) << std::endl;
    std::cout << "Tidal Volume(mL) " << pe->GetRespiratorySystem()->GetTidalVolume(VolumeUnit::mL) << std::endl;
    std::cout << "RespirationRate(bpm) " << pe->GetRespiratorySystem()->GetRespirationRate(FrequencyUnit::Per_min) << std::endl;
    std::cout << "Functional Residual Capacity(mL) " << pe->GetPatient().GetFunctionalResidualCapacity(VolumeUnit::mL) << std::endl;

    BreathHandler handler(*pe);
    pe->GetEventManager().ForwardEvents(&handler);
    pe->AdvanceModelTime();

    const SESubstance* substance = pe->GetSubstanceManager().GetSubstance(subName);
    const SELiquidCompartment* left = pe->GetCompartments().GetLiquidCompartment(pulse::ExtravascularCompartment::LeftLungIntracellular);
    const SELiquidCompartment* right = pe->GetCompartments().GetLiquidCompartment(pulse::ExtravascularCompartment::RightLungIntracellular);

    SEChangeEnvironmentalConditions env(pe->GetLogger());
    SEEnvironmentalConditions& conditions = env.GetEnvironmentalConditions();
    SESubstanceAerosol& aa = conditions.GetAmbientAerosol(substance->GetName());
    aa.GetConcentration().SetValue(7, MassPerVolumeUnit::mg_Per_m3);
    aa.GetParticulateSizeDistribution().GetFraction().push_back(1.0);
    aa.GetParticulateSizeDistribution().GetLength().push_back(1.5);
    aa.GetParticulateSizeDistribution().GetLength().push_back(1.5);
    aa.GetParticulateSizeDistribution().SetLengthUnit(LengthUnit::um);
    pe->ProcessAction(env);

    pe->AdvanceModelTime();
    const SELiquidSubstanceQuantity* leftQ = left->GetSubstanceQuantity(*substance);
    const SELiquidSubstanceQuantity* rightQ = right->GetSubstanceQuantity(*substance);

    // Let's run for a time to gather up the amount deposited each time step
    double lastLeftQ = leftQ->GetMass(MassUnit::ug);
    double lastRightQ = rightQ->GetMass(MassUnit::ug);
    for (size_t i = 0; i < 50 * 120; i++)
    {
      pe->AdvanceModelTime();
      // Get the amount changed this time step
      double curLeftQ = leftQ->GetMassDeposited(MassUnit::ug);
      double curRightQ = rightQ->GetMassDeposited(MassUnit::ug);
      double leftIncQ = curLeftQ - lastLeftQ;
      double rightIncQ = curRightQ - lastRightQ;
      leftDepositedMasses_ug.push_back(leftIncQ);
      rightDepositedMasses_ug.push_back(rightIncQ);
      lastLeftQ = curLeftQ;
      lastRightQ = curRightQ;
      handler.LeftMass_ug += leftIncQ;
      handler.RightMass_ug += rightIncQ;
    }

    envTV = pe->GetRespiratorySystem()->GetTidalVolume(VolumeUnit::mL);
    envSys = pe->GetCardiovascularSystem()->GetSystolicArterialPressure(PressureUnit::mmHg);
    envDia = pe->GetCardiovascularSystem()->GetDiastolicArterialPressure(PressureUnit::mmHg);
    envHR = pe->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
    envRR = pe->GetRespiratorySystem()->GetRespirationRate(FrequencyUnit::Per_min);
    envSpO2 = pe->GetBloodChemistrySystem()->GetOxygenSaturation();
    envLDM = leftQ->GetMassDeposited(MassUnit::ug);
    envRDM = rightQ->GetMassDeposited(MassUnit::ug);
    envLTM = leftQ->GetMass(MassUnit::ug);
    envRTM = rightQ->GetMass(MassUnit::ug);

    leftDepositedPerBreathMasses_ug = handler.LeftMassPerBreath_ug;
    rightDepositedPerBreathMasses_ug = handler.RightMassPerBreath_ug;

    pe->GetLogger()->Info(std::stringstream() << "Brain Concentration : " << pe->GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::Brain)->GetSubstanceQuantity(*substance)->GetConcentration(MassPerVolumeUnit::ug_Per_mL) << "ug/mL");
    pe->GetLogger()->Info(std::stringstream() << "Brain Intracellular Concentration : " << pe->GetCompartments().GetTissueCompartment(pulse::TissueCompartment::Brain)->GetIntracellular().GetSubstanceQuantity(*substance)->GetConcentration(MassPerVolumeUnit::ug_Per_mL) << "ug/mL");
    pe->GetLogger()->Info(std::stringstream() << "Brain Extracellular Concentration : " << pe->GetCompartments().GetTissueCompartment(pulse::TissueCompartment::Brain)->GetExtracellular().GetSubstanceQuantity(*substance)->GetConcentration(MassPerVolumeUnit::ug_Per_mL) << "ug/mL");

  }

  // Do a run using the deposition masses from the environment per time step
  {
    drMgr.SetResultsFilename("./test_results/howto/HowToAerosol.cpp/HowToAerosol.dep.csv");
    if (!pe->SerializeFromFile("./states/StandardMale@0s.json", &drMgr))
    {
      pe->GetLogger()->Error("Could not load state, check the error");
      return;
    }

    const SESubstance* substance = pe->GetSubstanceManager().GetSubstance(subName);
    const SELiquidCompartment* left = pe->GetCompartments().GetLiquidCompartment(pulse::ExtravascularCompartment::LeftLungIntracellular);
    const SELiquidCompartment* right = pe->GetCompartments().GetLiquidCompartment(pulse::ExtravascularCompartment::RightLungIntracellular);

    const SELiquidSubstanceQuantity* leftQ = left->GetSubstanceQuantity(*substance);
    const SELiquidSubstanceQuantity* rightQ = right->GetSubstanceQuantity(*substance);

    pe->AdvanceModelTime();

    SELiquidCompartmentsSubstanceModification deposition;
    auto& LeftDeposition = deposition.GetModifier("LeftLungTissueIntracellular", subName);
    auto& RightDeposition = deposition.GetModifier("RightLungTissueIntracellular", subName);
    for (size_t i = 0; i < leftDepositedMasses_ug.size(); i++)
    {
      LeftDeposition.MassIncrement.SetValue(leftDepositedMasses_ug[i], MassUnit::ug);
      RightDeposition.MassIncrement.SetValue(rightDepositedMasses_ug[i], MassUnit::ug);
      pe->ProcessAction(deposition);
      pe->AdvanceModelTime();
    }
    
    depTV = pe->GetRespiratorySystem()->GetTidalVolume(VolumeUnit::mL);
    depSys = pe->GetCardiovascularSystem()->GetSystolicArterialPressure(PressureUnit::mmHg);
    depDia = pe->GetCardiovascularSystem()->GetDiastolicArterialPressure(PressureUnit::mmHg);
    depHR = pe->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
    depRR = pe->GetRespiratorySystem()->GetRespirationRate(FrequencyUnit::Per_min);
    depSpO2 = pe->GetBloodChemistrySystem()->GetOxygenSaturation();
    depLDM = leftQ->GetMassDeposited(MassUnit::ug);
    depRDM = rightQ->GetMassDeposited(MassUnit::ug);
    depLTM = leftQ->GetMass(MassUnit::ug);
    depRTM = rightQ->GetMass(MassUnit::ug);
  }

  pe->GetLogger()->Info(std::stringstream() << "Tidal Volume(mL) : " << envTV << " vs. " << depTV);
  pe->GetLogger()->Info(std::stringstream() << "Systolic Pressure(mmHg) : " << envSys << " vs. " << depSys);
  pe->GetLogger()->Info(std::stringstream() << "Diastolic Pressure(mmHg) : " << envDia << " vs. " << depDia);
  pe->GetLogger()->Info(std::stringstream() << "Heart Rate(bpm) : " << envHR << " vs. " << depHR);
  pe->GetLogger()->Info(std::stringstream() << "Respiration Rate(bpm) : " << envRR << " vs. " << depRR);
  pe->GetLogger()->Info(std::stringstream() << "Oxygen Saturation : " << envSpO2 << " vs. " << depSpO2);
  pe->GetLogger()->Info(std::stringstream() << "Left Deposited(ug) : " << envLDM << " vs. " << depLDM);
  pe->GetLogger()->Info(std::stringstream() << "Right Deposited(ug) : " << envRDM << " vs. " << depRDM);
  pe->GetLogger()->Info(std::stringstream() << "Left Total(ug) : " << envLTM << " vs. " << depLTM);
  pe->GetLogger()->Info(std::stringstream() << "Right Total(ug) : " << envRTM << " vs. " << depRTM);

  // Do a run using the deposition masses from the environment where we deposit mass at the start of each inhale
  {
    drMgr.SetResultsFilename("./test_results/howto/HowToAerosol.cpp/HowToAerosol.dep.eob.csv");
    if (!pe->SerializeFromFile("./states/StandardMale@0s.json", &drMgr))
    {
      pe->GetLogger()->Error("Could not load state, check the error");
      return;
    }

    const SESubstance* substance = pe->GetSubstanceManager().GetSubstance(subName);
    const SELiquidCompartment* left = pe->GetCompartments().GetLiquidCompartment(pulse::ExtravascularCompartment::LeftLungIntracellular);
    const SELiquidCompartment* right = pe->GetCompartments().GetLiquidCompartment(pulse::ExtravascularCompartment::RightLungIntracellular);

    const SELiquidSubstanceQuantity* leftQ = left->GetSubstanceQuantity(*substance);
    const SELiquidSubstanceQuantity* rightQ = right->GetSubstanceQuantity(*substance);

    SELiquidCompartmentsSubstanceModification deposition;
    auto& LeftDeposition = deposition.GetModifier("LeftLungTissueIntracellular", subName);
    auto& RightDeposition = deposition.GetModifier("RightLungTissueIntracellular", subName);
    size_t breaths = 0;
    while (breaths < leftDepositedPerBreathMasses_ug.size())
    {
      if (breaths == 0 || pe->GetEventManager().IsEventActive(eEvent::StartOfInhale))
      {
        LeftDeposition.MassIncrement.SetValue(leftDepositedPerBreathMasses_ug[breaths], MassUnit::ug);
        RightDeposition.MassIncrement.SetValue(rightDepositedPerBreathMasses_ug[breaths], MassUnit::ug);
        pe->ProcessAction(deposition);
        breaths++;
      }
      pe->AdvanceModelTime();
    }
    pe->AdvanceModelTime(10, TimeUnit::s);

    depTV = pe->GetRespiratorySystem()->GetTidalVolume(VolumeUnit::mL);
    depSys = pe->GetCardiovascularSystem()->GetSystolicArterialPressure(PressureUnit::mmHg);
    depDia = pe->GetCardiovascularSystem()->GetDiastolicArterialPressure(PressureUnit::mmHg);
    depHR = pe->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
    depRR = pe->GetRespiratorySystem()->GetRespirationRate(FrequencyUnit::Per_min);
    depSpO2 = pe->GetBloodChemistrySystem()->GetOxygenSaturation();
    depLDM = leftQ->GetMassDeposited(MassUnit::ug);
    depRDM = rightQ->GetMassDeposited(MassUnit::ug);
    depLTM = leftQ->GetMass(MassUnit::ug);
    depRTM = rightQ->GetMass(MassUnit::ug);
  }

  pe->GetLogger()->Info(std::stringstream() << "Tidal Volume(mL) : " << envTV << " vs. " << depTV);
  pe->GetLogger()->Info(std::stringstream() << "Systolic Pressure(mmHg) : " << envSys << " vs. " << depSys);
  pe->GetLogger()->Info(std::stringstream() << "Diastolic Pressure(mmHg) : " << envDia << " vs. " << depDia);
  pe->GetLogger()->Info(std::stringstream() << "Heart Rate(bpm) : " << envHR << " vs. " << depHR);
  pe->GetLogger()->Info(std::stringstream() << "Respiration Rate(bpm) : " << envRR << " vs. " << depRR);
  pe->GetLogger()->Info(std::stringstream() << "Oxygen Saturation : " << envSpO2 << " vs. " << depSpO2);
  pe->GetLogger()->Info(std::stringstream() << "Left Deposited(ug) : " << envLDM << " vs. " << depLDM);
  pe->GetLogger()->Info(std::stringstream() << "Right Deposited(ug) : " << envRDM << " vs. " << depRDM);
  pe->GetLogger()->Info(std::stringstream() << "Left Total(ug) : " << envLTM << " vs. " << depLTM);
  pe->GetLogger()->Info(std::stringstream() << "Right Total(ug) : " << envRTM << " vs. " << depRTM);
  
  pe->GetLogger()->Info("Finished");
}
