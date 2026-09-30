/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "cdm/properties/SEProperty.h"

class CDM_DECL SEFunction : public SEProperty
{
  friend class PBProperty;//friend the serialization class
public:

  SEFunction();
  virtual ~SEFunction();

  virtual void Clear(); //clear memory
  void Copy(const SEFunction& src);

  bool                          IsValid() const override;
  void                          Invalidate() override;

  virtual size_t                Length() const;
  
  double                        GetDependentValue(size_t index) const;
  std::vector<double>&          GetDependent();      
  const std::vector<double>&    GetDependent() const;

  double                        GetIndependentValue(size_t index) const;
  std::vector<double>&          GetIndependent();
  const std::vector<double>&    GetIndependent() const;
  
  bool WriteCSVFile(const std::string& filename) const;

protected:

  std::vector<double> m_Dependent;
  std::vector<double> m_Independent;
};