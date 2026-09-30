/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/substance/SESubstanceConcentration.h"
#include "cdm/properties/SEScalarMassPerVolume.h"

SESubstanceConcentration::SESubstanceConcentration(const SESubstance& substance) : Loggable(substance.GetLogger()), m_Substance(substance)
{
  m_Concentration=nullptr;
}

SESubstanceConcentration::~SESubstanceConcentration()
{
  SAFE_DELETE(m_Concentration);
}

void SESubstanceConcentration::Clear()
{
  INVALIDATE_PROPERTY(m_Concentration);
}

bool SESubstanceConcentration::IsValid() const
{
  if (!HasConcentration())
    return false;
  return true;
}

const SEScalar* SESubstanceConcentration::GetScalar(const std::string& name)
{
  if (name.compare("Concentration") == 0)
    return &GetConcentration();
  return nullptr;
}

bool SESubstanceConcentration::HasConcentration() const
{
  return (m_Concentration==nullptr)?false:m_Concentration->IsValid();
}
SEScalarMassPerVolume& SESubstanceConcentration::GetConcentration()
{
  if(m_Concentration==nullptr)
    m_Concentration=new SEScalarMassPerVolume();
  return *m_Concentration;
}
const SEScalarMassPerVolume* SESubstanceConcentration::GetConcentration() const
{
  return m_Concentration;
}
double SESubstanceConcentration::GetConcentration(const MassPerVolumeUnit& unit) const
{
  if (m_Concentration == nullptr)
    return SEScalar::dNaN();
  return m_Concentration->GetValue(unit);
}

const SESubstance& SESubstanceConcentration::GetSubstance() const
{
  return m_Substance;
}
