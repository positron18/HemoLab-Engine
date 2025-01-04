/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/SEExtracorporealMembraneOxygenationDeviceSettings.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/actions/SEExtracorporealMembraneOxygenationDeviceConfiguration.h"

#include "cdm/properties/SEScalarPressureTimePerVolume.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/io/protobuf/PBExtracorporealMembraneOxygenationDevice.h"

SEExtracorporealMembraneOxygenationDeviceSettings::SEExtracorporealMembraneOxygenationDeviceSettings(Logger* logger) : Loggable(logger)
{
  m_InletLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  m_OutletLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;

  m_PumpFlow = nullptr;

  m_CarbonDioxideRate = nullptr;
  m_OxygenRate = nullptr;
  
  m_BagCompound = nullptr;
  m_BagVolume = nullptr;
  m_InfuserRate = nullptr;

  m_DrainageCannulaVolume = nullptr;
  m_DrainageLimbVolume = nullptr;
  m_InfuserVolume = nullptr;
  m_InletProbeVolume = nullptr;
  m_OutletProbeVolume = nullptr;
  m_OxygenatorVolume = nullptr;
  m_PumpVolume = nullptr;
  m_ReturnCannulaVolume = nullptr;
  m_ReturnLimbVolume = nullptr;

  m_DrainageCannulaResistance = nullptr;
  m_DrainageLimbResistance = nullptr;
  m_OxygenatorResistance = nullptr;
  m_ReturnCannulaResistance = nullptr;
  m_ReturnLimbResistance = nullptr;
}

SEExtracorporealMembraneOxygenationDeviceSettings::~SEExtracorporealMembraneOxygenationDeviceSettings()
{
  m_InletLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  m_OutletLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  
  SAFE_DELETE(m_PumpFlow)
  SAFE_DELETE(m_CarbonDioxideRate)
  SAFE_DELETE(m_OxygenRate)

  m_BagCompound = nullptr;
  SAFE_DELETE(m_BagVolume)
  SAFE_DELETE(m_InfuserRate)

  SAFE_DELETE(m_DrainageCannulaVolume)
  SAFE_DELETE(m_DrainageLimbVolume)
  SAFE_DELETE(m_InfuserVolume)
  SAFE_DELETE(m_InletProbeVolume)
  SAFE_DELETE(m_OutletProbeVolume)
  SAFE_DELETE(m_OxygenatorVolume)
  SAFE_DELETE(m_PumpVolume)
  SAFE_DELETE(m_ReturnCannulaVolume)
  SAFE_DELETE(m_ReturnLimbVolume)

  SAFE_DELETE(m_DrainageCannulaResistance)
  SAFE_DELETE(m_DrainageLimbResistance)
  SAFE_DELETE(m_OxygenatorResistance)
  SAFE_DELETE(m_ReturnCannulaResistance)
  SAFE_DELETE(m_ReturnLimbResistance)
}

void SEExtracorporealMembraneOxygenationDeviceSettings::Clear()
{
  m_InletLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  m_OutletLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;

  INVALIDATE_PROPERTY(m_PumpFlow);
  INVALIDATE_PROPERTY(m_CarbonDioxideRate);
  INVALIDATE_PROPERTY(m_OxygenRate);

  m_BagCompound = nullptr;
  INVALIDATE_PROPERTY(m_BagVolume);
  INVALIDATE_PROPERTY(m_InfuserRate);

  INVALIDATE_PROPERTY(m_DrainageCannulaVolume);
  INVALIDATE_PROPERTY(m_DrainageLimbVolume);
  INVALIDATE_PROPERTY(m_InfuserVolume);
  INVALIDATE_PROPERTY(m_InletProbeVolume);
  INVALIDATE_PROPERTY(m_OutletProbeVolume);
  INVALIDATE_PROPERTY(m_OxygenatorVolume);
  INVALIDATE_PROPERTY(m_PumpVolume);
  INVALIDATE_PROPERTY(m_ReturnCannulaVolume);
  INVALIDATE_PROPERTY(m_ReturnLimbVolume);

  INVALIDATE_PROPERTY(m_DrainageCannulaResistance);
  INVALIDATE_PROPERTY(m_DrainageLimbResistance);
  INVALIDATE_PROPERTY(m_OxygenatorResistance);
  INVALIDATE_PROPERTY(m_ReturnCannulaResistance);
  INVALIDATE_PROPERTY(m_ReturnLimbResistance);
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
  if (from.m_InletLocation != eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation)
    SetInletLocation(from.m_InletLocation);
  if (from.m_OutletLocation != eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation)
    SetOutletLocation(from.m_OutletLocation);

  COPY_PROPERTY(PumpFlow);  
  COPY_PROPERTY(CarbonDioxideRate);
  COPY_PROPERTY(OxygenRate);
  
  // I am assuming the from object is coming from within the engine
  // And hence has the same substance manager as this object
  // So no need to localize the substances
  // i.e SetMySubstance(mySubMgr.GetSubstance(from.GetSubstance().GetName()))
  m_BagCompound = from.m_BagCompound;
  COPY_PROPERTY(BagVolume);
  COPY_PROPERTY(InfuserRate);

  COPY_PROPERTY(DrainageCannulaVolume);
  COPY_PROPERTY(DrainageLimbVolume);
  COPY_PROPERTY(InfuserVolume);
  COPY_PROPERTY(InletProbeVolume);
  COPY_PROPERTY(OutletProbeVolume);
  COPY_PROPERTY(OxygenatorVolume);
  COPY_PROPERTY(PumpVolume);
  COPY_PROPERTY(ReturnCannulaVolume);
  COPY_PROPERTY(ReturnLimbVolume);

  COPY_PROPERTY(DrainageCannulaResistance);
  COPY_PROPERTY(DrainageLimbResistance);
  COPY_PROPERTY(OxygenatorResistance);
  COPY_PROPERTY(ReturnCannulaResistance);
  COPY_PROPERTY(ReturnLimbResistance);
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
  if (name == "PumpFlow")
    return &GetPumpFlow();
  if (name == "CarbonDioxideRate")
    return &GetCarbonDioxideRate();
  if (name == "OxygenRate")
    return &GetOxygenRate();
  if (name == "BagVolume")
    return &GetBagVolume();
  if (name == "InfuserRate")
    return &GetInfuserRate();
  if (name == "DrainageCannulaVolume")
    return &GetDrainageCannulaVolume();
  if (name == "DrainageLimbVolume")
    return &GetDrainageLimbVolume();
  if (name == "InfuserVolume")
    return &GetInfuserVolume();
  if (name == "InletProbeVolume")
    return &GetInletProbeVolume();
  if (name == "OutletProbeVolume")
    return &GetOutletProbeVolume();
  if (name == "OxygenatorVolume")
    return &GetOxygenatorVolume();
  if (name == "PumpVolume")
    return &GetPumpVolume();
  if (name == "ReturnCannulaVolume")
    return &GetReturnCannulaVolume();
  if (name == "ReturnLimbVolume")
    return &GetReturnLimbVolume();
  if (name == "DrainageCannulaResistance")
    return &GetDrainageCannulaResistance();
  if (name == "DrainageLimbResistance")
    return &GetDrainageLimbResistance();
  if (name == "OxygenatorResistance")
    return &GetOxygenatorResistance();
  if (name == "ReturnCannulaResistance")
    return &GetReturnCannulaResistance();
  if (name == "ReturnLimbResistance")
    return &GetReturnLimbResistance();

  // I did not support for getting a specific concentration scalars due to lack of coffee
  return nullptr;
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasInletLocation() const
{
  return m_InletLocation != eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
}
eExtracorporealMembraneOxygenationDevice_CannulationLocation SEExtracorporealMembraneOxygenationDeviceSettings::GetInletLocation() const
{
  return m_InletLocation;
}
void SEExtracorporealMembraneOxygenationDeviceSettings::SetInletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation c)
{
  m_InletLocation = c;
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasOutletLocation() const
{
  return m_OutletLocation != eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
}
eExtracorporealMembraneOxygenationDevice_CannulationLocation SEExtracorporealMembraneOxygenationDeviceSettings::GetOutletLocation() const
{
  return m_OutletLocation;
}
void SEExtracorporealMembraneOxygenationDeviceSettings::SetOutletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation c)
{
  m_OutletLocation = c;
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasPumpFlow() const
{
  return m_PumpFlow == nullptr ? false : m_PumpFlow->IsValid();
}
SEScalarVolumePerTime& SEExtracorporealMembraneOxygenationDeviceSettings::GetPumpFlow()
{
  if (m_PumpFlow == nullptr)
    m_PumpFlow = new SEScalarVolumePerTime();
  return *m_PumpFlow;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetPumpFlow(const VolumePerTimeUnit& unit) const
{
  if (m_PumpFlow == nullptr)
    return SEScalar::dNaN();
  return m_PumpFlow->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasCarbonDioxideRate() const
{
  return m_CarbonDioxideRate == nullptr ? false : m_CarbonDioxideRate->IsValid();
}
SEScalarVolumePerTime& SEExtracorporealMembraneOxygenationDeviceSettings::GetCarbonDioxideRate()
{
  if (m_CarbonDioxideRate == nullptr)
    m_CarbonDioxideRate = new SEScalarVolumePerTime();
  return *m_CarbonDioxideRate;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetCarbonDioxideRate(const VolumePerTimeUnit& unit) const
{
  if (m_CarbonDioxideRate == nullptr)
    return SEScalar::dNaN();
  return m_CarbonDioxideRate->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasOxygenRate() const
{
  return m_OxygenRate == nullptr ? false : m_OxygenRate->IsValid();
}
SEScalarVolumePerTime& SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenRate()
{
  if (m_OxygenRate == nullptr)
    m_OxygenRate = new SEScalarVolumePerTime();
  return *m_OxygenRate;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenRate(const VolumePerTimeUnit& unit) const
{
  if (m_OxygenRate == nullptr)
    return SEScalar::dNaN();
  return m_OxygenRate->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasBagCompound() const
{
  return m_BagCompound != nullptr;
}
void SEExtracorporealMembraneOxygenationDeviceSettings::SetBagCompound(const SESubstanceCompound& c)
{
  m_BagCompound = &c;
}
const SESubstanceCompound* SEExtracorporealMembraneOxygenationDeviceSettings::GetBagCompound() const
{
  return m_BagCompound;
}
void SEExtracorporealMembraneOxygenationDeviceSettings::RemoveBagCompound()
{
  m_BagCompound = nullptr;
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasBagVolume() const
{
  return m_BagVolume == nullptr ? false : m_BagVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetBagVolume()
{
  if (m_BagVolume == nullptr)
    m_BagVolume = new SEScalarVolume();
  return *m_BagVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetBagVolume(const VolumeUnit& unit) const
{
  if (m_BagVolume == nullptr)
    return SEScalar::dNaN();
  return m_BagVolume->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasInfuserRate() const
{
  return m_InfuserRate == nullptr ? false : m_InfuserRate->IsValid();
}
SEScalarVolumePerTime& SEExtracorporealMembraneOxygenationDeviceSettings::GetInfuserRate()
{
  if (m_InfuserRate == nullptr)
    m_InfuserRate = new SEScalarVolumePerTime();
  return *m_InfuserRate;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetInfuserRate(const VolumePerTimeUnit& unit) const
{
  if (m_InfuserRate == nullptr)
    return SEScalar::dNaN();
  return m_InfuserRate->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasDrainageCannulaVolume() const
{
  return m_DrainageCannulaVolume == nullptr ? false : m_DrainageCannulaVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetDrainageCannulaVolume()
{
  if (m_DrainageCannulaVolume == nullptr)
    m_DrainageCannulaVolume = new SEScalarVolume();
  return *m_DrainageCannulaVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetDrainageCannulaVolume(const VolumeUnit& unit) const
{
  if (m_DrainageCannulaVolume == nullptr)
    return SEScalar::dNaN();
  return m_DrainageCannulaVolume->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasDrainageLimbVolume() const
{
  return m_DrainageLimbVolume == nullptr ? false : m_DrainageLimbVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetDrainageLimbVolume()
{
  if (m_DrainageLimbVolume == nullptr)
    m_DrainageLimbVolume = new SEScalarVolume();
  return *m_DrainageLimbVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetDrainageLimbVolume(const VolumeUnit& unit) const
{
  if (m_DrainageLimbVolume == nullptr)
    return SEScalar::dNaN();
  return m_DrainageLimbVolume->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasInfuserVolume() const
{
  return m_InfuserVolume == nullptr ? false : m_InfuserVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetInfuserVolume()
{
  if (m_InfuserVolume == nullptr)
    m_InfuserVolume = new SEScalarVolume();
  return *m_InfuserVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetInfuserVolume(const VolumeUnit& unit) const
{
  if (m_InfuserVolume == nullptr)
    return SEScalar::dNaN();
  return m_InfuserVolume->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasInletProbeVolume() const
{
  return m_InletProbeVolume == nullptr ? false : m_InletProbeVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetInletProbeVolume()
{
  if (m_InletProbeVolume == nullptr)
    m_InletProbeVolume = new SEScalarVolume();
  return *m_InletProbeVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetInletProbeVolume(const VolumeUnit& unit) const
{
  if (m_InletProbeVolume == nullptr)
    return SEScalar::dNaN();
  return m_InletProbeVolume->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasOutletProbeVolume() const
{
  return m_OutletProbeVolume == nullptr ? false : m_OutletProbeVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetOutletProbeVolume()
{
  if (m_OutletProbeVolume == nullptr)
    m_OutletProbeVolume = new SEScalarVolume();
  return *m_OutletProbeVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetOutletProbeVolume(const VolumeUnit& unit) const
{
  if (m_OutletProbeVolume == nullptr)
    return SEScalar::dNaN();
  return m_OutletProbeVolume->GetValue(unit);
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

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasPumpVolume() const
{
  return m_PumpVolume == nullptr ? false : m_PumpVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetPumpVolume()
{
  if (m_PumpVolume == nullptr)
    m_PumpVolume = new SEScalarVolume();
  return *m_PumpVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetPumpVolume(const VolumeUnit& unit) const
{
  if (m_PumpVolume == nullptr)
    return SEScalar::dNaN();
  return m_PumpVolume->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasReturnCannulaVolume() const
{
  return m_ReturnCannulaVolume == nullptr ? false : m_ReturnCannulaVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetReturnCannulaVolume()
{
  if (m_ReturnCannulaVolume == nullptr)
    m_ReturnCannulaVolume = new SEScalarVolume();
  return *m_ReturnCannulaVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetReturnCannulaVolume(const VolumeUnit& unit) const
{
  if (m_ReturnCannulaVolume == nullptr)
    return SEScalar::dNaN();
  return m_ReturnCannulaVolume->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasReturnLimbVolume() const
{
  return m_ReturnLimbVolume == nullptr ? false : m_ReturnLimbVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetReturnLimbVolume()
{
  if (m_ReturnLimbVolume == nullptr)
    m_ReturnLimbVolume = new SEScalarVolume();
  return *m_ReturnLimbVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetReturnLimbVolume(const VolumeUnit& unit) const
{
  if (m_ReturnLimbVolume == nullptr)
    return SEScalar::dNaN();
  return m_ReturnLimbVolume->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasDrainageCannulaResistance() const
{
  return m_DrainageCannulaResistance == nullptr ? false : m_DrainageCannulaResistance->IsValid();
}
SEScalarPressureTimePerVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetDrainageCannulaResistance()
{
  if (m_DrainageCannulaResistance == nullptr)
    m_DrainageCannulaResistance = new SEScalarPressureTimePerVolume();
  return *m_DrainageCannulaResistance;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetDrainageCannulaResistance(const PressureTimePerVolumeUnit& unit) const
{
  if (m_DrainageCannulaResistance == nullptr)
    return SEScalar::dNaN();
  return m_DrainageCannulaResistance->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasDrainageLimbResistance() const
{
  return m_DrainageLimbResistance == nullptr ? false : m_DrainageLimbResistance->IsValid();
}
SEScalarPressureTimePerVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetDrainageLimbResistance()
{
  if (m_DrainageLimbResistance == nullptr)
    m_DrainageLimbResistance = new SEScalarPressureTimePerVolume();
  return *m_DrainageLimbResistance;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetDrainageLimbResistance(const PressureTimePerVolumeUnit& unit) const
{
  if (m_DrainageLimbResistance == nullptr)
    return SEScalar::dNaN();
  return m_DrainageLimbResistance->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasOxygenatorResistance() const
{
  return m_OxygenatorResistance == nullptr ? false : m_OxygenatorResistance->IsValid();
}
SEScalarPressureTimePerVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenatorResistance()
{
  if (m_OxygenatorResistance == nullptr)
    m_OxygenatorResistance = new SEScalarPressureTimePerVolume();
  return *m_OxygenatorResistance;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenatorResistance(const PressureTimePerVolumeUnit& unit) const
{
  if (m_OxygenatorResistance == nullptr)
    return SEScalar::dNaN();
  return m_OxygenatorResistance->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasReturnCannulaResistance() const
{
  return m_ReturnCannulaResistance == nullptr ? false : m_ReturnCannulaResistance->IsValid();
}
SEScalarPressureTimePerVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetReturnCannulaResistance()
{
  if (m_ReturnCannulaResistance == nullptr)
    m_ReturnCannulaResistance = new SEScalarPressureTimePerVolume();
  return *m_ReturnCannulaResistance;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetReturnCannulaResistance(const PressureTimePerVolumeUnit& unit) const
{
  if (m_ReturnCannulaResistance == nullptr)
    return SEScalar::dNaN();
  return m_ReturnCannulaResistance->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasReturnLimbResistance() const
{
  return m_ReturnLimbResistance == nullptr ? false : m_ReturnLimbResistance->IsValid();
}
SEScalarPressureTimePerVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetReturnLimbResistance()
{
  if (m_ReturnLimbResistance == nullptr)
    m_ReturnLimbResistance = new SEScalarPressureTimePerVolume();
  return *m_ReturnLimbResistance;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetReturnLimbResistance(const PressureTimePerVolumeUnit& unit) const
{
  if (m_ReturnLimbResistance == nullptr)
    return SEScalar::dNaN();
  return m_ReturnLimbResistance->GetValue(unit);
}

