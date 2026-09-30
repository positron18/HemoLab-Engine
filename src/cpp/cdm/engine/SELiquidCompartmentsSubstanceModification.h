/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "cdm/engine/SEAction.h"
#include "cdm/properties/SEScalarMass.h"

class CDM_DECL SELiquidCompartmentsSubstanceModification : public SEAction
{
  friend class PBAction;//friend the serialization class
public:

  struct Modifier
  {
    std::string  Compartment;
    std::string  Substance;

    SEScalarMass MassIncrement;

    bool IsValid() const;
  };

  SELiquidCompartmentsSubstanceModification(Logger* logger = nullptr);
  virtual ~SELiquidCompartmentsSubstanceModification();

  static constexpr char const* Name = "LiquidCompartmentsSubstanceModification";
  std::string GetName() const override{ return Name; }

  void Clear() override; //clear memory
  virtual void Copy(const SELiquidCompartmentsSubstanceModification& src);

  bool IsValid() const override;

  virtual bool HasModifier() const;
  virtual Modifier& GetModifier(const std::string& cmpt, const std::string& sub);
  virtual const std::vector<Modifier*>& GetModifiers() const { return m_Modifiers; }

  const SEScalar* GetScalar(const std::string& name) override;

protected:
  std::vector<Modifier*> m_Modifiers;
};