/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/patient/actions/SEThermalBurn.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarArea.h"
#include "cdm/io/protobuf/PBPatientActions.h"

//-----------------------------------------------------------------------------
// SEBurnWound
//-----------------------------------------------------------------------------

SEBurnWound::SEBurnWound()
{
  m_SurfaceAreaFraction = nullptr;
  m_SurfaceArea = nullptr;
  m_Severity = nullptr;
}

SEBurnWound::~SEBurnWound()
{
  SAFE_DELETE(m_SurfaceAreaFraction);
  SAFE_DELETE(m_SurfaceArea);
  SAFE_DELETE(m_Severity);
}

void SEBurnWound::Clear()
{
  INVALIDATE_PROPERTY(m_SurfaceAreaFraction);
  INVALIDATE_PROPERTY(m_SurfaceArea);
  INVALIDATE_PROPERTY(m_Severity);
}

bool SEBurnWound::IsValid() const
{
  return (HasSurfaceAreaFraction() || HasSurfaceArea()) && HasSeverity();
}

bool SEBurnWound::HasSurfaceAreaFraction() const
{
  return m_SurfaceAreaFraction == nullptr ? false : m_SurfaceAreaFraction->IsValid();
}
SEScalar0To1& SEBurnWound::GetSurfaceAreaFraction()
{
  if (m_SurfaceAreaFraction == nullptr)
    m_SurfaceAreaFraction = new SEScalar0To1();
  return *m_SurfaceAreaFraction;
}
double SEBurnWound::GetSurfaceAreaFraction() const
{
  if (m_SurfaceAreaFraction == nullptr)
    return SEScalar::dNaN();
  return m_SurfaceAreaFraction->GetValue();
}

bool SEBurnWound::HasSurfaceArea() const
{
  return m_SurfaceArea == nullptr ? false : m_SurfaceArea->IsValid();
}
SEScalarArea& SEBurnWound::GetSurfaceArea()
{
  if (m_SurfaceArea == nullptr)
    m_SurfaceArea = new SEScalarArea();
  return *m_SurfaceArea;
}
double SEBurnWound::GetSurfaceArea(const AreaUnit& unit) const
{
  if (m_SurfaceArea == nullptr)
    return SEScalar::dNaN();
  return m_SurfaceArea->GetValue(unit);
}

bool SEBurnWound::HasSeverity() const
{
  return m_Severity == nullptr ? false : m_Severity->IsValid();
}
SEScalar0To1& SEBurnWound::GetSeverity()
{
  if (m_Severity == nullptr)
    m_Severity = new SEScalar0To1();
  return *m_Severity;
}
double SEBurnWound::GetSeverity() const
{
  if (m_Severity == nullptr)
    return SEScalar::dNaN();
  return m_Severity->GetValue();
}

//-----------------------------------------------------------------------------
// SEThermalBurn
//-----------------------------------------------------------------------------

SEThermalBurn::SEThermalBurn(Logger* logger) : SEPatientAction(logger)
{
  m_TotalBodySurfaceArea = nullptr;
  m_TotalWeightedSeverity = nullptr;
}

SEThermalBurn::~SEThermalBurn()
{
  DELETE_MAP_SECOND(m_Wounds);
  SAFE_DELETE(m_TotalBodySurfaceArea);
  SAFE_DELETE(m_TotalWeightedSeverity);
}

void SEThermalBurn::Clear()
{
  SEPatientAction::Clear();
  for (auto itr : m_Wounds)
    if (itr.second != nullptr)
      itr.second->Clear();
  INVALIDATE_PROPERTY(m_TotalBodySurfaceArea);
  INVALIDATE_PROPERTY(m_TotalWeightedSeverity);
}

void SEThermalBurn::Copy(const SEThermalBurn& src, bool preserveState)
{
  double tbsa = SEScalar::dNaN();
  double tws = SEScalar::dNaN();
  if (preserveState && HasTotalBodySurfaceArea())
    tbsa = GetTotalBodySurfaceArea().GetValue();
  if (preserveState && HasTotalWeightedSeverity())
    tws = GetTotalWeightedSeverity().GetValue();
  PBPatientAction::Copy(src, *this);
  // Restore state
  if (preserveState && !std::isnan(tbsa))
    GetTotalBodySurfaceArea().SetValue(tbsa);
  if (preserveState && !std::isnan(tws))
    GetTotalWeightedSeverity().SetValue(tws);
}

bool SEThermalBurn::IsValid() const
{
  return HasWound();
}

bool SEThermalBurn::IsActive() const
{
  if (!SEPatientAction::IsActive())
    return false;
  if (!HasWound())
    return false;
  return true;
}
void SEThermalBurn::Activate()
{
  SEPatientAction::Activate();
}
void SEThermalBurn::Deactivate()
{
  SEPatientAction::Deactivate();
  Clear();
}

const SEScalar* SEThermalBurn::GetScalar(const std::string& name)
{
  if (name == "TotalBodySurfaceArea")
    return &GetTotalBodySurfaceArea();
  if (name == "TotalWeightedSeverity")
    return &GetTotalWeightedSeverity();
  return nullptr;
}

bool SEThermalBurn::HasWound() const
{
  for (auto itr : m_Wounds)
    if (itr.second != nullptr && itr.second->IsValid())
      return true;
  return false;
}
BurnWoundMap& SEThermalBurn::GetWounds()
{
  return m_Wounds;
}
const BurnWoundMap& SEThermalBurn::GetWounds() const
{
  return m_Wounds;
}

bool SEThermalBurn::HasWound(eThermalBurn_Compartment cmpt) const
{
  auto w = m_Wounds.find(cmpt);
  if (w == m_Wounds.end())
    return false;
  if (w->second == nullptr)
    return false;
  return w->second->IsValid();
}
SEBurnWound& SEThermalBurn::GetWound(eThermalBurn_Compartment cmpt)
{
  SEBurnWound* w = m_Wounds[cmpt];
  if (w == nullptr)
  {
    w = new SEBurnWound();
    m_Wounds[cmpt] = w;
  }
  return *w;
}
const SEBurnWound* SEThermalBurn::GetWound(eThermalBurn_Compartment cmpt) const
{
  auto w = m_Wounds.find(cmpt);
  if (w == m_Wounds.end())
    return nullptr;
  return w->second;
}

bool SEThermalBurn::HasTotalBodySurfaceArea() const
{
  return m_TotalBodySurfaceArea == nullptr ? false : m_TotalBodySurfaceArea->IsValid();
}
SEScalar0To1& SEThermalBurn::GetTotalBodySurfaceArea()
{
  if (m_TotalBodySurfaceArea == nullptr)
    m_TotalBodySurfaceArea = new SEScalar0To1();
  return *m_TotalBodySurfaceArea;
}
double SEThermalBurn::GetTotalBodySurfaceArea() const
{
  if (m_TotalBodySurfaceArea == nullptr)
    return SEScalar::dNaN();
  return m_TotalBodySurfaceArea->GetValue();
}

bool SEThermalBurn::HasTotalWeightedSeverity() const
{
  return m_TotalWeightedSeverity == nullptr ? false : m_TotalWeightedSeverity->IsValid();
}
SEScalar0To1& SEThermalBurn::GetTotalWeightedSeverity()
{
  if (m_TotalWeightedSeverity == nullptr)
    m_TotalWeightedSeverity = new SEScalar0To1();
  return *m_TotalWeightedSeverity;
}
double SEThermalBurn::GetTotalWeightedSeverity() const
{
  if (m_TotalWeightedSeverity == nullptr)
    return SEScalar::dNaN();
  return m_TotalWeightedSeverity->GetValue();
}
