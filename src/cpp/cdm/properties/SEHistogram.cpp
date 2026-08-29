/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
#include "cdm/properties/SEHistogram.h"
#include "cdm/properties/SEScalar.h"
#include <numeric>

SEHistogram::SEHistogram() : SEFunction()
{

}

SEHistogram::~SEHistogram()
{
 
}

void SEHistogram::Copy(const SEHistogram& s)
{
  SEFunction::Copy(s);
}

bool SEHistogram::Set(const SEHistogram& s)
{
  if (!s.IsValid())
    return false;
  Copy(s);
  return true;
}

bool SEHistogram::IsValid() const
{
  if (m_Dependent.size() == 0 && m_Independent.size() == 0)
    return false;

  if (m_Dependent.size() == 1 && m_Independent.size() == 1)
    return true; // This short form is supported, it means everything is in 1 bin

  if (m_Dependent.size() + 1 != m_Independent.size())
  {
    std::cerr << "Histogram: Size mismatch between boundaries and bins." << std::endl;//todo make properties have a logger
    return false;
  }

  double binned = std::accumulate(m_Dependent.begin(), m_Dependent.end(), 0.);
  if (!SEScalar::IsValue(1, binned))
  {
    std::cerr << "Particle distribution histogram: Failed to correct a distribution error. Check distribution histogram." << std::endl; // todo properties need a logger
    return false;
  }
  return true;
}

size_t SEHistogram::NumberOfBins() const
{
  if(IsValid())
    return m_Dependent.size();
  return 0;
}

size_t SEHistogram::NumberOfBoundaries() const
{
  if (IsValid())
    return m_Independent.size();
  return 0;
}
