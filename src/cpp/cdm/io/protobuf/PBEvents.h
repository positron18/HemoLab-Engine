/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#pragma once
class SEEventManager;
class SEEventChange;
CDM_BIND_DECL(EventChangeListData)

class CDM_DECL PBEvents
{
public:

  static void Load(const CDM_BIND::EventChangeListData& src, SEEventManager& dst);
  static void Serialize(const CDM_BIND::EventChangeListData& src, std::vector<SEEventChange>& dst);
  static bool SerializeFromString(const std::string& src, std::vector<SEEventChange>& dst, eSerializationFormat m, Logger* logger);
  
  static CDM_BIND::EventChangeListData* Unload(const SEEventManager& src, bool active_only=false);
  static void Serialize(const std::vector<SEEventChange>& src, CDM_BIND::EventChangeListData& dst);
  static bool SerializeToString(const std::vector<SEEventChange>& src, std::string& dst, eSerializationFormat m, Logger* logger);
};