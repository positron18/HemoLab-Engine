/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
#include "cdm/CommonDefs.h"
#include "cdm/substance/SESubstanceBioavailability.h"
#include "cdm/properties/SEScalar0To1.h"

SESubstanceBioavailability::SESubstanceBioavailability(Logger* logger) : Loggable(logger)
{
  m_Inhaled = nullptr;
  m_Intraarterial = nullptr;
  m_Intramuscular = nullptr;
  m_Intravenous = nullptr;
}

SESubstanceBioavailability::~SESubstanceBioavailability()
{
  SAFE_DELETE(m_Inhaled);
  SAFE_DELETE(m_Intraarterial);
  SAFE_DELETE(m_Intramuscular);
  SAFE_DELETE(m_Intravenous);
}

void SESubstanceBioavailability::Clear()
{
  INVALIDATE_PROPERTY(m_Inhaled);
  INVALIDATE_PROPERTY(m_Intraarterial);
  INVALIDATE_PROPERTY(m_Intramuscular);
  INVALIDATE_PROPERTY(m_Intravenous);
}

const SEScalar* SESubstanceBioavailability::GetScalar(const std::string& name)
{
  if (name.compare("Inhaled") == 0)
    return &GetInhaled();
  if (name.compare("Intraarterial") == 0)
    return &GetIntraarterial();
  if (name.compare("Intramuscular") == 0)
    return &GetIntramuscular();
  if (name.compare("Intravenous") == 0)
    return &GetIntravenous();
  return nullptr;
}

bool SESubstanceBioavailability::HasInhaled() const
{
  return m_Inhaled ==nullptr?false: m_Inhaled->IsValid();
}
SEScalar0To1& SESubstanceBioavailability::GetInhaled()
{
  if(m_Inhaled ==nullptr)
    m_Inhaled = new SEScalar0To1();
  return *m_Inhaled;
}
double SESubstanceBioavailability::GetInhaled() const
{
  if (m_Inhaled == nullptr)
    return SEScalar::dNaN();
  return m_Inhaled->GetValue();
}

bool SESubstanceBioavailability::HasIntraarterial() const
{
  return m_Intraarterial == nullptr ? false : m_Intraarterial->IsValid();
}
SEScalar0To1& SESubstanceBioavailability::GetIntraarterial()
{
  if (m_Intraarterial == nullptr)
    m_Intraarterial = new SEScalar0To1();
  return *m_Intraarterial;
}
double SESubstanceBioavailability::GetIntraarterial() const
{
  if (m_Intraarterial == nullptr)
    return SEScalar::dNaN();
  return m_Intraarterial->GetValue();
}

bool SESubstanceBioavailability::HasIntramuscular() const
{
  return m_Intramuscular == nullptr ? false : m_Intramuscular->IsValid();
}
SEScalar0To1& SESubstanceBioavailability::GetIntramuscular()
{
  if (m_Intramuscular == nullptr)
    m_Intramuscular = new SEScalar0To1();
  return *m_Intramuscular;
}
double SESubstanceBioavailability::GetIntramuscular() const
{
  if (m_Intramuscular == nullptr)
    return SEScalar::dNaN();
  return m_Intramuscular->GetValue();
}

bool SESubstanceBioavailability::HasIntravenous() const
{
  return m_Intravenous == nullptr ? false : m_Intravenous->IsValid();
}
SEScalar0To1& SESubstanceBioavailability::GetIntravenous()
{
  if (m_Intravenous == nullptr)
    m_Intravenous = new SEScalar0To1();
  return *m_Intravenous;
}
double SESubstanceBioavailability::GetIntravenous() const
{
  if (m_Intravenous == nullptr)
    return SEScalar::dNaN();
  return m_Intravenous->GetValue();
}