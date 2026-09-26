/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "SESubstanceAerosolization.h"
#include "SESubstanceConcentration.h"

class CDM_DECL SESubstanceAerosol : public SESubstanceAerosolization
{
  friend class PBSubstance;//friend the serialization class
  friend SEEnvironmentalConditions;// So it can add substances to the manager
public:

  SESubstanceAerosol(Logger* logger);
  virtual ~SESubstanceAerosol();

  void Clear() override;
  bool IsValid() const override;

  const SEScalar* GetScalar(const std::string& name) override;

  void Zero() override;

  void SetSubstanceName(const std::string& name) { m_SubstanceName = name; }
  std::string GetSubstanceName() const { return m_SubstanceName; }

  virtual bool HasConcentration() const;
  virtual SEScalarMassPerVolume& GetConcentration();
  virtual const SEScalarMassPerVolume* GetConcentration() const;
  virtual double GetConcentration(const MassPerVolumeUnit& unit) const;

protected:
  std::string            m_SubstanceName;
  SEScalarMassPerVolume* m_Concentration;
};