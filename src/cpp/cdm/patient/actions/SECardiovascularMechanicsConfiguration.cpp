/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/patient/actions/SECardiovascularMechanicsConfiguration.h"
#include "cdm/system/physiology/SECardiovascularMechanics.h"
#include "cdm/io/protobuf/PBPatientActions.h"

SECardiovascularMechanicsConfiguration::SECardiovascularMechanicsConfiguration(Logger* logger) : SEPatientAction(logger)
{
  m_SettingsFile = "";
  m_Settings = nullptr;
  m_MergeType = eMergeType::Append;
}

SECardiovascularMechanicsConfiguration::~SECardiovascularMechanicsConfiguration()
{
  m_SettingsFile = "";
  SAFE_DELETE(m_Settings);
}

void SECardiovascularMechanicsConfiguration::Clear()
{
  SEPatientAction::Clear();
  m_SettingsFile = "";
  if (m_Settings)
    m_Settings->Clear();
  m_MergeType = eMergeType::Append;
}

void SECardiovascularMechanicsConfiguration::Copy(const SECardiovascularMechanicsConfiguration& src, bool /*preserveState*/)
{
  //if(preserveState) // Cache any state before copy,
  PBPatientAction::Copy(src, *this);
  //if(preserveState) // Put back any state
}

bool SECardiovascularMechanicsConfiguration::IsValid() const
{
  return SEPatientAction::IsValid() &&(HasSettings() || HasSettingsFile());
}

bool SECardiovascularMechanicsConfiguration::IsActive() const
{
  return SEPatientAction::IsActive();
}
void SECardiovascularMechanicsConfiguration::Deactivate()
{
  SEPatientAction::Deactivate();
  Clear();//No stateful properties
}

const SEScalar* SECardiovascularMechanicsConfiguration::GetScalar(const std::string& name)
{
  return GetSettings().GetScalar(name);
}

bool SECardiovascularMechanicsConfiguration::HasSettings() const
{
  return m_Settings != nullptr;
}
SECardiovascularMechanics& SECardiovascularMechanicsConfiguration::GetSettings()
{
  if (m_Settings == nullptr)
    m_Settings = new SECardiovascularMechanics(GetLogger());
  return *m_Settings;
}
const SECardiovascularMechanics* SECardiovascularMechanicsConfiguration::GetSettings() const
{
  return m_Settings;
}

std::string SECardiovascularMechanicsConfiguration::GetSettingsFile() const
{
  return m_SettingsFile;
}
void SECardiovascularMechanicsConfiguration::SetSettingsFile(const std::string& fileName)
{
  m_SettingsFile = fileName;
}
bool SECardiovascularMechanicsConfiguration::HasSettingsFile() const
{
  return !m_SettingsFile.empty();
}


void SECardiovascularMechanicsConfiguration::SetMergeType(eMergeType m)
{
  m_MergeType = m;
}
eMergeType SECardiovascularMechanicsConfiguration::GetMergeType() const
{
  return m_MergeType;
}