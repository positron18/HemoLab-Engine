/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/engine/SELiquidCompartmentsSubstanceModification.h"
#include "cdm/io/protobuf/PBActions.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/properties/SEScalar.h"

SELiquidCompartmentsSubstanceModification::SELiquidCompartmentsSubstanceModification(Logger* logger) : SEAction(logger)
{

}

SELiquidCompartmentsSubstanceModification::~SELiquidCompartmentsSubstanceModification()
{

}

void SELiquidCompartmentsSubstanceModification::Clear()
{
  SEAction::Clear();
  m_Modifiers.clear();
  DELETE_VECTOR(m_Modifiers);
}

void SELiquidCompartmentsSubstanceModification::Copy(const SELiquidCompartmentsSubstanceModification& src)
{
  PBAction::Copy(src, *this);
}

bool SELiquidCompartmentsSubstanceModification::IsValid() const
{ 
  return HasModifier();
}
bool SELiquidCompartmentsSubstanceModification::Modifier::IsValid() const
{
  if (Substance.length() > 0 && Compartment.length() > 0)
  {
    if (MassIncrement.IsValid())
      return true;
  }
  return false;
}

const SEScalar* SELiquidCompartmentsSubstanceModification::GetScalar(const std::string& /*name*/)
{
  // Probably want to iterate over the properties and look for the name?
  return nullptr;
}

bool SELiquidCompartmentsSubstanceModification::HasModifier() const
{
  for (const auto m : m_Modifiers)
  {
    if (m->IsValid())
      return true;
  }
  return false;
}

SELiquidCompartmentsSubstanceModification::Modifier& SELiquidCompartmentsSubstanceModification::GetModifier(const std::string& cmpt, const std::string& sub)
{
  for (auto& m : m_Modifiers)
  {
    if (m->Compartment == cmpt && m->Substance == sub)
    {
      return *m;
    }
  }
  Modifier* m = new Modifier();
  m_Modifiers.push_back(m);
  m->Compartment = cmpt;
  m->Substance = sub;
  return *m;
}
