/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
#include "cdm/CommonDefs.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/actions/SEExtracorporealMembraneOxygenationDeviceConfiguration.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/SEExtracorporealMembraneOxygenationDeviceSettings.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/substance/SESubstanceCompound.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/substance/SESubstanceConcentration.h"
#include "cdm/substance/SESubstanceFraction.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarPressureTimePerVolume.h"
#include "cdm/properties/SEScalarVolumePerPressure.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/io/protobuf/PBEquipmentActions.h"

SEExtracorporealMembraneOxygenationDeviceConfiguration::SEExtracorporealMembraneOxygenationDeviceConfiguration(Logger* logger) : SEExtracorporealMembraneOxygenationDeviceAction(logger)
{
  m_SettingsFile = "";
  m_Settings = nullptr;
  m_MergeType = eMergeType::Append;
}

SEExtracorporealMembraneOxygenationDeviceConfiguration::~SEExtracorporealMembraneOxygenationDeviceConfiguration()
{
  m_SettingsFile = "";
  SAFE_DELETE(m_Settings);
  m_MergeType = eMergeType::Append;
}

void SEExtracorporealMembraneOxygenationDeviceConfiguration::Clear()
{
  SEExtracorporealMembraneOxygenationDeviceAction::Clear();
  m_SettingsFile = "";
  if (m_Settings)
    m_Settings->Clear();
  m_MergeType = eMergeType::Append;
}

void SEExtracorporealMembraneOxygenationDeviceConfiguration::Copy(const SEExtracorporealMembraneOxygenationDeviceConfiguration& src, const SESubstanceManager& subMgr, bool /*preserveState*/)
{// Using Bindings to make a copy
  PBEquipmentAction::Copy(src, *this, subMgr);
}

bool SEExtracorporealMembraneOxygenationDeviceConfiguration::IsValid() const
{
  return SEExtracorporealMembraneOxygenationDeviceAction::IsValid() && (HasSettings() || HasSettingsFile());
}

bool SEExtracorporealMembraneOxygenationDeviceConfiguration::IsActive() const
{
  return SEExtracorporealMembraneOxygenationDeviceAction::IsActive();
}
void SEExtracorporealMembraneOxygenationDeviceConfiguration::Deactivate()
{
  SEExtracorporealMembraneOxygenationDeviceAction::Deactivate();
  Clear();//No stateful properties
}

const SEScalar* SEExtracorporealMembraneOxygenationDeviceConfiguration::GetScalar(const std::string& name)
{
  return GetSettings().GetScalar(name);
}

bool SEExtracorporealMembraneOxygenationDeviceConfiguration::HasSettings() const
{
  return m_Settings != nullptr;
}
SEExtracorporealMembraneOxygenationDeviceSettings& SEExtracorporealMembraneOxygenationDeviceConfiguration::GetSettings()
{
  if (m_Settings == nullptr)
    m_Settings = new SEExtracorporealMembraneOxygenationDeviceSettings(GetLogger());
  return *m_Settings;
}
const SEExtracorporealMembraneOxygenationDeviceSettings* SEExtracorporealMembraneOxygenationDeviceConfiguration::GetSettings() const
{
  return m_Settings;
}

std::string SEExtracorporealMembraneOxygenationDeviceConfiguration::GetSettingsFile() const
{
  return m_SettingsFile;
}
void SEExtracorporealMembraneOxygenationDeviceConfiguration::SetSettingsFile(const std::string& fileName)
{
  m_SettingsFile = fileName;
}
bool SEExtracorporealMembraneOxygenationDeviceConfiguration::HasSettingsFile() const
{
  return !m_SettingsFile.empty();
}

void SEExtracorporealMembraneOxygenationDeviceConfiguration::SetMergeType(eMergeType m)
{
  m_MergeType = m;
}
eMergeType SEExtracorporealMembraneOxygenationDeviceConfiguration::GetMergeType() const
{
  return m_MergeType;
}
