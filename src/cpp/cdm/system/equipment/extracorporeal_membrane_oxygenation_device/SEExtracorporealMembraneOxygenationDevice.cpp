/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/SEExtracorporealMembraneOxygenationDevice.h"
#include "cdm/properties/SEScalarVolumePerTime.h"

SEExtracorporealMembraneOxygenationDevice::SEExtracorporealMembraneOxygenationDevice(Logger* logger) : SEEquipment(logger)
{
  m_Settings = nullptr;
}

SEExtracorporealMembraneOxygenationDevice::~SEExtracorporealMembraneOxygenationDevice()
{
  SAFE_DELETE(m_Settings);
}

void SEExtracorporealMembraneOxygenationDevice::Clear()
{
  SEEquipment::Clear();

  if (m_Settings)
    m_Settings->Clear();
}

void SEExtracorporealMembraneOxygenationDevice::TurnOff()
{
  if (m_Settings)
    m_Settings->Clear();

  GetSettings().GetTransfusionFlow().SetValue(0, VolumePerTimeUnit::mL_Per_s);
}

const SEScalar* SEExtracorporealMembraneOxygenationDevice::GetScalar(const std::string& name)
{
  return GetSettings().GetScalar(name);
}

bool SEExtracorporealMembraneOxygenationDevice::HasSettings() const
{
  return m_Settings != nullptr;
}
SEExtracorporealMembraneOxygenationDeviceSettings& SEExtracorporealMembraneOxygenationDevice::GetSettings()
{
  if (m_Settings == nullptr)
    m_Settings = new SEExtracorporealMembraneOxygenationDeviceSettings(GetLogger());
  return *m_Settings;
}
const SEExtracorporealMembraneOxygenationDeviceSettings* SEExtracorporealMembraneOxygenationDevice::GetSettings() const
{
  return m_Settings;
}
void SEExtracorporealMembraneOxygenationDevice::RemoveSettings()
{
  SAFE_DELETE(m_Settings);
}
