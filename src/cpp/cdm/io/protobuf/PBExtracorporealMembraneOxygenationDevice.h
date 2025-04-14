/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
class SESubstanceManager;
CDM_BIND_DECL2(ExtracorporealMembraneOxygenationDevice)
CDM_BIND_DECL2(ExtracorporealMembraneOxygenationDeviceSettings)

class CDM_DECL PBExtracorporealMembraneOxygenationDevice
{
public:

  static void Load(const CDM_BIND::ExtracorporealMembraneOxygenationDeviceData& src, SEExtracorporealMembraneOxygenationDevice& dst, const SESubstanceManager& subMgr);
  static CDM_BIND::ExtracorporealMembraneOxygenationDeviceData* Unload(const SEExtracorporealMembraneOxygenationDevice& src);
  static void Serialize(const CDM_BIND::ExtracorporealMembraneOxygenationDeviceData& src, SEExtracorporealMembraneOxygenationDevice& dst, const SESubstanceManager& subMgr);
  static void Serialize(const SEExtracorporealMembraneOxygenationDevice& src, CDM_BIND::ExtracorporealMembraneOxygenationDeviceData& dst);

  static void Load(const CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData& src, SEExtracorporealMembraneOxygenationDeviceSettings& dst, const SESubstanceManager& subMgr);
  static CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData* Unload(const SEExtracorporealMembraneOxygenationDeviceSettings& src);
  static void Serialize(const CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData& src, SEExtracorporealMembraneOxygenationDeviceSettings& dst, const SESubstanceManager& subMgr);
  static void Serialize(const SEExtracorporealMembraneOxygenationDeviceSettings& src, CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData& dst);

  static bool SerializeToString(const SEExtracorporealMembraneOxygenationDeviceSettings& src, std::string& output, eSerializationFormat m);
  static bool SerializeToFile(const SEExtracorporealMembraneOxygenationDeviceSettings& src, const std::string& filename);
  static bool SerializeFromString(const std::string& src, SEExtracorporealMembraneOxygenationDeviceSettings& dst, eSerializationFormat m, const SESubstanceManager& subMgr);
  static bool SerializeFromFile(const std::string& filename, SEExtracorporealMembraneOxygenationDeviceSettings& dst, const SESubstanceManager& subMgr);

};