/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/SEExtracorporealMembraneOxygenationDevice.h"

#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarMassPerVolume.h"

SEExtracorporealMembraneOxygenationDevice::SEExtracorporealMembraneOxygenationDevice(Logger* logger) : SEEquipment(logger)
{
  m_BagVolume = nullptr;
  m_BloodFlow = nullptr;
  m_DrainagePressure = nullptr;
  m_HemoglobinConcentration = nullptr;
  m_InletOxygenSaturation = nullptr;
  m_InletPressure = nullptr;
  m_HydraulicTransmembranePressureGradient = nullptr;
  m_MembraneLungOxygenContribution = nullptr;
  m_MembraneLungCarbonDioxideContribution = nullptr;
  m_OutletOxygenSaturation = nullptr;
  m_OutletPressure = nullptr;
  m_SweepGasFlow = nullptr;
  m_TransmembranePressureGradient = nullptr;

  m_Settings = nullptr;
}

SEExtracorporealMembraneOxygenationDevice::~SEExtracorporealMembraneOxygenationDevice()
{
  SAFE_DELETE(m_BagVolume);
  SAFE_DELETE(m_BloodFlow);
  SAFE_DELETE(m_DrainagePressure);
  SAFE_DELETE(m_HemoglobinConcentration);
  SAFE_DELETE(m_InletOxygenSaturation);
  SAFE_DELETE(m_InletPressure);
  SAFE_DELETE(m_HydraulicTransmembranePressureGradient);
  SAFE_DELETE(m_MembraneLungOxygenContribution);
  SAFE_DELETE(m_MembraneLungCarbonDioxideContribution);
  SAFE_DELETE(m_OutletOxygenSaturation);
  SAFE_DELETE(m_OutletPressure);
  SAFE_DELETE(m_SweepGasFlow);
  SAFE_DELETE(m_TransmembranePressureGradient);

  SAFE_DELETE(m_Settings);
}

void SEExtracorporealMembraneOxygenationDevice::Clear()
{
  SEEquipment::Clear();

  INVALIDATE_PROPERTY(m_BagVolume);
  INVALIDATE_PROPERTY(m_BloodFlow);
  INVALIDATE_PROPERTY(m_DrainagePressure);
  INVALIDATE_PROPERTY(m_HemoglobinConcentration);
  INVALIDATE_PROPERTY(m_InletOxygenSaturation);
  INVALIDATE_PROPERTY(m_InletPressure);
  INVALIDATE_PROPERTY(m_HydraulicTransmembranePressureGradient);
  INVALIDATE_PROPERTY(m_MembraneLungOxygenContribution);
  INVALIDATE_PROPERTY(m_MembraneLungCarbonDioxideContribution);
  INVALIDATE_PROPERTY(m_OutletOxygenSaturation);
  INVALIDATE_PROPERTY(m_OutletPressure);
  INVALIDATE_PROPERTY(m_SweepGasFlow);
  INVALIDATE_PROPERTY(m_TransmembranePressureGradient);

  if (m_Settings)
    m_Settings->Clear();
}

void SEExtracorporealMembraneOxygenationDevice::TurnOff()
{
  ZERO_UNIT_SCALAR(m_BagVolume);
  ZERO_UNIT_SCALAR(m_BloodFlow);
  ZERO_UNIT_SCALAR(m_DrainagePressure);
  ZERO_UNIT_SCALAR(m_HemoglobinConcentration);
  ZERO_SCALAR(m_InletOxygenSaturation);
  ZERO_UNIT_SCALAR(m_InletPressure);
  ZERO_UNIT_SCALAR(m_HydraulicTransmembranePressureGradient);
  ZERO_UNIT_SCALAR(m_MembraneLungOxygenContribution);
  ZERO_UNIT_SCALAR(m_MembraneLungCarbonDioxideContribution);
  ZERO_SCALAR(m_OutletOxygenSaturation);
  ZERO_UNIT_SCALAR(m_OutletPressure);
  ZERO_UNIT_SCALAR(m_SweepGasFlow);
  ZERO_UNIT_SCALAR(m_TransmembranePressureGradient);

  if (m_Settings)
    m_Settings->Clear();
}

const SEScalar* SEExtracorporealMembraneOxygenationDevice::GetScalar(const std::string& name)
{
  if (name.compare("BagVolume") == 0)
    return &GetBagVolume();
  if (name.compare("BloodFlow") == 0)
    return &GetBloodFlow();
  if (name.compare("DrainagePressure") == 0)
    return &GetDrainagePressure();
  if (name.compare("HemoglobinConcentration") == 0)
    return &GetHemoglobinConcentration();
  if (name.compare("InletOxygenSaturation") == 0)
    return &GetInletOxygenSaturation();
  if (name.compare("InletPressure") == 0)
    return &GetInletPressure();
  if (name.compare("HydraulicTransmembranePressureGradient") == 0)
    return &GetHydraulicTransmembranePressureGradient();
  if (name.compare("MembraneLungOxygenContribution") == 0)
    return &GetMembraneLungOxygenContribution();
  if (name.compare("MembraneLungCarbonDioxideContribution") == 0)
    return &GetMembraneLungCarbonDioxideContribution();
  if (name.compare("OutletOxygenSaturation") == 0)
    return &GetOutletOxygenSaturation();
  if (name.compare("OutletPressure") == 0)
    return &GetOutletPressure();
  if (name.compare("SweepGasFlow") == 0)
    return &GetSweepGasFlow();
  if (name.compare("TransmembranePressureGradient") == 0)
    return &GetTransmembranePressureGradient();

  return GetSettings().GetScalar(name);
}

bool SEExtracorporealMembraneOxygenationDevice::HasBagVolume() const
{
  return m_BagVolume == nullptr ? false : m_BagVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDevice::GetBagVolume()
{
  if (m_BagVolume == nullptr)
    m_BagVolume = new SEScalarVolume();
  return *m_BagVolume;
}
double SEExtracorporealMembraneOxygenationDevice::GetBagVolume(const VolumeUnit& unit) const
{
  if (m_BagVolume == nullptr)
    return SEScalar::dNaN();
  return m_BagVolume->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDevice::HasBloodFlow() const
{
  return m_BloodFlow == nullptr ? false : m_BloodFlow->IsValid();
}
SEScalarVolumePerTime& SEExtracorporealMembraneOxygenationDevice::GetBloodFlow()
{
  if (m_BloodFlow == nullptr)
    m_BloodFlow = new SEScalarVolumePerTime();
  return *m_BloodFlow;
}
double SEExtracorporealMembraneOxygenationDevice::GetBloodFlow(const VolumePerTimeUnit& unit) const
{
  if (m_BloodFlow == nullptr)
    return SEScalar::dNaN();
  return m_BloodFlow->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDevice::HasDrainagePressure() const
{
  return m_DrainagePressure == nullptr ? false : m_DrainagePressure->IsValid();
}
SEScalarPressure& SEExtracorporealMembraneOxygenationDevice::GetDrainagePressure()
{
  if (m_DrainagePressure == nullptr)
    m_DrainagePressure = new SEScalarPressure();
  return *m_DrainagePressure;
}
double SEExtracorporealMembraneOxygenationDevice::GetDrainagePressure(const PressureUnit& unit) const
{
  if (m_DrainagePressure == nullptr)
    return SEScalar::dNaN();
  return m_DrainagePressure->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDevice::HasHemoglobinConcentration() const
{
  return m_HemoglobinConcentration == nullptr ? false : m_HemoglobinConcentration->IsValid();
}
SEScalarMassPerVolume& SEExtracorporealMembraneOxygenationDevice::GetHemoglobinConcentration()
{
  if (m_HemoglobinConcentration == nullptr)
    m_HemoglobinConcentration = new SEScalarMassPerVolume();
  return *m_HemoglobinConcentration;
}
double SEExtracorporealMembraneOxygenationDevice::GetHemoglobinConcentration(const MassPerVolumeUnit& unit) const
{
  if (m_HemoglobinConcentration == nullptr)
    return SEScalar::dNaN();
  return m_HemoglobinConcentration->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDevice::HasInletOxygenSaturation() const
{
  return m_InletOxygenSaturation == nullptr ? false : m_InletOxygenSaturation->IsValid();
}
SEScalar0To1& SEExtracorporealMembraneOxygenationDevice::GetInletOxygenSaturation()
{
  if (m_InletOxygenSaturation == nullptr)
    m_InletOxygenSaturation = new SEScalar0To1();
  return *m_InletOxygenSaturation;
}
double SEExtracorporealMembraneOxygenationDevice::GetInletOxygenSaturation() const
{
  if (m_InletOxygenSaturation == nullptr)
    return SEScalar::dNaN();
  return m_InletOxygenSaturation->GetValue();
}

bool SEExtracorporealMembraneOxygenationDevice::HasInletPressure() const
{
  return m_InletPressure == nullptr ? false : m_InletPressure->IsValid();
}
SEScalarPressure& SEExtracorporealMembraneOxygenationDevice::GetInletPressure()
{
  if (m_InletPressure == nullptr)
    m_InletPressure = new SEScalarPressure();
  return *m_InletPressure;
}
double SEExtracorporealMembraneOxygenationDevice::GetInletPressure(const PressureUnit& unit) const
{
  if (m_InletPressure == nullptr)
    return SEScalar::dNaN();
  return m_InletPressure->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDevice::HasHydraulicTransmembranePressureGradient() const
{
  return m_HydraulicTransmembranePressureGradient == nullptr ? false : m_HydraulicTransmembranePressureGradient->IsValid();
}
SEScalarPressure& SEExtracorporealMembraneOxygenationDevice::GetHydraulicTransmembranePressureGradient()
{
  if (m_HydraulicTransmembranePressureGradient == nullptr)
    m_HydraulicTransmembranePressureGradient = new SEScalarPressure();
  return *m_HydraulicTransmembranePressureGradient;
}
double SEExtracorporealMembraneOxygenationDevice::GetHydraulicTransmembranePressureGradient(const PressureUnit& unit) const
{
  if (m_HydraulicTransmembranePressureGradient == nullptr)
    return SEScalar::dNaN();
  return m_HydraulicTransmembranePressureGradient->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDevice::HasMembraneLungOxygenContribution() const
{
  return m_MembraneLungOxygenContribution == nullptr ? false : m_MembraneLungOxygenContribution->IsValid();
}
SEScalarVolumePerTime& SEExtracorporealMembraneOxygenationDevice::GetMembraneLungOxygenContribution()
{
  if (m_MembraneLungOxygenContribution == nullptr)
    m_MembraneLungOxygenContribution = new SEScalarVolumePerTime();
  return *m_MembraneLungOxygenContribution;
}
double SEExtracorporealMembraneOxygenationDevice::GetMembraneLungOxygenContribution(const VolumePerTimeUnit& unit) const
{
  if (m_MembraneLungOxygenContribution == nullptr)
    return SEScalar::dNaN();
  return m_MembraneLungOxygenContribution->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDevice::HasMembraneLungCarbonDioxideContribution() const
{
  return m_MembraneLungCarbonDioxideContribution == nullptr ? false : m_MembraneLungCarbonDioxideContribution->IsValid();
}
SEScalarVolumePerTime& SEExtracorporealMembraneOxygenationDevice::GetMembraneLungCarbonDioxideContribution()
{
  if (m_MembraneLungCarbonDioxideContribution == nullptr)
    m_MembraneLungCarbonDioxideContribution = new SEScalarVolumePerTime();
  return *m_MembraneLungCarbonDioxideContribution;
}
double SEExtracorporealMembraneOxygenationDevice::GetMembraneLungCarbonDioxideContribution(const VolumePerTimeUnit& unit) const
{
  if (m_MembraneLungCarbonDioxideContribution == nullptr)
    return SEScalar::dNaN();
  return m_MembraneLungCarbonDioxideContribution->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDevice::HasOutletOxygenSaturation() const
{
  return m_OutletOxygenSaturation == nullptr ? false : m_OutletOxygenSaturation->IsValid();
}
SEScalar0To1& SEExtracorporealMembraneOxygenationDevice::GetOutletOxygenSaturation()
{
  if (m_OutletOxygenSaturation == nullptr)
    m_OutletOxygenSaturation = new SEScalar0To1();
  return *m_OutletOxygenSaturation;
}
double SEExtracorporealMembraneOxygenationDevice::GetOutletOxygenSaturation() const
{
  if (m_OutletOxygenSaturation == nullptr)
    return SEScalar::dNaN();
  return m_OutletOxygenSaturation->GetValue();
}

bool SEExtracorporealMembraneOxygenationDevice::HasOutletPressure() const
{
  return m_OutletPressure == nullptr ? false : m_OutletPressure->IsValid();
}
SEScalarPressure& SEExtracorporealMembraneOxygenationDevice::GetOutletPressure()
{
  if (m_OutletPressure == nullptr)
    m_OutletPressure = new SEScalarPressure();
  return *m_OutletPressure;
}
double SEExtracorporealMembraneOxygenationDevice::GetOutletPressure(const PressureUnit& unit) const
{
  if (m_OutletPressure == nullptr)
    return SEScalar::dNaN();
  return m_OutletPressure->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDevice::HasSweepGasFlow() const
{
  return m_SweepGasFlow == nullptr ? false : m_SweepGasFlow->IsValid();
}
SEScalarVolumePerTime& SEExtracorporealMembraneOxygenationDevice::GetSweepGasFlow()
{
  if (m_SweepGasFlow == nullptr)
    m_SweepGasFlow = new SEScalarVolumePerTime();
  return *m_SweepGasFlow;
}
double SEExtracorporealMembraneOxygenationDevice::GetSweepGasFlow(const VolumePerTimeUnit& unit) const
{
  if (m_SweepGasFlow == nullptr)
    return SEScalar::dNaN();
  return m_SweepGasFlow->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDevice::HasTransmembranePressureGradient() const
{
  return m_TransmembranePressureGradient == nullptr ? false : m_TransmembranePressureGradient->IsValid();
}
SEScalarPressure& SEExtracorporealMembraneOxygenationDevice::GetTransmembranePressureGradient()
{
  if (m_TransmembranePressureGradient == nullptr)
    m_TransmembranePressureGradient = new SEScalarPressure();
  return *m_TransmembranePressureGradient;
}
double SEExtracorporealMembraneOxygenationDevice::GetTransmembranePressureGradient(const PressureUnit& unit) const
{
  if (m_TransmembranePressureGradient == nullptr)
    return SEScalar::dNaN();
  return m_TransmembranePressureGradient->GetValue(unit);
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
