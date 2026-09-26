/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/substance/SESubstanceAerosol.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarNegative1To1.h"
#include "cdm/properties/SEHistogramFractionVsLength.h"

SESubstanceAerosol::SESubstanceAerosol(Logger* logger) : SESubstanceAerosolization(logger)
{
  m_Concentration = nullptr;
}

SESubstanceAerosol::~SESubstanceAerosol()
{
  SAFE_DELETE(m_Concentration);
}

void SESubstanceAerosol::Clear()
{
  SESubstanceAerosolization::Clear();
  INVALIDATE_PROPERTY(m_Concentration);
}

void SESubstanceAerosol::Zero()
{
  SESubstanceAerosolization::Zero();
  GetConcentration().SetValue(0, MassPerVolumeUnit::g_Per_cm3);
}

bool SESubstanceAerosol::IsValid() const
{
  return HasBronchioleModifier() &&
         HasConcentration() &&
         HasInflammationCoefficient() &&
         HasParticulateSizeDistribution();
}

const SEScalar* SESubstanceAerosol::GetScalar(const std::string& name)
{
  if (name.compare("Concentration") == 0)
    return &GetConcentration();
  return SESubstanceAerosolization::GetScalar(name);
}

bool SESubstanceAerosol::HasConcentration() const
{
  return (m_Concentration == nullptr) ? false : m_Concentration->IsValid();
}
SEScalarMassPerVolume& SESubstanceAerosol::GetConcentration()
{
  if (m_Concentration == nullptr)
    m_Concentration = new SEScalarMassPerVolume();
  return *m_Concentration;
}
const SEScalarMassPerVolume* SESubstanceAerosol::GetConcentration() const
{
  return m_Concentration;
}
double SESubstanceAerosol::GetConcentration(const MassPerVolumeUnit& unit) const
{
  if (m_Concentration == nullptr)
    return SEScalar::dNaN();
  return m_Concentration->GetValue(unit);
}
