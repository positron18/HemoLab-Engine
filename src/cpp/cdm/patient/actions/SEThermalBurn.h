/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "cdm/patient/actions/SEPatientAction.h"

// Keep enums in sync with appropriate schema/cdm/PatientActions.proto file !!
enum class eThermalBurn_Compartment
{
  None = 0,
  Head = 1,
  Neck = 2,
  AnteriorTrunk = 3,
  PosteriorTrunk = 4,
  RightUpperArm = 5,
  LeftUpperArm = 6,
  RightLowerArm = 7,
  LeftLowerArm = 8,
  RightHand = 9,
  LeftHand = 10,
  RightButtock = 11,
  LeftButtock = 12,
  Genitalia = 13,
  RightThigh = 14,
  LeftThigh = 15,
  RightLeg = 16,
  LeftLeg = 17,
  RightFoot = 18,
  LeftFoot = 19
};
extern CDM_DECL const std::string& eThermalBurn_Compartment_Name(eThermalBurn_Compartment c);
extern CDM_DECL eThermalBurn_Compartment eThermalBurn_Compartment_Parse(const std::string& s);

class SEScalar0To1;
class SEScalarArea;

/** @brief Represents a single burn wound at a specific body surface location. */
class CDM_DECL SEBurnWound
{
  friend class PBPatientAction;
public:
  SEBurnWound();
  virtual ~SEBurnWound();

  virtual void Clear();
  virtual bool IsValid() const;

  virtual bool HasSurfaceAreaFraction() const;
  virtual SEScalar0To1& GetSurfaceAreaFraction();
  virtual double GetSurfaceAreaFraction() const;

  virtual bool HasSurfaceArea() const;
  virtual SEScalarArea& GetSurfaceArea();
  virtual double GetSurfaceArea(const AreaUnit& unit) const;

  virtual bool HasSeverity() const;
  virtual SEScalar0To1& GetSeverity();
  virtual double GetSeverity() const;

protected:
  SEScalar0To1*  m_SurfaceAreaFraction;
  SEScalarArea*  m_SurfaceArea;
  SEScalar0To1*  m_Severity;
};

using BurnWoundMap = std::map<eThermalBurn_Compartment, SEBurnWound*>;

class CDM_DECL SEThermalBurn : public SEPatientAction
{
  friend class PBPatientAction;
public:

  SEThermalBurn(Logger* logger=nullptr);
  virtual ~SEThermalBurn();

  static constexpr char const* Name = "Thermal Burn";
  std::string GetName() const override { return Name; }

  void Clear() override;
  void Copy(const SEThermalBurn& src, bool preserveState=false);

  const SEScalar* GetScalar(const std::string& name) override;

  bool IsValid() const override;
  bool IsActive() const override;
  void Activate() override;
  void Deactivate() override;

  virtual bool HasWound() const;
  virtual BurnWoundMap& GetWounds();
  virtual const BurnWoundMap& GetWounds() const;
  virtual bool HasWound(eThermalBurn_Compartment cmpt) const;
  virtual SEBurnWound& GetWound(eThermalBurn_Compartment cmpt);
  virtual const SEBurnWound* GetWound(eThermalBurn_Compartment cmpt) const;

  virtual bool HasTotalBodySurfaceArea() const;
  virtual SEScalar0To1& GetTotalBodySurfaceArea();
  virtual double GetTotalBodySurfaceArea() const;

  virtual bool HasTotalWeightedSeverity() const;
  virtual SEScalar0To1& GetTotalWeightedSeverity();
  virtual double GetTotalWeightedSeverity() const;

protected:
  BurnWoundMap   m_Wounds;
  SEScalar0To1*  m_TotalBodySurfaceArea;
  SEScalar0To1*  m_TotalWeightedSeverity;
};
