/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/patient/actions/SEAcuteAnemia.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/io/protobuf/PBPatientActions.h"

SEAcuteAnemia::SEAcuteAnemia(Logger* logger) : SEPatientAction(logger)
{
  m_ReductionFactor=nullptr;
}

SEAcuteAnemia::~SEAcuteAnemia()
{
  SAFE_DELETE(m_ReductionFactor);
}

void SEAcuteAnemia::Clear()
{
  SEPatientAction::Clear();
  INVALIDATE_PROPERTY(m_ReductionFactor);
}

void SEAcuteAnemia::Copy(const SEAcuteAnemia& src, bool /*preserveState*/)
{
  //if(preserveState) // Cache any state before copy,
  PBPatientAction::Copy(src, *this);
  //if(preserveState) // Put back any state
}

bool SEAcuteAnemia::IsValid() const
{
  return SEPatientAction::IsValid() && HasReductionFactor();
}

bool SEAcuteAnemia::IsActive() const
{
  if (!SEPatientAction::IsActive())
    return false;
  return !m_ReductionFactor->IsZero();
}
void SEAcuteAnemia::Deactivate()
{
  SEPatientAction::Deactivate();
  Clear();//No stateful properties
}
void SEAcuteAnemia::Activate()
{
  SEPatientAction::Activate();
}

const SEScalar* SEAcuteAnemia::GetScalar(const std::string& name)
{
  if (name.compare("ReductionFactor") == 0)
    return &GetReductionFactor();
  return nullptr;
}

bool SEAcuteAnemia::HasReductionFactor() const
{
  return m_ReductionFactor==nullptr?false:m_ReductionFactor->IsValid();
}
SEScalar0To1& SEAcuteAnemia::GetReductionFactor()
{
  if(m_ReductionFactor==nullptr)
    m_ReductionFactor=new SEScalar0To1();
  return *m_ReductionFactor;
}
double SEAcuteAnemia::GetReductionFactor() const
{
  if (m_ReductionFactor == nullptr)
    return SEScalar::dNaN();
  return m_ReductionFactor->GetValue();
}