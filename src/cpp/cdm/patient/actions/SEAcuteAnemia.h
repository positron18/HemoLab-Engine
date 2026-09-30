/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "cdm/patient/actions/SEPatientAction.h"

class CDM_DECL SEAcuteAnemia : public SEPatientAction
{
  friend class PBPatientAction;//friend the serialization class
public:

  SEAcuteAnemia(Logger* logger=nullptr);
  virtual ~SEAcuteAnemia();

  static constexpr char const* Name = "Acute Anemia";
  std::string GetName() const override { return Name; }

  void Clear() override;
  void Copy(const SEAcuteAnemia& src, bool /*preserveState*/=false);

  const SEScalar* GetScalar(const std::string& name) override;

  bool IsValid() const override;
  bool IsActive() const override;
  void Activate() override;
  void Deactivate() override;

  virtual bool HasReductionFactor() const;
  virtual SEScalar0To1& GetReductionFactor();
  virtual double GetReductionFactor() const;

protected:
  SEScalar0To1*           m_ReductionFactor;
};