/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/SEExtracorporealMembraneOxygenationDeviceSettings.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/actions/SEExtracorporealMembraneOxygenationDeviceConfiguration.h"

#include "cdm/substance/SESubstance.h"
#include "cdm/substance/SESubstanceCompound.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/io/protobuf/PBExtracorporealMembraneOxygenationDevice.h"

SEExtracorporealMembraneOxygenationDeviceSettings::SEExtracorporealMembraneOxygenationDeviceSettings(Logger* logger) : Loggable(logger)
{
  m_InflowLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  m_OutflowLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  m_OxygenatorVolume = nullptr;
  m_TransfusionFlow = nullptr;
  m_SubstanceCompound = nullptr;
}

SEExtracorporealMembraneOxygenationDeviceSettings::~SEExtracorporealMembraneOxygenationDeviceSettings()
{
  m_InflowLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  m_OutflowLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  SAFE_DELETE(m_OxygenatorVolume);
  SAFE_DELETE(m_TransfusionFlow);
  m_SubstanceCompound = nullptr;

  DELETE_VECTOR(m_SubstanceConcentrations);
  m_SubstanceConcentrations.clear();
}

void SEExtracorporealMembraneOxygenationDeviceSettings::Clear()
{
  m_InflowLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  m_OutflowLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  INVALIDATE_PROPERTY(m_OxygenatorVolume);
  INVALIDATE_PROPERTY(m_TransfusionFlow);
  m_SubstanceCompound = nullptr;

  RemoveSubstanceConcentrations();
}

void SEExtracorporealMembraneOxygenationDeviceSettings::ProcessConfiguration(SEExtracorporealMembraneOxygenationDeviceConfiguration& config, SESubstanceManager& subMgr)
{
  if (config.GetMergeType() == eMergeType::Replace)
    Clear();
  if (config.HasSettings())
    Merge(config.GetSettings());
  else if (config.HasSettingsFile())
  {
    // Update the action with the file contents
    std::string cfg_file = config.GetSettingsFile();
    if (!config.GetSettings().SerializeFromFile(cfg_file, subMgr))
      Error("Unable to load settings file");
    Merge(config.GetSettings());
  }
}
void SEExtracorporealMembraneOxygenationDeviceSettings::Merge(const SEExtracorporealMembraneOxygenationDeviceSettings& from)
{
  if(from.m_InflowLocation != eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation)
    SetInflowLocation(from.m_InflowLocation);
  if (from.m_OutflowLocation != eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation)
    SetOutflowLocation(from.m_OutflowLocation);
  COPY_PROPERTY(OxygenatorVolume);
  COPY_PROPERTY(TransfusionFlow);

  // I am assuming the from object is coming from within the engine
  // And hence has the same substance manager as this object
  // So no need to localize the substances
  // i.e SetMySubstance(mySubMgr.GetSubstance(from.GetSubstance().GetName()))
  m_SubstanceCompound = from.m_SubstanceCompound;

  for (SESubstanceConcentration* sc : from.m_SubstanceConcentrations)
  {
    SESubstanceConcentration& mine = GetSubstanceConcentration(sc->GetSubstance());
    mine.GetConcentration().Set(sc->GetConcentration());
  }
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::SerializeToString(std::string& output, eSerializationFormat m) const
{
  return PBExtracorporealMembraneOxygenationDevice::SerializeToString(*this, output, m);
}
bool SEExtracorporealMembraneOxygenationDeviceSettings::SerializeToFile(const std::string& filename) const
{
  return PBExtracorporealMembraneOxygenationDevice::SerializeToFile(*this, filename);
}
bool SEExtracorporealMembraneOxygenationDeviceSettings::SerializeFromString(const std::string& src, eSerializationFormat m, const SESubstanceManager& subMgr)
{
  return PBExtracorporealMembraneOxygenationDevice::SerializeFromString(src, *this, m, subMgr);
}
bool SEExtracorporealMembraneOxygenationDeviceSettings::SerializeFromFile(const std::string& filename, const SESubstanceManager& subMgr)
{
  return PBExtracorporealMembraneOxygenationDevice::SerializeFromFile(filename, *this, subMgr);
}

const SEScalar* SEExtracorporealMembraneOxygenationDeviceSettings::GetScalar(const std::string& name)
{

  if (name == "OxygenatorVolume")
    return &GetOxygenatorVolume();
  if (name == "TransfusionFlow")
    return &GetTransfusionFlow();

  // I did not support for getting a specific concentration scalars due to lack of coffee
  return nullptr;
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasInflowLocation() const
{
  return m_InflowLocation != eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
}
void SEExtracorporealMembraneOxygenationDeviceSettings::SetInflowLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation c)
{
  m_InflowLocation = c;
}
eExtracorporealMembraneOxygenationDevice_CannulationLocation SEExtracorporealMembraneOxygenationDeviceSettings::GetInflowLocation() const
{
  return m_InflowLocation;
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasOutflowLocation() const
{
  return m_OutflowLocation != eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
}
void SEExtracorporealMembraneOxygenationDeviceSettings::SetOutflowLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation c)
{
  m_OutflowLocation = c;
}
eExtracorporealMembraneOxygenationDevice_CannulationLocation SEExtracorporealMembraneOxygenationDeviceSettings::GetOutflowLocation() const
{
  return m_OutflowLocation;
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasOxygenatorVolume() const
{
  return m_OxygenatorVolume == nullptr ? false : m_OxygenatorVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenatorVolume()
{
  if (m_OxygenatorVolume == nullptr)
    m_OxygenatorVolume = new SEScalarVolume();
  return *m_OxygenatorVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenatorVolume(const VolumeUnit& unit) const
{
  if (m_OxygenatorVolume == nullptr)
    return SEScalar::dNaN();
  return m_OxygenatorVolume->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasTransfusionFlow() const
{
  return m_TransfusionFlow == nullptr ? false : m_TransfusionFlow->IsValid();
}
SEScalarVolumePerTime& SEExtracorporealMembraneOxygenationDeviceSettings::GetTransfusionFlow()
{
  if (m_TransfusionFlow == nullptr)
    m_TransfusionFlow = new SEScalarVolumePerTime();
  return *m_TransfusionFlow;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetTransfusionFlow(const VolumePerTimeUnit& unit) const
{
  if (m_TransfusionFlow == nullptr)
    return SEScalar::dNaN();
  return m_TransfusionFlow->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasSubstanceConcentrations() const
{
  if (m_SubstanceConcentrations.empty())
    return false;
  for (auto a : m_SubstanceConcentrations)
    if (a->HasConcentration() && a->GetConcentration().IsPositive())
      return true;
  return false;
}
bool SEExtracorporealMembraneOxygenationDeviceSettings::HasSubstanceConcentration(const SESubstance& substance) const
{
  for (SESubstanceConcentration* sc : m_SubstanceConcentrations)
  {
    if (&substance == &sc->GetSubstance())
      return sc->GetConcentration().IsPositive();
  }
  return false;
}
const std::vector<SESubstanceConcentration*>& SEExtracorporealMembraneOxygenationDeviceSettings::GetSubstanceConcentrations()
{
  return m_SubstanceConcentrations;
}
const std::vector<const SESubstanceConcentration*> SEExtracorporealMembraneOxygenationDeviceSettings::GetSubstanceConcentrations() const
{
  return std::vector<const SESubstanceConcentration*>(m_SubstanceConcentrations.begin(), m_SubstanceConcentrations.end());
}
SESubstanceConcentration& SEExtracorporealMembraneOxygenationDeviceSettings::GetSubstanceConcentration(const SESubstance& substance)
{
  for (SESubstanceConcentration* sc : m_SubstanceConcentrations)
  {
    if (&substance == &sc->GetSubstance())
      return *sc;
  }
  SESubstanceConcentration* sc = new SESubstanceConcentration(substance);
  sc->GetConcentration().SetValue(0, MassPerVolumeUnit::ug_Per_L);
  m_SubstanceConcentrations.push_back(sc);
  return *sc;
}
const SESubstanceConcentration* SEExtracorporealMembraneOxygenationDeviceSettings::GetSubstanceConcentration(const SESubstance& substance) const
{
  const SESubstanceConcentration* sc = nullptr;
  for (unsigned int i = 0; i < m_SubstanceConcentrations.size(); i++)
  {
    sc = m_SubstanceConcentrations[i];
    if (&substance == &sc->GetSubstance())
      return sc;
  }
  return sc;
}
void SEExtracorporealMembraneOxygenationDeviceSettings::RemoveSubstanceConcentration(const SESubstance& substance)
{
  SESubstanceConcentration& sc = GetSubstanceConcentration(substance);
  auto& unit = *sc.GetConcentration().GetUnit();
  sc.GetConcentration().SetValue(0, unit);
}
void SEExtracorporealMembraneOxygenationDeviceSettings::RemoveSubstanceConcentrations()
{
  for (SESubstanceConcentration* sc : m_SubstanceConcentrations)
  {
    auto& unit = *sc->GetConcentration().GetUnit();
    sc->GetConcentration().SetValue(0, unit);
  }
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasSubstanceCompound() const
{
  return m_SubstanceCompound != nullptr;
}
void SEExtracorporealMembraneOxygenationDeviceSettings::SetSubstanceCompound(const SESubstanceCompound& c)
{
  m_SubstanceCompound = &c;
}
const SESubstanceCompound* SEExtracorporealMembraneOxygenationDeviceSettings::GetSubstanceCompound() const
{
  return m_SubstanceCompound;
}
void SEExtracorporealMembraneOxygenationDeviceSettings::RemoveSubstanceCompound()
{
  m_SubstanceCompound = nullptr;
}
