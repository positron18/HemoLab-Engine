/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/io/protobuf/PBEvents.h"

SEEventManager::SEEventManager(Logger* logger) : Loggable(logger)
{
  Clear();
}

SEEventManager::~SEEventManager()
{

}

void SEEventManager::Clear()
{
  m_Events.clear();
  m_EventHandler = nullptr;
}

const SEEventChange* SEEventManager::GetEvent(eEvent e) const
{
  for (const SEEventChange& ec : m_Events)
  {
    if (ec.m_Event == e)
      return &ec;
  }
  return nullptr;
}
SEEventChange& SEEventManager::GetEvent(eEvent e)
{
  for (SEEventChange& ec : m_Events)
  {
    if (ec.m_Event == e)
      return ec;
  }
  m_Events.push_back(SEEventChange(e, false));
  return m_Events.back();
}

void SEEventManager::SetEvent(eEvent type, bool active)
{
  SEEventChange& ec = GetEvent(type);
  bool previous_activity = ec.m_Active;
  ec.m_Active = active;

  if (active != previous_activity)
  {
    ec.m_Duration_s = 0; // Activity changed, reset our duration
    m_ss.str("");
    m_ss << "[Event " << eEvent_Name(type) <<" " << active << "] ";
    if (active)
    {
      switch (type)
      {
      case eEvent::Antidiuresis:
        m_ss << " Patient has Antidiuresis";
        break;
      case eEvent::Bradycardia:
        m_ss << " Patient has Bradycardia";
        break;
      case eEvent::Bradypnea:
        m_ss << " Patient has Bradypnea";
        break;
      case eEvent::BrainOxygenDeficit:
        m_ss << " Oxygen tension in the brain is dangerously low";
        break;
      case eEvent::CardiacArrest:
        m_ss << " Patient has Cardiac Arrest";
        break;
      case eEvent::CardiogenicShock:
        m_ss << " Patient has Cardiogenic Shock";
        break;
      case eEvent::CardiovascularCollapse:
        m_ss << " Patient has low blood pressure and the vasculature has collapsed";
        break;
      case eEvent::CriticalBrainOxygenDeficit:
        m_ss << " Oxygen tension in the brain is critically low";
        break;
      case eEvent::Diuresis:
        m_ss << " Patient has entered Diuresis";
        break;
      case eEvent::Fasciculation:
        m_ss << "Patient has Fasciculation";
        break;
      case eEvent::Fatigue:
        m_ss << "Patient has Fatigue";
        break;
      case eEvent::FunctionalIncontinence:
        m_ss << " Patient has involuntarily emptied their bladder";
        break;
      case eEvent::Hypercapnia:
        m_ss << " Patient has Hypercapnia";
        break;
      case eEvent::Hyperglycemia:
        m_ss << " Patient has Hyperglycemia";
        break;
      case eEvent::Hypernatremia:
        m_ss << " Patient has Hypernatremia";
        break;
      case eEvent::Hyperthermia:
        m_ss << " Patient is Hyperthermic";
        break;
      case eEvent::Hypoglycemia:
        m_ss << " Patient has Hypoglycemia";
        break;
      case eEvent::Hyponatremia:
        m_ss << " Patient has Hyponatremia";
        break;
      case eEvent::Hypothermia:
        m_ss << " Patient is Hypothermic";
        break;
      case eEvent::Hypoxia:
        m_ss << " Patient has Hypoxia";
        break;
      case eEvent::HypovolemicShock:
        m_ss << " Patient is in Hypovolemic Shock";
        break;
      case eEvent::IntracranialHypertension:
        m_ss << " Patient has Intracranial Hypertension";
        break;
      case eEvent::IntracranialHypotension:
        m_ss << " Patient has Intracranial Hypotension";
        break;
      case eEvent::IrreversibleState:
        m_ss << " Patient has entered irreversible state";
        break;
      case eEvent::Ketoacidosis:
        m_ss << " Patient has Ketoacidosis";
        break;
      case eEvent::LacticAcidosis:
        m_ss << " Patient has LacticAcidosis";
        break;
      case eEvent::MassiveHemothorax:
        m_ss << " Patient has Massive Hemothorax";
        break;
      case eEvent::MaximumPulmonaryVentilationRate:
        m_ss << " Patient's Respiratory Driver has exceeded the maximum target pulmonary ventilation rate, setting value to the maximum allowable rate";
        break;
      case eEvent::MediumHemothorax:
        m_ss << " Patient has Medium Hemothorax";
        break;
      case eEvent::MetabolicAcidosis:
        m_ss << " The patient is in a state of metabolic acidosis";
        break;
      case eEvent::MetabolicAlkalosis:
        m_ss << " The patient is in a state of metabolic alkalosis";
        break;
      case eEvent::MildDehydration:
        m_ss << " The patient is in a state of mild dehydration";
        break;
      case eEvent::MinimalHemothorax:
        m_ss << " Patient has Minimal Hemothorax";
        break;
      case eEvent::ModerateDehydration:
        m_ss << " The patient is in a state of moderate dehydration";
        break;
      case eEvent::ModerateHyperoxemia:
        m_ss << " The patient is in a state of moderate hyperoxemia";
        break;
      case eEvent::ModerateHypocapnia:
        m_ss << " The patient is in a state of moderate hypocapnia";
        break;
      case eEvent::MyocardiumOxygenDeficit:
        m_ss << " The patient's heart is not receiving enough oxygen";
        break;
      case eEvent::Natriuresis:
        m_ss << " Patient has Natriuresis";
        break;
      case eEvent::NutritionDepleted:
        m_ss << " Patient has depleted all nutrition in body";
        break;
      case eEvent::RenalHypoperfusion:
        m_ss << " Patient has Renal Hypoperfusion";
        break;
      case eEvent::RespiratoryAcidosis:
        m_ss << " Patient has Respiratory Acidosis";
        break;
      case eEvent::RespiratoryAlkalosis:
        m_ss << " Patient has Respiratory Alkalosis";
        break;
      case eEvent::SevereDehydration:
        m_ss << " The patient is in a state of severe dehydration";
        break;
      case eEvent::SevereHyperoxemia:
        m_ss << " The patient is in a state of moderate hyperoxemia";
        break;
      case eEvent::SevereHypocapnia:
        m_ss << " The patient is in a state of severe hypocapnia";
        break;
      case eEvent::Stabilizing:
        m_ss << " Engine is stabilizing";
        break;
      case eEvent::Tachycardia:
        m_ss << " Patient has Tachycardia";
        break;
      case eEvent::Tachypnea:
        m_ss << " Patient has Tachypnea";
        break;
      case eEvent::StartOfCardiacCycle:
      case eEvent::StartOfExhale:
      case eEvent::StartOfInhale:
        m_ss.str("");// make m_ss empty and nothing will be logged, this event does not need to get logged each activation
        break;
      // Supplemental Oxygen
      case eEvent::SupplementalOxygenBottleExhausted:
        m_ss << "Supplemental oxygen bottle is exhausted";
        break;
      case eEvent::NonRebreatherMaskOxygenBagEmpty:
        m_ss << "Non-rebreather mask oxygen bag is empty";
        break;
      // Anesthesia Machine
      case eEvent::AnesthesiaMachineOxygenBottleOneExhausted:
        m_ss << "Anesthesia Machine Oxygen Bottle 1 has been exhausted";
        break;
      case eEvent::AnesthesiaMachineOxygenBottleTwoExhausted:
        m_ss << "Anesthesia Machine Oxygen Bottle 2 has been exhausted";
        break;
      case eEvent::AnesthesiaMachineReliefValveActive:
        m_ss << "Anesthesia Machine Relief valve active - pressure exceeded";
        break;
      // Mechanical Ventilator
      case eEvent::MechanicalVentilatorReliefValveActive:
        m_ss << "Mechanical Ventilator Relief valve active - pressure exceeded";
        break;
      // Mechanical Ventilator Alarms
      case eEvent::ApneaTimeAlarmTriggered:
        m_ss << " Apnea Time Alarm Triggered - No breath detected within specified time interval";
        break;
      case eEvent::AutoPositiveEndExpiratoryPressureAlarmTriggered:
        m_ss << " Auto PEEP Alarm Triggered - Air trapping (intrinsic PEEP) has exceeded threshold";
        break;
      case eEvent::CircuitLeakAlarmTriggered:
        m_ss << " Circuit Leak Alarm Triggered - Circuit leak fraction has exceeded threshold";
        break;
      case eEvent::HighEndTidalCarbonDioxideAlarmTriggered:
        m_ss << " High End-Tidal CO2 Alarm Triggered - End-tidal CO2 pressure has exceeded high threshold";
        break;
      case eEvent::HighMinuteVentilationAlarmTriggered:
        m_ss << " High Minute Ventilation Alarm Triggered - Minute ventilation has exceeded high threshold";
        break;
      case eEvent::HighOxygenSaturationAlarmTriggered:
        m_ss << " High Oxygen Saturation Alarm Triggered - Oxygen saturation has exceeded high threshold";
        break;
      case eEvent::HighPositiveEndExpiratoryPressureAlarmTriggered:
        m_ss << " High PEEP Alarm Triggered - PEEP has exceeded high threshold";
        break;
      case eEvent::HighPressureAlarmTriggered:
        m_ss << " High Pressure Alarm Triggered - Airway pressure (PIP) has exceeded high threshold";
        break;
      case eEvent::HighRespiratoryRateAlarmTriggered:
        m_ss << " High Respiratory Rate Alarm Triggered - Respiratory rate has exceeded high threshold";
        break;
      case eEvent::HighTidalVolumeAlarmTriggered:
        m_ss << " High Tidal Volume Alarm Triggered - Tidal volume has exceeded high threshold";
        break;
      case eEvent::LowEndTidalCarbonDioxideAlarmTriggered:
        m_ss << " Low End-Tidal CO2 Alarm Triggered - End-tidal CO2 pressure has fallen below low threshold";
        break;
      case eEvent::LowMinuteVentilationAlarmTriggered:
        m_ss << " Low Minute Ventilation Alarm Triggered - Minute ventilation has fallen below low threshold";
        break;
      case eEvent::LowOxygenSaturationAlarmTriggered:
        m_ss << " Low Oxygen Saturation Alarm Triggered - Oxygen saturation has fallen below low threshold";
        break;
      case eEvent::LowPositiveEndExpiratoryPressureAlarmTriggered:
        m_ss << " Low PEEP Alarm Triggered - PEEP has fallen below low threshold";
        break;
      case eEvent::LowPressureAlarmTriggered:
        m_ss << " Low Pressure Alarm Triggered - Airway pressure (PIP) has fallen below low threshold";
        break;
      case eEvent::LowTidalVolumeAlarmTriggered:
        m_ss << " Low Tidal Volume Alarm Triggered - Tidal volume has fallen below low threshold";
        break;
      case eEvent::OxygenSupplyFailureAlarmTriggered:
        m_ss << " Oxygen Supply Failure Alarm Triggered - Measured FiO2 has fallen below threshold indicating oxygen supply failure";
        break;
      default:
        m_ss << " Engine has entered state : " << eEvent_Name(type);
      }
    }
    else
    {
      switch (type)
      {
      case eEvent::Antidiuresis:
        m_ss << " Patient no longer is in Antidiuresis";
        break;
      case eEvent::Bradycardia:
        m_ss << " Patient no longer has Bradycardia";
        break;
      case eEvent::Bradypnea:
        m_ss << " Patient no longer has Bradypnea";
        break;
      case eEvent::BrainOxygenDeficit:
        m_ss << " Oxygen tension in the brain has increased above the danger threshold";
        break;
      case eEvent::CardiacArrest:
        m_ss << " Patient no longer has Cardiac Arrest";
        break;
      case eEvent::CardiogenicShock:
        m_ss << " Patient no longer has Cardiogenic Shock";
        break;
      case eEvent::CardiovascularCollapse:
        m_ss << " Patient is no longer experiencing cardiovasculature collapse";
        break;
      case eEvent::CriticalBrainOxygenDeficit:
        m_ss << " Oxygen tension in the brain has increased above the critical threshold";
        break;
      case eEvent::Diuresis:
        m_ss << " Patient no longer has Diuresis";
        break;
      case eEvent::Fasciculation:
        m_ss << "Patient no longer has fasciculations";
        break;
      case eEvent::Fatigue:
        m_ss << "Patient is no longer fatigued";
        break;
      case eEvent::FunctionalIncontinence:
        m_ss << " Patient has an empty bladder";
        break;
      case eEvent::Hypercapnia:
        m_ss << " Patient no longer has Hypercapnia";
        break;
      case eEvent::Hyperglycemia:
        m_ss << " Patient no longer has Hyperglycemia";
        break;
      case eEvent::Hypernatremia:
        m_ss << " Patient no longer has Hypernatremia";
        break;
      case eEvent::Hyperthermia:
        m_ss << " Patient is no longer has Hyperthermic";
        break;
      case eEvent::Hypoglycemia:
        m_ss << " Patient no longer has Hypoglycemia";
        break;
      case eEvent::Hyponatremia:
        m_ss << " Patient no longer has Hyponatremia";
        break;
      case eEvent::Hypothermia:
        m_ss << " Patient is no longer has Hypothermic";
        break;
      case eEvent::Hypoxia:
        m_ss << " Patient no longer has Hypoxia";
        break;
      case eEvent::HypovolemicShock:
        m_ss << " Patient is no longer in Hypovolemic Shock";
        break;
      case eEvent::IntracranialHypertension:
        m_ss << " Patient no longer has Intracranial Hypertension";
        break;
      case eEvent::IntracranialHypotension:
        m_ss << " Patient no longer has Intracranial Hypotension";
        break;
      case eEvent::IrreversibleState:
        m_ss << " Patient no longer is in irreversible state?!";
        break;
      case eEvent::Ketoacidosis:
        m_ss << " Patient no longer has Ketoacidosis";
        break;
      case eEvent::LacticAcidosis:
        m_ss << " Patient no longer has LacticAcidosis";
        break;
      case eEvent::MassiveHemothorax:
        m_ss << " Patient no longer has Massive Hemothorax";
        break;
      case eEvent::MaximumPulmonaryVentilationRate:
        m_ss << " Patient's Respiratory Driver is no longer exceeding the maximum target pulmonary ventilation rate";
        break;
      case eEvent::MediumHemothorax:
        m_ss << " Patient no longer has Medium Hemothorax";
        break;
      case eEvent::MetabolicAcidosis:
        m_ss << " The patient is no longer in a state of metabolic acidosis";
        break;
      case eEvent::MetabolicAlkalosis:
        m_ss << " The patient is no longer in a state of metabolic alkalosis";
        break;
      case eEvent::MildDehydration:
        m_ss << " The patient no longer has mild dehydration";
        break;
      case eEvent::MinimalHemothorax:
        m_ss << " Patient no longer has Minimal Hemothorax";
        break;
      case eEvent::ModerateDehydration:
        m_ss << " The patient no longer has moderate dehydration";
        break;
      case eEvent::ModerateHyperoxemia:
        m_ss << " The patient is no longer in a state of moderate hyperoxemia";
        break;
      case eEvent::ModerateHypocapnia:
        m_ss << " The patient is no longer in a state of moderate hypocapnia";
        break;
      case eEvent::MyocardiumOxygenDeficit:
        m_ss << " Patient no longer has a Myocardium Oxygen Deficit";
        break;
      case eEvent::Natriuresis:
        m_ss << " Patient no longer has Natriuresis";
        break;
      case eEvent::NutritionDepleted:
        m_ss << " Patient has nutrition in body";
        break;
      case eEvent::RenalHypoperfusion:
        m_ss << " Patient no longer has Renal Hypoperfusion";
        break;
      case eEvent::RespiratoryAcidosis:
        m_ss << " Patient no longer has Respiratory Acidosis";
        break;
      case eEvent::RespiratoryAlkalosis:
        m_ss << " Patient no longer has Respiratory Alkalosis";
        break;
      case eEvent::SevereDehydration:
        m_ss << " The patient no longer has severe dehydration";
        break;
      case eEvent::SevereHyperoxemia:
        m_ss << " The patient is no longer in a state of severe hyperoxemia";
        break;
      case eEvent::SevereHypocapnia:
        m_ss << " The patient is no longer in a state of severe hypocapnia";
        break;
      case eEvent::Stabilizing:
        m_ss << " Engine completed stabilizing";
        break;
      case eEvent::Tachycardia:
        m_ss << " Patient no longer has Tachycardia";
        break;
      case eEvent::Tachypnea:
        m_ss << " Patient no longer has Tachypnea";
        break;
      case eEvent::StartOfCardiacCycle:
      case eEvent::StartOfExhale:
      case eEvent::StartOfInhale:
        m_ss.str("");// make m_ss empty and nothing will be logged, this event does not need to get logged each activation
        break;
        // Supplemental Oxygen
      case eEvent::SupplementalOxygenBottleExhausted:
        m_ss << "Supplemental oxygen bottle is no longer exhausted";
        break;
      case eEvent::NonRebreatherMaskOxygenBagEmpty:
        m_ss << "Non-rebreather mask oxygen bag is now longer empty";
        break;
        // Anesthesia Machine
      case eEvent::AnesthesiaMachineOxygenBottleOneExhausted:
        m_ss << "Anesthesia Machine Oxygen Bottle 1 has been replenished";
        break;
      case eEvent::AnesthesiaMachineOxygenBottleTwoExhausted:
        m_ss << "Anesthesia Machine Oxygen Bottle 2 has been replenished";
        break;
      case eEvent::AnesthesiaMachineReliefValveActive:
        m_ss << "Anesthesia Machine Relief valve inactive - pressure below setting";
        break;
        // Mechanical Ventilator
      case eEvent::MechanicalVentilatorReliefValveActive:
        m_ss << "Mechanical Ventilator Relief valve inactive - pressure below setting";
        break;
        // Mechanical Ventilator Alarms
      case eEvent::ApneaTimeAlarmTriggered:
        m_ss << " Apnea Time Alarm Cleared - Breathing has resumed within normal time interval";
        break;
      case eEvent::AutoPositiveEndExpiratoryPressureAlarmTriggered:
        m_ss << " Auto PEEP Alarm Cleared - Air trapping (intrinsic PEEP) has returned to normal levels";
        break;
      case eEvent::CircuitLeakAlarmTriggered:
        m_ss << " Circuit Leak Alarm Cleared - Circuit leak fraction has returned to acceptable levels";
        break;
      case eEvent::HighEndTidalCarbonDioxideAlarmTriggered:
        m_ss << " High End-Tidal CO2 Alarm Cleared - End-tidal CO2 pressure has returned below high threshold";
        break;
      case eEvent::HighMinuteVentilationAlarmTriggered:
        m_ss << " High Minute Ventilation Alarm Cleared - Minute ventilation has returned below high threshold";
        break;
      case eEvent::HighOxygenSaturationAlarmTriggered:
        m_ss << " High Oxygen Saturation Alarm Cleared - Oxygen saturation has returned below high threshold";
        break;
      case eEvent::HighPositiveEndExpiratoryPressureAlarmTriggered:
        m_ss << " High PEEP Alarm Cleared - PEEP has returned below high threshold";
        break;
      case eEvent::HighPressureAlarmTriggered:
        m_ss << " High Pressure Alarm Cleared - Airway pressure (PIP) has returned below high threshold";
        break;
      case eEvent::HighRespiratoryRateAlarmTriggered:
        m_ss << " High Respiratory Rate Alarm Cleared - Respiratory rate has returned below high threshold";
        break;
      case eEvent::HighTidalVolumeAlarmTriggered:
        m_ss << " High Tidal Volume Alarm Cleared - Tidal volume has returned below high threshold";
        break;
      case eEvent::LowEndTidalCarbonDioxideAlarmTriggered:
        m_ss << " Low End-Tidal CO2 Alarm Cleared - End-tidal CO2 pressure has returned above low threshold";
        break;
      case eEvent::LowMinuteVentilationAlarmTriggered:
        m_ss << " Low Minute Ventilation Alarm Cleared - Minute ventilation has returned above low threshold";
        break;
      case eEvent::LowOxygenSaturationAlarmTriggered:
        m_ss << " Low Oxygen Saturation Alarm Cleared - Oxygen saturation has returned above low threshold";
        break;
      case eEvent::LowPositiveEndExpiratoryPressureAlarmTriggered:
        m_ss << " Low PEEP Alarm Cleared - PEEP has returned above low threshold";
        break;
      case eEvent::LowPressureAlarmTriggered:
        m_ss << " Low Pressure Alarm Cleared - Airway pressure (PIP) has returned above low threshold";
        break;
      case eEvent::LowTidalVolumeAlarmTriggered:
        m_ss << " Low Tidal Volume Alarm Cleared - Tidal volume has returned above low threshold";
        break;
      case eEvent::OxygenSupplyFailureAlarmTriggered:
        m_ss << " Oxygen Supply Failure Alarm Cleared - Measured FiO2 has returned above threshold indicating oxygen supply restored";
        break;
      default:
        m_ss << " Engine has exited state : " << eEvent_Name(type);
      }
    }
    if (!m_ss.str().empty())
      Info(m_ss);
  }
}

bool SEEventManager::IsEventActive(eEvent e) const
{
  const SEEventChange* ec = GetEvent(e);
  if (ec == nullptr)
    return false;
  return ec->m_Active;
}

double SEEventManager::GetEventDuration_s(eEvent e) const
{
  const SEEventChange* ec = GetEvent(e);
  if (ec == nullptr)
    return 0;
  return ec->m_Duration_s;
}

double SEEventManager::GetEventDuration(eEvent e, const TimeUnit& unit) const
{
  const SEEventChange* ec = GetEvent(e);
  if (ec == nullptr)
    return 0;
  return Convert(ec->m_Duration_s, TimeUnit::s, unit);
}

void SEEventManager::UpdateEvents(const SEScalarTime& timeStep)
{
  for (SEEventChange& ec : m_Events)
  {
    if (m_EventHandler != nullptr && ec.m_Duration_s == 0)
      m_EventHandler->HandleEvent(ec.m_Event, ec.m_Active);
    ec.m_Duration_s += timeStep.GetValue(TimeUnit::s);
  }
}

void SEEventManager::GetActiveEvents(std::vector<SEEventChange>& active) const
{
  active.clear();
  for (const SEEventChange& ec : m_Events)
  {
    if (ec.m_Active)
    {
      //std::cout << "Active " << eEvent_Name(ec.m_Event) << std::endl;
      active.push_back(SEEventChange(ec.m_Event, ec.m_Active, ec.m_Duration_s));
    }
  }
}

void SEEventManager::GetEventChanges(std::vector<SEEventChange>& changed) const
{
  changed.clear();
  for (const SEEventChange& ec : m_Events)
  {
    if (ec.m_Duration_s == 0)
      changed.push_back(SEEventChange(ec.m_Event, ec.m_Active, ec.m_Duration_s));
  }
}

