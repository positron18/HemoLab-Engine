/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/SEExtracorporealMembraneOxygenationDeviceSettings.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/actions/SEExtracorporealMembraneOxygenationDeviceConfiguration.h"

#include "cdm/properties/SEScalarPressureTimePerVolume.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarVolumePerTimePressure.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarPressure.h"

#include "cdm/io/protobuf/PBExtracorporealMembraneOxygenationDevice.h"

SEExtracorporealMembraneOxygenationDeviceSettings::SEExtracorporealMembraneOxygenationDeviceSettings(Logger* logger) : Loggable(logger)
{
  m_InletLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;
  m_OutletLocation = eExtracorporealMembraneOxygenationDevice_CannulationLocation::NullCannulationLocation;

  m_PumpFlow = nullptr;

  m_CarbonDioxideRate = nullptr;
  m_OxygenRate = nullptr;
  
  // Oxygenator Diffusing Parameters
  m_CarbonDioxideMembraneDiffusingCapacity = nullptr;
  m_FractionOfSweepGasOxygen = nullptr;
  m_OxygenMembraneDiffusingCapacity = nullptr;
  m_SweepGasPressure = nullptr;
  m_SweepGasFlow = nullptr;

  m_BagCompound = nullptr;
  m_BagVolume = nullptr;
  m_InfuserRate = nullptr;

  m_DrainageCannulaVolume = nullptr;
  m_DrainageLimbVolume = nullptr;
  m_InfuserVolume = nullptr;
  m_InletProbeVolume = nullptr;
  m_OutletProbeVolume = nullptr;
  m_OxygenatorLiquidVolume = nullptr;
  m_PumpVolume = nullptr;
  m_ReturnCannulaVolume = nullptr;
  m_ReturnLimbVolume = nullptr;

  // Gas Volumes
  m_OxygenatorGasVolume = nullptr;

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
  SAFE_DELETE(m_CarbonDioxideMembraneDiffusingCapacity)
  SAFE_DELETE(m_FractionOfSweepGasOxygen)
  SAFE_DELETE(m_OxygenMembraneDiffusingCapacity)
  SAFE_DELETE(m_SweepGasPressure)
  SAFE_DELETE(m_SweepGasFlow)

  m_BagCompound = nullptr;
  SAFE_DELETE(m_BagVolume)
  SAFE_DELETE(m_InfuserRate)

  SAFE_DELETE(m_DrainageCannulaVolume)
  SAFE_DELETE(m_DrainageLimbVolume)
  SAFE_DELETE(m_InfuserVolume)
  SAFE_DELETE(m_InletProbeVolume)
  SAFE_DELETE(m_OutletProbeVolume)
  SAFE_DELETE(m_OxygenatorLiquidVolume)
  SAFE_DELETE(m_PumpVolume)
  SAFE_DELETE(m_ReturnCannulaVolume)
  SAFE_DELETE(m_ReturnLimbVolume)

  SAFE_DELETE(m_OxygenatorGasVolume)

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
  INVALIDATE_PROPERTY(m_CarbonDioxideMembraneDiffusingCapacity);
  INVALIDATE_PROPERTY(m_FractionOfSweepGasOxygen);
  INVALIDATE_PROPERTY(m_OxygenMembraneDiffusingCapacity);
  INVALIDATE_PROPERTY(m_SweepGasPressure);
  INVALIDATE_PROPERTY(m_SweepGasFlow);

  m_BagCompound = nullptr;
  INVALIDATE_PROPERTY(m_BagVolume);
  INVALIDATE_PROPERTY(m_InfuserRate);

  INVALIDATE_PROPERTY(m_DrainageCannulaVolume);
  INVALIDATE_PROPERTY(m_DrainageLimbVolume);
  INVALIDATE_PROPERTY(m_InfuserVolume);
  INVALIDATE_PROPERTY(m_InletProbeVolume);
  INVALIDATE_PROPERTY(m_OutletProbeVolume);
  INVALIDATE_PROPERTY(m_OxygenatorLiquidVolume);
  INVALIDATE_PROPERTY(m_PumpVolume);
  INVALIDATE_PROPERTY(m_ReturnCannulaVolume);
  INVALIDATE_PROPERTY(m_ReturnLimbVolume);

  INVALIDATE_PROPERTY(m_OxygenatorGasVolume);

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
  COPY_PROPERTY(CarbonDioxideMembraneDiffusingCapacity);
  COPY_PROPERTY(FractionOfSweepGasOxygen);
  COPY_PROPERTY(OxygenMembraneDiffusingCapacity);
  COPY_PROPERTY(SweepGasPressure);
  COPY_PROPERTY(SweepGasFlow);
  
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
  COPY_PROPERTY(OxygenatorLiquidVolume);
  COPY_PROPERTY(PumpVolume);
  COPY_PROPERTY(ReturnCannulaVolume);
  COPY_PROPERTY(ReturnLimbVolume);

  COPY_PROPERTY(OxygenatorGasVolume);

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
  if (name == "CarbonDioxideMembraneDiffusingCapacity")
    return &GetCarbonDioxideMembraneDiffusingCapacity();
  if (name == "FractionOfSweepGasOxygen")
    return &GetFractionOfSweepGasOxygen();
  if (name == "OxygenMembraneDiffusingCapacity")
    return &GetOxygenMembraneDiffusingCapacity();
  if (name == "SweepGasPressure")
    return &GetSweepGasPressure();
  if (name == "SweepGasFlow")
    return &GetSweepGasFlow();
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
  if (name == "OxygenatorLiquidVolume")
    return &GetOxygenatorLiquidVolume();
  if (name == "PumpVolume")
    return &GetPumpVolume();
  if (name == "ReturnCannulaVolume")
    return &GetReturnCannulaVolume();
  if (name == "ReturnLimbVolume")
    return &GetReturnLimbVolume();
  if (name == "OxygenatorGasVolume")
    return &GetOxygenatorGasVolume();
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

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasCarbonDioxideMembraneDiffusingCapacity() const
{
  return m_CarbonDioxideMembraneDiffusingCapacity == nullptr ? false : m_CarbonDioxideMembraneDiffusingCapacity->IsValid();
}
SEScalarVolumePerTimePressure& SEExtracorporealMembraneOxygenationDeviceSettings::GetCarbonDioxideMembraneDiffusingCapacity()
{
  if (m_CarbonDioxideMembraneDiffusingCapacity == nullptr)
    m_CarbonDioxideMembraneDiffusingCapacity = new SEScalarVolumePerTimePressure();
  return *m_CarbonDioxideMembraneDiffusingCapacity;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetCarbonDioxideMembraneDiffusingCapacity(const VolumePerTimePressureUnit& unit) const
{
  if (m_CarbonDioxideMembraneDiffusingCapacity == nullptr)
    return SEScalar::dNaN();
  return m_CarbonDioxideMembraneDiffusingCapacity->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasFractionOfSweepGasOxygen() const
{
  return m_FractionOfSweepGasOxygen == nullptr ? false : m_FractionOfSweepGasOxygen->IsValid();
}
SEScalar0To1& SEExtracorporealMembraneOxygenationDeviceSettings::GetFractionOfSweepGasOxygen()
{
  if (m_FractionOfSweepGasOxygen == nullptr)
    m_FractionOfSweepGasOxygen = new SEScalar0To1();
  return *m_FractionOfSweepGasOxygen;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetFractionOfSweepGasOxygen() const
{
  if (m_FractionOfSweepGasOxygen == nullptr)
    return SEScalar::dNaN();
  return m_FractionOfSweepGasOxygen->GetValue();
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasOxygenMembraneDiffusingCapacity() const
{
  return m_OxygenMembraneDiffusingCapacity == nullptr ? false : m_OxygenMembraneDiffusingCapacity->IsValid();
}
SEScalarVolumePerTimePressure& SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenMembraneDiffusingCapacity()
{
  if (m_OxygenMembraneDiffusingCapacity == nullptr)
    m_OxygenMembraneDiffusingCapacity = new SEScalarVolumePerTimePressure();
  return *m_OxygenMembraneDiffusingCapacity;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenMembraneDiffusingCapacity(const VolumePerTimePressureUnit& unit) const
{
  if (m_OxygenMembraneDiffusingCapacity == nullptr)
    return SEScalar::dNaN();
  return m_OxygenMembraneDiffusingCapacity->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasSweepGasPressure() const
{
  return m_SweepGasPressure == nullptr ? false : m_SweepGasPressure->IsValid();
}
SEScalarPressure& SEExtracorporealMembraneOxygenationDeviceSettings::GetSweepGasPressure()
{
  if (m_SweepGasPressure == nullptr)
    m_SweepGasPressure = new SEScalarPressure();
  return *m_SweepGasPressure;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetSweepGasPressure(const PressureUnit& unit) const
{
  if (m_SweepGasPressure == nullptr)
    return SEScalar::dNaN();
  return m_SweepGasPressure->GetValue(unit);
}

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasSweepGasFlow() const
{
  return m_SweepGasFlow == nullptr ? false : m_SweepGasFlow->IsValid();
}
SEScalarVolumePerTime& SEExtracorporealMembraneOxygenationDeviceSettings::GetSweepGasFlow()
{
  if (m_SweepGasFlow == nullptr)
    m_SweepGasFlow = new SEScalarVolumePerTime();
  return *m_SweepGasFlow;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetSweepGasFlow(const VolumePerTimeUnit& unit) const
{
  if (m_SweepGasFlow == nullptr)
    return SEScalar::dNaN();
  return m_SweepGasFlow->GetValue(unit);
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

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasOxygenatorLiquidVolume() const
{
  return m_OxygenatorLiquidVolume == nullptr ? false : m_OxygenatorLiquidVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenatorLiquidVolume()
{
  if (m_OxygenatorLiquidVolume == nullptr)
    m_OxygenatorLiquidVolume = new SEScalarVolume();
  return *m_OxygenatorLiquidVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenatorLiquidVolume(const VolumeUnit& unit) const
{
  if (m_OxygenatorLiquidVolume == nullptr)
    return SEScalar::dNaN();
  return m_OxygenatorLiquidVolume->GetValue(unit);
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

bool SEExtracorporealMembraneOxygenationDeviceSettings::HasOxygenatorGasVolume() const
{
  return m_OxygenatorGasVolume == nullptr ? false : m_OxygenatorGasVolume->IsValid();
}
SEScalarVolume& SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenatorGasVolume()
{
  if (m_OxygenatorGasVolume == nullptr)
    m_OxygenatorGasVolume = new SEScalarVolume();
  return *m_OxygenatorGasVolume;
}
double SEExtracorporealMembraneOxygenationDeviceSettings::GetOxygenatorGasVolume(const VolumeUnit& unit) const
{
  if (m_OxygenatorGasVolume == nullptr)
    return SEScalar::dNaN();
  return m_OxygenatorGasVolume->GetValue(unit);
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
