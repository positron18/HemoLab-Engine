/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "cdm/properties/SEFunction.h"

class CDM_DECL SEHistogram : public SEFunction
{
  friend class PBProperty;//friend the serialization class
public:

  SEHistogram();
  virtual ~SEHistogram();

  void                          Copy(const SEHistogram& s);// Copies, even if not valid
  bool                          Set(const SEHistogram& s); // Returns false if is not invalid (does not copy)

  bool                          IsValid() const override;

  virtual size_t                NumberOfBins() const;
  virtual size_t                NumberOfBoundaries() const;
};