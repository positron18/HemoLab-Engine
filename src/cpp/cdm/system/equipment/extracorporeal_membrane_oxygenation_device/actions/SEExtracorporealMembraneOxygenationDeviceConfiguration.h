/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
#pragma once
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/actions/SEExtracorporealMembraneOxygenationDeviceAction.h"
class SEExtracorporealMembraneOxygenationDeviceSettings;
class SESubstanceManager;

class CDM_DECL SEExtracorporealMembraneOxygenationDeviceConfiguration : public SEExtracorporealMembraneOxygenationDeviceAction
{
  friend class PBEquipmentAction;//friend the serialization class
public:

  SEExtracorporealMembraneOxygenationDeviceConfiguration(Logger* logger=nullptr);
  virtual ~SEExtracorporealMembraneOxygenationDeviceConfiguration();

  static constexpr char const* Name = "Configuration";
  std::string GetName() const override { return Name; }

  void Clear() override;
  virtual void Copy(const SEExtracorporealMembraneOxygenationDeviceConfiguration& src, const SESubstanceManager& subMgr, bool /*preserveState*/ = false);

  bool IsValid() const override;
  bool IsActive() const override;
  void Deactivate() override;

  bool HasSettings() const;
  SEExtracorporealMembraneOxygenationDeviceSettings& GetSettings();
  const SEExtracorporealMembraneOxygenationDeviceSettings* GetSettings() const;

  virtual std::string GetSettingsFile() const;
  virtual void SetSettingsFile(const std::string& fileName);
  virtual bool HasSettingsFile() const;

  virtual eMergeType GetMergeType() const;
  virtual void SetMergeType(eMergeType m);

  const SEScalar* GetScalar(const std::string& name) override;

protected:

  std::string                                        m_SettingsFile;
  SEExtracorporealMembraneOxygenationDeviceSettings* m_Settings;
  eMergeType                                         m_MergeType;
};