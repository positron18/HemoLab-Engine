/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "engine/PulseConfiguration.h"
#include "engine/common/controller/CircuitManager.h"
#include "engine/common/controller/CompartmentManager.h"
#include "engine/common/controller/SubstanceManager.h"
#include "engine/common/system/physiology/NervousModel.h"
// Conditions
#include "cdm/engine/SEConditionManager.h"
// Actions
#include "cdm/engine/SEActionManager.h"
#include "cdm/engine/SEPatientActionCollection.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/patient/actions/SEBrainInjury.h"
// Dependent Systems
#include "cdm/system/physiology/SEBloodChemistrySystem.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/system/physiology/SEEnergySystem.h"
#include "cdm/system/physiology/SEPupillaryResponse.h"
#include "cdm/system/physiology/SEDrugSystem.h"
// CDM
#include "cdm/engine/SEEventManager.h"
#include "cdm/circuit/fluid/SEFluidCircuit.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarLength.h"
#include "cdm/properties/SEScalarNegative1To1.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarPressurePerVolume.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/utils/GeneralMath.h"
#include "cdm/utils/DataTrack.h"

//#define PROBE

namespace pulse
{
  NervousModel::NervousModel(Data& data) : NervousSystem(data.GetLogger()), Model(data)
  {
    Clear();
  }

  NervousModel::~NervousModel()
  {
    Clear();
  }

  void NervousModel::Clear()
  {
    NervousSystem::Clear();
    m_IntracranialSpace = nullptr;
    m_CSFProductAbsorptionPath = nullptr;
    m_BrainVasculatureCompliancePath = nullptr;
    m_BrainVasculatureResistancePath = nullptr;
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Initializes system properties to valid homeostatic values.
  ///
  /// \details
  /// For stabilization only!
  /// Called AFTER Setup when stabilizing a new patient
  //--------------------------------------------------------------------------------------------------
  void NervousModel::Initialize()
  {
    Model::Initialize();
    SetBaroreceptorFeedback(eSwitch::Off);
    SetChemoreceptorFeedback(eSwitch::Off);
    GetBaroreceptorHeartRateScale().SetValue(1.0);
    GetBaroreceptorHeartElastanceScale().SetValue(1.0);
    GetBaroreceptorResistanceScale().SetValue(1.0);
    GetBaroreceptorComplianceScale().SetValue(1.0);
    GetChemoreceptorHeartRateScale().SetValue(0.0);
    GetChemoreceptorHeartElastanceScale().SetValue(0.0);
    GetLeftEyePupillaryResponse().GetSizeModifier().SetValue(0);
    GetLeftEyePupillaryResponse().GetShapeModifier().SetValue(0);
    GetLeftEyePupillaryResponse().GetReactivityModifier().SetValue(0);
    GetRightEyePupillaryResponse().GetSizeModifier().SetValue(0);
    GetRightEyePupillaryResponse().GetShapeModifier().SetValue(0);
    GetRightEyePupillaryResponse().GetReactivityModifier().SetValue(0);

    // Set when feedback is turned on
    m_BaroreceptorEffectivenessParameter = 1.0;
    m_BaroreceptorSaturationStatus = false;
    m_PreviousBloodVolume_mL = 0.0;
    m_TargetHeartRate_Per_min = 0.0;
    m_TargetMeanArterialOxygenPressure_mmHg = 0;
    m_TargetMeanArterialCarbonDioxidePressure_mmHg = 0;
    m_TargetMeanArterialPressure_mmHg = 0.0;

    m_CSFAbsorptionRate_mLPermin = 0;
    m_CSFProductionRate_mlPermin = 0;
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Initializes the nervous specific quantities
  ///
  /// \details
  /// Called during both State loading and Patient Stabilization
  /// Pull and setup up our data (can be from other systems)
  /// Initialize will be called after this and can overwrite any of this data (only if stabilizing)
  //--------------------------------------------------------------------------------------------------
  void NervousModel::SetUp()
  {
    SetBaroreceptorFeedback(m_data.GetConfiguration().GetBaroreceptorFeedback());
    SetChemoreceptorFeedback(m_data.GetConfiguration().GetChemoreceptorFeedback());
    m_NormalizedGammaHeartRate = m_data.GetConfiguration().GetNormalizedHeartRateIntercept();
    m_NormalizedGammaElastance = m_data.GetConfiguration().GetNormalizedHeartElastanceIntercept();
    m_NormalizedGammaCompliance = m_data.GetConfiguration().GetNormalizedComplianceIntercept();
    m_NormalizedGammaResistance = m_data.GetConfiguration().GetNormalizedResistanceIntercept();
    m_NormalizedAlphaHeartRate = m_data.GetConfiguration().GetNormalizedHeartRateSympatheticSlope();
    m_NormalizedAlphaElastance = m_data.GetConfiguration().GetNormalizedHeartElastanceSympatheticSlope();
    m_NormalizedAlphaCompliance = m_data.GetConfiguration().GetNormalizedComplianceParasympatheticSlope();
    m_NormalizedAlphaResistance = m_data.GetConfiguration().GetNormalizedResistanceSympatheticSlope();
    m_NormalizedBetaHeartRate = m_data.GetConfiguration().GetNormalizedHeartRateParasympatheticSlope();

    if (m_data.GetConfiguration().IsCerebrospinalFluidEnabled())
      m_CSFProductAbsorptionPath = m_data.GetCircuits().GetActiveCardiovascularCircuit().GetPath(pulse::CerebrospinalFluidPath::GroundToIntracranialSpace1);
  }

  void NervousModel::AtSteadyState()
  {
    if (m_data.GetState() == EngineState::AtInitialStableState)
    {
      Info("Activating Chemoreceptors");
      SetChemoreceptorFeedback(m_data.GetConfiguration().GetChemoreceptorFeedback()); // The set-points (Baselines) get reset at the end of each stabilization period.
    }
    if (m_data.GetState() == EngineState::AtSecondaryStableState)
    {
      Info("Activating Baroreceptors");
      SetBaroreceptorFeedback(m_data.GetConfiguration().GetBaroreceptorFeedback());
    }
    SetBaroreceptorBaselines();
    SetChemoreceptorBaselines();
  }

  void NervousModel::SetBaroreceptorBaselines()
  {
    m_TargetMeanArterialPressure_mmHg = m_data.GetCardiovascular().GetMeanArterialPressure(PressureUnit::mmHg);
    m_PreviousBloodVolume_mL = m_data.GetCardiovascular().GetBloodVolume(VolumeUnit::mL);
  }

  void NervousModel::SetChemoreceptorBaselines()
  {
    m_TargetHeartRate_Per_min = m_data.GetCardiovascular().GetHeartRate(FrequencyUnit::Per_min);
    m_TargetMeanArterialOxygenPressure_mmHg = m_data.GetCardiovascular().GetMeanArterialOxygenPartialPressure(PressureUnit::mmHg);
    m_TargetMeanArterialCarbonDioxidePressure_mmHg = m_data.GetCardiovascular().GetMeanArterialCarbonDioxidePartialPressure(PressureUnit::mmHg);
  }

  void NervousModel::SetBaroreceptorFeedback(eSwitch s)
  {
    if (s == eSwitch::On && m_BaroreceptorFeedback == eSwitch::Off)
      SetBaroreceptorBaselines();
    SENervousSystem::SetBaroreceptorFeedback(s);
  }
  void NervousModel::SetChemoreceptorFeedback(eSwitch s)
  {
    if (s == eSwitch::On && m_ChemoreceptorFeedback == eSwitch::Off)
      SetChemoreceptorBaselines();
    SENervousSystem::SetChemoreceptorFeedback(s);
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Preprocess methods for the nervous system
  ///
  /// \details
  /// Computes nervous system regulation of the body.
  /// Baroreceptor and chemoreceptor feedback is computed and modifiers set in preparation for systems processing.
  //--------------------------------------------------------------------------------------------------
  void NervousModel::PreProcess()
  {
    // Zero out probes (or whatever default you want) as you can replace the probed value below
#ifdef PROBE
    m_data.GetDataTrack().Probe("totalSympatheticFraction", 0);
    m_data.GetDataTrack().Probe("ParaSympatheticFraction", 0);
    m_data.GetDataTrack().Probe("pressureDeviation_mmHg", 0);
    m_data.GetDataTrack().Probe("pressureDeviationFraction", 0);
    m_data.GetDataTrack().Probe("targetMeanArterialPressure_mmHg", 0);
    m_data.GetDataTrack().Probe("targettHeartRate_Per_min", 0);
    m_data.GetDataTrack().Probe("normalizedMAP", 0);
    m_data.GetDataTrack().Probe("effectivenessParameter", 0);
#endif
    // Look for any known overrides
    for (auto const& [name, modifier] : m_data.GetOverrides())
    {
      if (name == "CerebrospinalFluidAbsorptionRate")
      {
        m_CSFAbsorptionRate_mLPermin = Convert(modifier.value, VolumePerTimeUnit::GetCompoundUnit(modifier.unit), VolumePerTimeUnit::mL_Per_min);
        Info("CerebrospinalFluidAbsorptionRate override is " + cdm::to_string(m_CSFAbsorptionRate_mLPermin));
        continue;
      }
      if (name == "CerebrospinalFluidProductionRate")
      {
        m_CSFProductionRate_mlPermin = Convert(modifier.value, VolumePerTimeUnit::GetCompoundUnit(modifier.unit), VolumePerTimeUnit::mL_Per_min);
        Info("CerebrospinalFluidProductionRate override is " + cdm::to_string(m_CSFProductionRate_mlPermin));
        continue;
      }
      if (name == pulse::CerebrospinalFluidPath::IntracranialSpace1ToIntracranialSpace2)
      {
        Info("Compliance override is " + cdm::to_string(Convert(modifier.value, VolumePerPressureUnit::GetCompoundUnit(modifier.unit), VolumePerPressureUnit::mL_Per_mmHg)));
        // Print this out and manually make sure its what we want it to be.
        double c = m_data.GetCircuits().GetFluidPath(pulse::CerebrospinalFluidPath::IntracranialSpace1ToIntracranialSpace2)->GetCompliance(VolumePerPressureUnit::mL_Per_mmHg);
        Info("Compliance set to " + cdm::to_string(c));
        continue;
      }
    }

    BaroreceptorFeedback();
    ChemoreceptorFeedback();
    CerebralSpinalFluidUpdates();
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Nervous Process Step
  ///
  /// \details
  /// The only current Process-specific function checks the brain status to set events.
  //--------------------------------------------------------------------------------------------------
  void NervousModel::Process(bool /*solve_and_transport*/)
  {
    CheckBrainStatus();
    SetPupilEffects();
    ComputeExposedModelParameters();
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Nervous PostProcess Step
  ///
  /// \details
  /// Currently no nervous postprocess methods.
  //--------------------------------------------------------------------------------------------------
  void NervousModel::PostProcess(bool /*solve_and_transport*/)
  {

  }

  void NervousModel::ComputeExposedModelParameters()
  {

  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// The CSF pressure application function calculates the pressure applied to the brain due to CSF pressure.
  ///
  /// \details
  /// The pressure applied to the brain is dictated by the pressure in the intranial space.
  //--------------------------------------------------------------------------------------------------
  void NervousModel::CerebralSpinalFluidUpdates()
  {
    if (!m_data.GetConfiguration().IsCerebrospinalFluidEnabled())
      return;
    //Update CSF Production and Absorption Rates
    m_CSFProductAbsorptionPath->GetNextFlowSource().SetValue(m_CSFProductionRate_mlPermin - m_CSFAbsorptionRate_mLPermin, VolumePerTimeUnit::mL_Per_min);
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Calculates the baroreceptor feedback and sets the scaling parameters in the CDM
  ///
  /// \details
  /// The baroreceptor feedback function uses the current mean arterial pressure relative to the mean arterial
  /// pressure set-point in order to calculate the sympathetic and parasympathetic response fractions.
  /// These fractions are used to update the scaling parameters of heart rate, heart elastance, resistance and compliance
  /// for each time step.
  //--------------------------------------------------------------------------------------------------
  void NervousModel::BaroreceptorFeedback()
  {
    //First calculate the sympathetic and parasympathetic firing rates:
    double nu = 4 * m_data.GetConfiguration().GetResponseSlope();
    double meanArterialPressure_mmHg = m_data.GetCardiovascular().GetMeanArterialPressure(PressureUnit::mmHg);

    if (m_BaroreceptorFeedback == eSwitch::Off)
      SetBaroreceptorBaselines(); // If we are not active, reset our baselines every time step for minimal effect
    else
      m_TargetMeanArterialPressure_mmHg = m_data.GetCurrentPatient().GetMeanArterialPressureBaseline(PressureUnit::mmHg);

    //Adjusting the mean arterial pressure set-point to account for cardiovascular drug effects
    double meanArterialPressureCombinedBaseline_mmHg = m_TargetMeanArterialPressure_mmHg
      + m_data.GetDrugs().GetMeanBloodPressureChange(PressureUnit::mmHg)
      + m_data.GetEnergy().GetExerciseMeanArterialPressureDelta(PressureUnit::mmHg);

    // \todo Dampen Baroreceptor response due to sedation
    //double sedationDampeningEffect = m_data.GetDrugs().GetSedationLevel().GetValue() * 0.35; //maximum slope reduction of 35% - making that up right now
    //update nu - the slope response of the firing rate
    //nu *= (1 - sedationDampeningEffect);  TODO: Add this back when I have data for validation
    //Backout the pressure associated with the total sympathetic fraction from the last time step 
    // double cumulativeMeanArterialPressure_mmHg = pow(((1.0 / m_TotalSympatheticFraction) - 1.0), (1.0 / nu)) * meanArterialPressureCombinedBaseline_mmHg;
    // double deltaPressure_mmHg = meanArterialPressure_mmHg - m_LastMeanArterialPressure_mmHg;

    double totalSympatheticFraction = 1.0 / (1.0 + pow(meanArterialPressure_mmHg / meanArterialPressureCombinedBaseline_mmHg, nu));
    double parasympatheticFraction = 1.0 - totalSympatheticFraction;
    double normalizedMAP = meanArterialPressure_mmHg / meanArterialPressureCombinedBaseline_mmHg;
    double baroreceptorEffectivenessMax = 1.0;

    double heartRateEffectivenessScale;
    double heartElastanceEffectivenessScale;
    double resistanceEffectivenessScale;
    double complianceEffectivenessScale;

    // The "saturation" branch below is really a volume-loss (hemorrhage) decompensation response: it
    // selects its effectiveness from the blood-volume change direction. Non-hemorrhagic stressors such
    // as cold-water immersion can transiently drop MAP below the set-point (totalSympatheticFraction
    // >= 0.75) with no actual blood loss; in that case the volume-direction curves flip sign from
    // timestep to timestep, producing a negative heart-elastance scale that crushes contractility and
    // pins MAP low (a positive-feedback runaway). Only enter that decompensation regime when the
    // patient has actually lost a meaningful fraction of blood volume. Without volume loss we stay in
    // the normal proportional baroreflex, which still defends pressure. This leaves the hemorrhage
    // response (real, ongoing volume loss) unchanged.
    const double saturationVolumeLossFraction = 0.02; // tunable: min fractional blood-volume loss to allow saturation
    double bloodVolumeFractionLost = 0.0;
    if (m_data.GetCurrentPatient().HasBloodVolumeBaseline())
    {
      double bloodVolumeBaseline_mL = m_data.GetCurrentPatient().GetBloodVolumeBaseline(VolumeUnit::mL);
      double bloodVolume_mL = m_data.GetCardiovascular().GetBloodVolume(VolumeUnit::mL);
      bloodVolumeFractionLost = (bloodVolumeBaseline_mL - bloodVolume_mL) / bloodVolumeBaseline_mL;
    }
    bool volumeLossAllowsSaturation = bloodVolumeFractionLost > saturationVolumeLossFraction;

    // If we are on and stabilizing, we do not want to allow saturation.
    // Also stay out of saturation when there is no genuine blood-volume loss (see note above).
    if (totalSympatheticFraction < 0.75 || m_data.GetState() != EngineState::Active || !volumeLossAllowsSaturation)
    {
      if (m_BaroreceptorSaturationStatus)
      {
        m_BaroreceptorSaturationStatus = false;
        Info("Baroreceptors Resting ");
      }
      m_BaroreceptorEffectivenessParameter = 1.0;
      heartRateEffectivenessScale = m_BaroreceptorEffectivenessParameter;
      heartElastanceEffectivenessScale = m_BaroreceptorEffectivenessParameter;
      resistanceEffectivenessScale = m_BaroreceptorEffectivenessParameter;
      complianceEffectivenessScale = m_BaroreceptorEffectivenessParameter;
    }
    else //saturation achieved
    {
      if (!m_BaroreceptorSaturationStatus)
      {
        m_BaroreceptorSaturationStatus = true;
        Info("Baroreceptors Saturated at MAP of " + pulse::cdm::to_string(meanArterialPressure_mmHg) + " mmHg");
        Info("Baroreceptors meanArterialPressureCombinedBaseline_mmHg: " + pulse::cdm::to_string(meanArterialPressureCombinedBaseline_mmHg) + " mmHg");
      }
      if (normalizedMAP <= 0.985 && meanArterialPressure_mmHg >= 39)
      {
        //new baroreceptor effect curves
        if (m_PreviousBloodVolume_mL - m_data.GetCardiovascular().GetBloodVolume(VolumeUnit::mL) > 0)
        {
          m_BaroreceptorEffectivenessParameter = -normalizedMAP * 0.02; //0.03;
        }
        else
        {
          m_BaroreceptorEffectivenessParameter = normalizedMAP * 0.005;
          //m_BaroreceptorEffectivenessParameter = normalizedMAP * 0.0009; //Test
        }
      }
      else if (meanArterialPressure_mmHg > 35 && meanArterialPressure_mmHg < 38)
      {
        baroreceptorEffectivenessMax = 0.25;
        if (m_PreviousBloodVolume_mL - m_data.GetCardiovascular().GetBloodVolume(VolumeUnit::mL) > 0)
        {
          m_BaroreceptorEffectivenessParameter -= 0.00006;
          if (m_BaroreceptorEffectivenessParameter < -0.25)
          {
            m_BaroreceptorEffectivenessParameter = -0.25;
          }
        }
        else if (m_PreviousBloodVolume_mL - m_data.GetCardiovascular().GetBloodVolume(VolumeUnit::mL) < 0)
        {
            m_BaroreceptorEffectivenessParameter += 0.00002;
        }
        // keep previous parameter if blood volume is not decreasing.
      }
      else if (meanArterialPressure_mmHg <= 35 && meanArterialPressure_mmHg >= 33)
      {
        //last ditch effort
        //m_BaroreceptorEffectivenessParameter += 0.0001;
        m_BaroreceptorEffectivenessParameter = 0.0005;
      }
      else if (meanArterialPressure_mmHg < 33)
      {
        m_BaroreceptorEffectivenessParameter -= 0.00002;
      }
      else
      {
        m_BaroreceptorEffectivenessParameter -= 0.0001;

        if (m_BaroreceptorEffectivenessParameter < -0.25)
        {
          m_BaroreceptorEffectivenessParameter = -0.25;
        }
      }

      if(m_BaroreceptorEffectivenessParameter > baroreceptorEffectivenessMax)
      {
        m_BaroreceptorEffectivenessParameter = baroreceptorEffectivenessMax;
      }
      heartRateEffectivenessScale = -1.3 * m_BaroreceptorEffectivenessParameter;
      heartElastanceEffectivenessScale = 7.5 * m_BaroreceptorEffectivenessParameter;
      resistanceEffectivenessScale = m_BaroreceptorEffectivenessParameter;
      complianceEffectivenessScale = m_BaroreceptorEffectivenessParameter;
    }

#ifdef PROBE
    double pressureDeviation_mmHg = meanArterialPressure_mmHg - meanArterialPressureCombinedBaseline_mmHg;
    double pressureDeviationFraction = std::abs(pressureDeviation_mmHg) / meanArterialPressureCombinedBaseline_mmHg;

    m_data.GetDataTrack().Probe("totalSympatheticFraction", totalSympatheticFraction);
    m_data.GetDataTrack().Probe("ParaSympatheticFraction", parasympatheticFraction);
    m_data.GetDataTrack().Probe("pressureDeviation_mmHg", pressureDeviation_mmHg);
    m_data.GetDataTrack().Probe("pressureDeviationFraction", pressureDeviationFraction);
    m_data.GetDataTrack().Probe("targetMeanArterialPressure_mmHg", m_TargetMeanArterialPressure_mmHg);
    m_data.GetDataTrack().Probe("targettHeartRate_Per_min", m_TargetHeartRate_Per_min);
    m_data.GetDataTrack().Probe("normalizedMAP", normalizedMAP);
    m_data.GetDataTrack().Probe("effectivenessParameter", m_BaroreceptorEffectivenessParameter);
#endif

    //Calculate the normalized change in heart rate
    double normalizedHeartRate = GetBaroreceptorHeartRateScale().GetValue();
    double tauHeartRate_s = m_data.GetConfiguration().GetHeartRateDistributedTimeDelay(TimeUnit::s);
    double deltaNormalizedHeartRate = heartRateEffectivenessScale * (1.0 / tauHeartRate_s) * (-normalizedHeartRate + m_NormalizedAlphaHeartRate * totalSympatheticFraction - m_NormalizedBetaHeartRate * parasympatheticFraction + m_NormalizedGammaHeartRate) * m_data.GetTimeStep_s();
    normalizedHeartRate += deltaNormalizedHeartRate;
    GetBaroreceptorHeartRateScale().SetValue(normalizedHeartRate);

    //Calculate the normalized change in heart elastance
    double normalizedHeartElastance = GetBaroreceptorHeartElastanceScale().GetValue();
    double tauElastance_s = m_data.GetConfiguration().GetHeartElastanceDistributedTimeDelay(TimeUnit::s);
    double deltaNormalizedHeartElastance = heartElastanceEffectivenessScale * (1.0 / tauElastance_s) * (-normalizedHeartElastance + m_NormalizedAlphaElastance * totalSympatheticFraction + m_NormalizedGammaElastance) * m_data.GetTimeStep_s();
    normalizedHeartElastance += deltaNormalizedHeartElastance;
    GetBaroreceptorHeartElastanceScale().SetValue(normalizedHeartElastance);

    //Calculate the normalized change in flow resistance for any cardiovascular resistor
    double normalizedResistance = GetBaroreceptorResistanceScale().GetValue();
    double tauResistance_s = m_data.GetConfiguration().GetSystemicResistanceDistributedTimeDelay(TimeUnit::s);
    double deltaNormalizedResistance = resistanceEffectivenessScale * (1.0 / tauResistance_s) * (-normalizedResistance + m_NormalizedAlphaResistance * totalSympatheticFraction + m_NormalizedGammaResistance) * m_data.GetTimeStep_s();
    normalizedResistance += deltaNormalizedResistance;
    GetBaroreceptorResistanceScale().SetValue(normalizedResistance);

    //Calculate the normalized change in flow compliance for any cardiovascular compliance
    double normalizedCompliance = GetBaroreceptorComplianceScale().GetValue();
    double tauCompliance_s = m_data.GetConfiguration().GetVenousComplianceDistributedTimeDelay(TimeUnit::s);
    double deltaNormalizedCompliance = complianceEffectivenessScale * (1.0 / tauCompliance_s) * (-normalizedCompliance + m_NormalizedAlphaCompliance * parasympatheticFraction + m_NormalizedGammaCompliance) * m_data.GetTimeStep_s();
    normalizedCompliance += deltaNormalizedCompliance;
    GetBaroreceptorComplianceScale().SetValue(normalizedCompliance);

    m_PreviousBloodVolume_mL = m_data.GetCardiovascular().GetBloodVolume(VolumeUnit::mL);
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Checks metrics in the brain to determine events to be thrown
  ///
  /// \details
  /// Intracranial pressure is checked to determine if the patient has Intracranial Hyper/hypotension
  //--------------------------------------------------------------------------------------------------
  void NervousModel::CheckBrainStatus()
  {
    double icp_mmHg = m_data.GetCardiovascular().GetIntracranialPressure().GetValue(PressureUnit::mmHg);

    //Intracranial Hypertension
    if (icp_mmHg > 25.0) // \cite steiner2006monitoring
    {
      m_data.GetEvents().SetEvent(eEvent::IntracranialHypertension, true, m_data.GetSimulationTime());
    }
    else if (m_data.GetEvents().IsEventActive(eEvent::IntracranialHypertension) && icp_mmHg < 24.0)
    {
      m_data.GetEvents().SetEvent(eEvent::IntracranialHypertension, false, m_data.GetSimulationTime());
    }

    //Intracranial Hypotension
    if (icp_mmHg < 7.0) // \cite steiner2006monitoring
    {
      m_data.GetEvents().SetEvent(eEvent::IntracranialHypotension, true, m_data.GetSimulationTime());
    }
    else if (m_data.GetEvents().IsEventActive(eEvent::IntracranialHypotension) && icp_mmHg > 7.5)
    {
      m_data.GetEvents().SetEvent(eEvent::IntracranialHypertension, false, m_data.GetSimulationTime());
    }
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Calculates the chemoreceptor feedback and sets the scaling parameters in the CDM
  ///
  /// \details
  /// The chemoreceptor feedback function uses the current arterial partial pressure of oxygen and carbon dioxide
  /// relative to the partial pressure set-points in order to calculate response signal.
  /// The affected systems identify the signal and adjust accordingly. Note that chemoreception
  /// is currently built into the respiratory driver; therefore, the chemoreceptor feedback only sets CV modifiers.
  //--------------------------------------------------------------------------------------------------
  void NervousModel::ChemoreceptorFeedback()
  {
    if (m_ChemoreceptorFeedback != eSwitch::On)
      SetChemoreceptorBaselines(); // If we are not active, reset our baselines every time step for minimal effect
    else
      m_TargetHeartRate_Per_min = m_data.GetCurrentPatient().GetHeartRateBaseline(FrequencyUnit::Per_min);

    double normalized_pO2 = m_data.GetCardiovascular().GetMeanArterialOxygenPartialPressure(PressureUnit::mmHg) / m_TargetMeanArterialOxygenPressure_mmHg;
    double normalized_pCO2 = m_data.GetCardiovascular().GetMeanArterialCarbonDioxidePartialPressure(PressureUnit::mmHg) / m_TargetMeanArterialCarbonDioxidePressure_mmHg;

    // The chemoreceptor heart rate modification function shape parameters.
    // See NervousMethodology documentation for details.
    double amax = -0.1;
    double a50 = 0.5;
    double aeta = -12.;
    double bmax = 1.;
    double b50 = 1.7;
    double beta = 18;
    double cmax = 1.;
    double c50 = 0.65;
    double ceta = -20;
    double dmax = -0.1;
    double d50 = b50;
    double deta = -aeta;

    //Calculate the normalized change in heart rate
    // Maximum HR delta is 1.23 times baseline. The derivation of this maximum is described in the NervousMethodology documentation
    double maxHeartRateDelta = 1.23 * m_TargetHeartRate_Per_min;
    double modifier = GeneralMath::LogisticFunction(amax, a50, aeta, normalized_pCO2);
    modifier += GeneralMath::LogisticFunction(bmax, b50, beta, normalized_pCO2);
    modifier += GeneralMath::LogisticFunction(cmax, c50, ceta, normalized_pO2);
    modifier += GeneralMath::LogisticFunction(dmax, d50, deta, normalized_pO2);

    GetChemoreceptorHeartRateScale().SetValue(maxHeartRateDelta * modifier);

    // Calculate the normalized change in heart elastance
    double normalizedHeartElastance = 1.0;
    /// \todo Compute and apply chemoreceptor-mediated contractility changes
    GetChemoreceptorHeartElastanceScale().SetValue(normalizedHeartElastance);
  }

  //--------------------------------------------------------------------------------------------------
  /// \brief
  /// Sets pupil size and reactivity modifiers based on drug and TBI effects
  ///
  /// \details
  /// Modifiers are on a scale between -1 (for reduction in size/reactivity) and 1 (for increase)
  /// TBI effects are applied to the eye on the same side of the injury if localized or both if diffuse
  /// Drug and TBI pupil effects are simply summed together
  //--------------------------------------------------------------------------------------------------
  void NervousModel::SetPupilEffects()
  {
    // Get modifiers from Drugs
    double leftPupilSizeResponseLevel = m_data.GetDrugs().GetPupillaryResponse().GetSizeModifier().GetValue();
    double leftPupilReactivityResponseLevel = m_data.GetDrugs().GetPupillaryResponse().GetReactivityModifier().GetValue();
    double rightPupilSizeResponseLevel = leftPupilSizeResponseLevel;
    double rightPupilReactivityResponseLevel = leftPupilReactivityResponseLevel;

    // Calculate the TBI response
    if (m_data.GetActions().GetPatientActions().HasBrainInjury())
    {
      SEBrainInjury& b = m_data.GetActions().GetPatientActions().GetBrainInjury();

      if (b.GetSeverity().GetValue() > 0)
      {
        double icp_mmHg = m_data.GetCardiovascular().GetIntracranialPressure().GetValue(PressureUnit::mmHg);

        if (b.GetType() == eBrainInjury_Type::Diffuse)
        {
          leftPupilSizeResponseLevel += (1 / (1 + exp(-2.3 * (icp_mmHg - 22.5))));
          leftPupilReactivityResponseLevel += -.001 * pow(10, .3 * (icp_mmHg - 15));
          rightPupilSizeResponseLevel = leftPupilSizeResponseLevel;
          rightPupilReactivityResponseLevel = leftPupilReactivityResponseLevel;
        }
        else if (b.GetType() == eBrainInjury_Type::LeftFocal)
        {
          leftPupilSizeResponseLevel += (1 / (1 + exp(-2.3 * (icp_mmHg - 22.5))));
          leftPupilReactivityResponseLevel += -.001 * pow(10, .3 * (icp_mmHg - 15));
        }
        else if (b.GetType() == eBrainInjury_Type::RightFocal)
        {
          rightPupilSizeResponseLevel += (1 / (1 + exp(-2.3 * (icp_mmHg - 22.5))));
          rightPupilReactivityResponseLevel += -.001 * pow(10, .3 * (icp_mmHg - 15));
        }
      }
    }

    BLIM(leftPupilSizeResponseLevel, -1, 1);
    BLIM(leftPupilReactivityResponseLevel, -1, 1);
    BLIM(rightPupilSizeResponseLevel, -1, 1);
    BLIM(rightPupilReactivityResponseLevel, -1, 1);
    GetLeftEyePupillaryResponse().GetSizeModifier().SetValue(leftPupilSizeResponseLevel);
    GetLeftEyePupillaryResponse().GetReactivityModifier().SetValue(leftPupilReactivityResponseLevel);
    GetRightEyePupillaryResponse().GetSizeModifier().SetValue(rightPupilSizeResponseLevel);
    GetRightEyePupillaryResponse().GetReactivityModifier().SetValue(rightPupilReactivityResponseLevel);
  }
END_NAMESPACE