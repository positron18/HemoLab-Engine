/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
#include "cdm/patient/actions/SEPatientAction.h"
class SECardiovascularMechanics;

class CDM_DECL SECardiovascularMechanicsConfiguration : public SEPatientAction
{
  friend class PBPatientAction;//friend the serialization class
public:

  SECardiovascularMechanicsConfiguration(Logger* logger=nullptr);
  virtual ~SECardiovascularMechanicsConfiguration();

  static constexpr char const* Name = "Cardiovascular Mechanics Configuration";
  std::string GetName() const override { return Name; }

  void Clear() override;
  void Copy(const SECardiovascularMechanicsConfiguration& src, bool /*preserveState*/=false);

  const SEScalar* GetScalar(const std::string& name) override;

  bool IsValid() const override;
  bool IsActive() const override;
  void Deactivate() override;

  bool HasSettings() const;
  SECardiovascularMechanics& GetSettings();
  const SECardiovascularMechanics* GetSettings() const;

  virtual std::string GetSettingsFile() const;
  virtual void SetSettingsFile(const std::string& fileName);
  virtual bool HasSettingsFile() const;


  virtual eMergeType GetMergeType() const;
  virtual void SetMergeType(eMergeType m);

protected:
  eMergeType                  m_MergeType;
  std::string                 m_SettingsFile;
  SECardiovascularMechanics*  m_Settings;
};