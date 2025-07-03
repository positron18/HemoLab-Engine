/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/system/physiology/SECardiovascularMechanics.h"
#include "cdm/io/protobuf/PBProperties.h"
#include "cdm/io/protobuf/PBPhysiology.h"
#include "cdm/patient/actions/SECardiovascularMechanicsConfiguration.h"

#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarPressurePerVolume.h"
#include "cdm/properties/SEScalarPressureTimePerVolume.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerPressure.h"

SECardiovascularMechanics::SECardiovascularMechanics(Logger* logger) : Loggable(logger)
{
  m_Active = eSwitch::NullSwitch;
  m_ArterialCompliance = nullptr;
  m_PulmonaryCompliance = nullptr;
  m_SystemicCompliance = nullptr;
  m_VenousCompliance = nullptr;
  m_ArterialResistance = nullptr;
  m_PulmonaryResistance = nullptr;
  m_SystemicResistance = nullptr;
  m_VenousResistance = nullptr;
  m_HeartRate = nullptr;
  m_LeftHeartPeakElastance = nullptr;
  m_RightHeartPeakElastance = nullptr;
}

SECardiovascularMechanics::~SECardiovascularMechanics()
{
  SAFE_DELETE(m_ArterialCompliance);
  SAFE_DELETE(m_PulmonaryCompliance);
  SAFE_DELETE(m_SystemicCompliance);
  SAFE_DELETE(m_VenousCompliance);
  SAFE_DELETE(m_ArterialResistance);
  SAFE_DELETE(m_PulmonaryResistance);
  SAFE_DELETE(m_SystemicResistance);
  SAFE_DELETE(m_VenousResistance);
  SAFE_DELETE(m_HeartRate);
  SAFE_DELETE(m_LeftHeartPeakElastance);
  SAFE_DELETE(m_RightHeartPeakElastance);
}

void SECardiovascularMechanics::Clear()
{
  m_Active = eSwitch::NullSwitch;
  INVALIDATE_PROPERTY(m_ArterialCompliance);
  INVALIDATE_PROPERTY(m_PulmonaryCompliance);
  INVALIDATE_PROPERTY(m_SystemicCompliance);
  INVALIDATE_PROPERTY(m_VenousCompliance);
  INVALIDATE_PROPERTY(m_ArterialResistance);
  INVALIDATE_PROPERTY(m_PulmonaryResistance);
  INVALIDATE_PROPERTY(m_SystemicResistance);
  INVALIDATE_PROPERTY(m_VenousResistance);
  INVALIDATE_PROPERTY(m_HeartRate);
  INVALIDATE_PROPERTY(m_LeftHeartPeakElastance);
  INVALIDATE_PROPERTY(m_RightHeartPeakElastance);
}

bool SECardiovascularMechanics::SerializeToString(std::string& output, eSerializationFormat m) const
{
  return PBPhysiology::SerializeToString(*this, output, m);
}
bool SECardiovascularMechanics::SerializeToFile(const std::string& filename) const
{
  return PBPhysiology::SerializeToFile(*this, filename);
}
bool SECardiovascularMechanics::SerializeFromString(const std::string& src, eSerializationFormat m)
{
  return PBPhysiology::SerializeFromString(src, *this, m);
}
bool SECardiovascularMechanics::SerializeFromFile(const std::string& filename)
{
  return PBPhysiology::SerializeFromFile(filename, *this);
}

void SECardiovascularMechanics::ProcessConfiguration(SECardiovascularMechanicsConfiguration& config)
{
  if (config.GetMergeType() == eMergeType::Replace)
    Clear();
  if (config.HasSettings())
    Merge(config.GetSettings());
  else if (config.HasSettingsFile())
  {
    // Update the action with the file contents
    std::string cfg_file = config.GetSettingsFile();
    if (!config.GetSettings().SerializeFromFile(cfg_file))
      Error("Unable to load configuration file");
    Merge(config.GetSettings());
  }
}
void SECardiovascularMechanics::Merge(const SECardiovascularMechanics& from)
{
  if (from.m_Active != eSwitch::NullSwitch)
    SetActive(from.m_Active);

  COPY_PROPERTY(ArterialCompliance);
  COPY_PROPERTY(PulmonaryCompliance);
  COPY_PROPERTY(SystemicCompliance);
  COPY_PROPERTY(VenousCompliance);
  COPY_PROPERTY(ArterialResistance);
  COPY_PROPERTY(PulmonaryResistance);
  COPY_PROPERTY(SystemicResistance);
  COPY_PROPERTY(VenousResistance);
  COPY_PROPERTY(HeartRate);
  COPY_PROPERTY(LeftHeartPeakElastance);
  COPY_PROPERTY(RightHeartPeakElastance);
}

const SEScalar* SECardiovascularMechanics::GetScalar(const std::string& name)
{
  if (name.compare("ArterialCompliance") == 0)
    return &GetArterialCompliance();
  if (name.compare("PulmonaryCompliance") == 0)
    return &GetPulmonaryCompliance();
  if (name.compare("SystemicCompliance") == 0)
    return &GetSystemicCompliance();
  if (name.compare("VenousCompliance") == 0)
    return &GetVenousCompliance();
  if (name.compare("ArterialResistance") == 0)
    return &GetArterialResistance();
  if (name.compare("PulmonaryResistance") == 0)
    return &GetPulmonaryResistance();
  if (name.compare("SystemicResistance") == 0)
    return &GetSystemicResistance();
  if (name.compare("VenousResistance") == 0)
    return &GetVenousResistance();
  if (name.compare("HeartRate") == 0)
    return &GetHeartRate();
  if (name.compare("LeftHeartPeakElastance") == 0)
    return &GetLeftHeartPeakElastance();
  if (name.compare("RightHeartPeakElastance") == 0)
    return &GetRightHeartPeakElastance();

  return nullptr;
}

bool SECardiovascularMechanics::HasActive() const
{
  return m_Active!=eSwitch::NullSwitch;
}
void SECardiovascularMechanics::SetActive(eSwitch s)
{
  m_Active = s;
}
eSwitch SECardiovascularMechanics::GetActive() const
{
  return m_Active;
}


bool SECardiovascularMechanics::HasArterialCompliance() const
{
  return m_ArterialCompliance == nullptr ? false : m_ArterialCompliance->IsValid();
}
SEScalarVolumePerPressure& SECardiovascularMechanics::GetArterialCompliance()
{
  if (m_ArterialCompliance == nullptr)
    m_ArterialCompliance = new SEScalarVolumePerPressure();
  return *m_ArterialCompliance;
}
const SEScalarVolumePerPressure* SECardiovascularMechanics::GetArterialCompliance() const
{
  return m_ArterialCompliance;
}
double SECardiovascularMechanics::GetArterialCompliance(const VolumePerPressureUnit& unit) const
{
  if (m_ArterialCompliance == nullptr)
    return SEScalar::dNaN();
  return m_ArterialCompliance->GetValue(unit);
}

bool SECardiovascularMechanics::HasPulmonaryCompliance() const
{
  return m_PulmonaryCompliance == nullptr ? false : m_PulmonaryCompliance->IsValid();
}
SEScalarVolumePerPressure& SECardiovascularMechanics::GetPulmonaryCompliance()
{
  if (m_PulmonaryCompliance == nullptr)
    m_PulmonaryCompliance = new SEScalarVolumePerPressure();
  return *m_PulmonaryCompliance;
}
const SEScalarVolumePerPressure* SECardiovascularMechanics::GetPulmonaryCompliance() const
{
  return m_PulmonaryCompliance;
}
double SECardiovascularMechanics::GetPulmonaryCompliance(const VolumePerPressureUnit& unit) const
{
  if (m_PulmonaryCompliance == nullptr)
    return SEScalar::dNaN();
  return m_PulmonaryCompliance->GetValue(unit);
}

bool SECardiovascularMechanics::HasSystemicCompliance() const
{
  return m_SystemicCompliance == nullptr ? false : m_SystemicCompliance->IsValid();
}
SEScalarVolumePerPressure& SECardiovascularMechanics::GetSystemicCompliance()
{
  if (m_SystemicCompliance == nullptr)
    m_SystemicCompliance = new SEScalarVolumePerPressure();
  return *m_SystemicCompliance;
}
const SEScalarVolumePerPressure* SECardiovascularMechanics::GetSystemicCompliance() const
{
  return m_SystemicCompliance;
}
double SECardiovascularMechanics::GetSystemicCompliance(const VolumePerPressureUnit& unit) const
{
  if (m_SystemicCompliance == nullptr)
    return SEScalar::dNaN();
  return m_SystemicCompliance->GetValue(unit);
}

bool SECardiovascularMechanics::HasVenousCompliance() const
{
  return m_VenousCompliance == nullptr ? false : m_VenousCompliance->IsValid();
}
SEScalarVolumePerPressure& SECardiovascularMechanics::GetVenousCompliance()
{
  if (m_VenousCompliance == nullptr)
    m_VenousCompliance = new SEScalarVolumePerPressure();
  return *m_VenousCompliance;
}
const SEScalarVolumePerPressure* SECardiovascularMechanics::GetVenousCompliance() const
{
  return m_VenousCompliance;
}
double SECardiovascularMechanics::GetVenousCompliance(const VolumePerPressureUnit& unit) const
{
  if (m_VenousCompliance == nullptr)
    return SEScalar::dNaN();
  return m_VenousCompliance->GetValue(unit);
}

bool SECardiovascularMechanics::HasArterialResistance() const
{
  return m_ArterialResistance == nullptr ? false : m_ArterialResistance->IsValid();
}
SEScalarPressureTimePerVolume& SECardiovascularMechanics::GetArterialResistance()
{
  if (m_ArterialResistance == nullptr)
    m_ArterialResistance = new SEScalarPressureTimePerVolume();
  return *m_ArterialResistance;
}
const SEScalarPressureTimePerVolume* SECardiovascularMechanics::GetArterialResistance() const
{
  return m_ArterialResistance;
}
double SECardiovascularMechanics::GetArterialResistance(const PressureTimePerVolumeUnit& unit) const
{
  if (m_ArterialResistance == nullptr)
    return SEScalar::dNaN();
  return m_ArterialResistance->GetValue(unit);
}

bool SECardiovascularMechanics::HasPulmonaryResistance() const
{
  return m_PulmonaryResistance == nullptr ? false : m_PulmonaryResistance->IsValid();
}
SEScalarPressureTimePerVolume& SECardiovascularMechanics::GetPulmonaryResistance()
{
  if (m_PulmonaryResistance == nullptr)
    m_PulmonaryResistance = new SEScalarPressureTimePerVolume();
  return *m_PulmonaryResistance;
}
const SEScalarPressureTimePerVolume* SECardiovascularMechanics::GetPulmonaryResistance() const
{
  return m_PulmonaryResistance;
}
double SECardiovascularMechanics::GetPulmonaryResistance(const PressureTimePerVolumeUnit& unit) const
{
  if (m_PulmonaryResistance == nullptr)
    return SEScalar::dNaN();
  return m_PulmonaryResistance->GetValue(unit);
}

bool SECardiovascularMechanics::HasSystemicResistance() const
{
  return m_SystemicResistance == nullptr ? false : m_SystemicResistance->IsValid();
}
SEScalarPressureTimePerVolume& SECardiovascularMechanics::GetSystemicResistance()
{
  if (m_SystemicResistance == nullptr)
    m_SystemicResistance = new SEScalarPressureTimePerVolume();
  return *m_SystemicResistance;
}
const SEScalarPressureTimePerVolume* SECardiovascularMechanics::GetSystemicResistance() const
{
  return m_SystemicResistance;
}
double SECardiovascularMechanics::GetSystemicResistance(const PressureTimePerVolumeUnit& unit) const
{
  if (m_SystemicResistance == nullptr)
    return SEScalar::dNaN();
  return m_SystemicResistance->GetValue(unit);
}

bool SECardiovascularMechanics::HasVenousResistance() const
{
  return m_VenousResistance == nullptr ? false : m_VenousResistance->IsValid();
}
SEScalarPressureTimePerVolume& SECardiovascularMechanics::GetVenousResistance()
{
  if (m_VenousResistance == nullptr)
    m_VenousResistance = new SEScalarPressureTimePerVolume();
  return *m_VenousResistance;
}
const SEScalarPressureTimePerVolume* SECardiovascularMechanics::GetVenousResistance() const
{
  return m_VenousResistance;
}
double SECardiovascularMechanics::GetVenousResistance(const PressureTimePerVolumeUnit& unit) const
{
  if (m_VenousResistance == nullptr)
    return SEScalar::dNaN();
  return m_VenousResistance->GetValue(unit);
}

bool SECardiovascularMechanics::HasHeartRate() const
{
  return m_HeartRate == nullptr ? false : m_HeartRate->IsValid();
}
SEScalarFrequency& SECardiovascularMechanics::GetHeartRate()
{
  if (m_HeartRate == nullptr)
    m_HeartRate = new SEScalarFrequency();
  return *m_HeartRate;
}
const SEScalarFrequency* SECardiovascularMechanics::GetHeartRate() const
{
  return m_HeartRate;
}
double SECardiovascularMechanics::GetHeartRate(const FrequencyUnit& unit) const
{
  if (m_HeartRate == nullptr)
    return SEScalar::dNaN();
  return m_HeartRate->GetValue(unit);
}

bool SECardiovascularMechanics::HasLeftHeartPeakElastance() const
{
  return m_LeftHeartPeakElastance == nullptr ? false : m_LeftHeartPeakElastance->IsValid();
}
SEScalarPressurePerVolume& SECardiovascularMechanics::GetLeftHeartPeakElastance()
{
  if (m_LeftHeartPeakElastance == nullptr)
    m_LeftHeartPeakElastance = new SEScalarPressurePerVolume();
  return *m_LeftHeartPeakElastance;
}
const SEScalarPressurePerVolume* SECardiovascularMechanics::GetLeftHeartPeakElastance() const
{
  return m_LeftHeartPeakElastance;
}
double SECardiovascularMechanics::GetLeftHeartPeakElastance(const PressurePerVolumeUnit& unit) const
{
  if (m_LeftHeartPeakElastance == nullptr)
    return SEScalar::dNaN();
  return m_LeftHeartPeakElastance->GetValue(unit);
}

bool SECardiovascularMechanics::HasRightHeartPeakElastance() const
{
  return m_RightHeartPeakElastance == nullptr ? false : m_RightHeartPeakElastance->IsValid();
}
SEScalarPressurePerVolume& SECardiovascularMechanics::GetRightHeartPeakElastance()
{
  if (m_RightHeartPeakElastance == nullptr)
    m_RightHeartPeakElastance = new SEScalarPressurePerVolume();
  return *m_RightHeartPeakElastance;
}
const SEScalarPressurePerVolume* SECardiovascularMechanics::GetRightHeartPeakElastance() const
{
  return m_RightHeartPeakElastance;
}
double SECardiovascularMechanics::GetRightHeartPeakElastance(const PressurePerVolumeUnit& unit) const
{
  if (m_RightHeartPeakElastance == nullptr)
    return SEScalar::dNaN();
  return m_RightHeartPeakElastance->GetValue(unit);
}

std::string SECardiovascularMechanics::ToString() const
{
  std::stringstream str;
  str << "Cardiovascular Mechanics:" << std::endl;
  str << "\tActive: " << (m_Active == eSwitch::On ? "On" : (m_Active == eSwitch::Off ? "Off" : "Not Set")) << std::endl;
  if (HasArterialCompliance())
    str << "\tArterial Compliance: " << *GetArterialCompliance() << std::endl;
  if (HasPulmonaryCompliance())
    str << "\tPulmonary Compliance: " << *GetPulmonaryCompliance() << std::endl;
  if (HasSystemicCompliance())
    str << "\tSystemic Compliance: " << *GetSystemicCompliance() << std::endl;
  if (HasVenousCompliance())
    str << "\tVenous Compliance: " << *GetVenousCompliance() << std::endl;
  if (HasArterialResistance())
    str << "\tArterial Resistance: " << *GetArterialResistance() << std::endl;
  if (HasPulmonaryResistance())
    str << "\tPulmonary Resistance: " << *GetPulmonaryResistance() << std::endl;
  if (HasSystemicResistance())
    str << "\tSystemic Resistance: " << *GetSystemicResistance() << std::endl;
  if (HasVenousResistance())
    str << "\tVenous Resistance: " << *GetVenousResistance() << std::endl;
  if (HasHeartRate())
    str << "\tHeart Rate: " << *GetHeartRate() << std::endl;
  if (HasLeftHeartPeakElastance())
    str << "\tLeft Heart Peak Elastance: " << *GetLeftHeartPeakElastance() << std::endl;
  if (HasRightHeartPeakElastance())
    str << "\tRight Heart Peak Elastance: " << *GetRightHeartPeakElastance() << std::endl;
  return str.str();
}
void SECardiovascularMechanics::ToString(std::ostream& str) const
{
  str << ToString();
}