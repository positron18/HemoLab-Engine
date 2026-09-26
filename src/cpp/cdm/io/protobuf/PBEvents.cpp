/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
PUSH_PROTO_WARNINGS
#include "pulse/cdm/bind/Events.pb.h"
POP_PROTO_WARNINGS
#include "cdm/io/protobuf/PBEvents.h"
#include "cdm/io/protobuf/PBProperties.h"
#include "cdm/io/protobuf/PBUtils.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/utils/FileUtils.h"

const std::string& eEvent_Name(eEvent m)
{
  return CDM_BIND::eEvent_Name((CDM_BIND::eEvent)m);
}

void PBEvents::Load(const CDM_BIND::EventChangeListData& src, SEEventManager& dst)
{
  dst.Clear();
  PBEvents::Serialize(src, dst.m_Events);
}
void PBEvents::Serialize(const CDM_BIND::EventChangeListData& src, std::vector<SEEventChange>& dst)
{
  for (int i = 0; i < src.eventchange_size(); i++)
  {
    auto& ec = src.eventchange()[i];
    dst.push_back(SEEventChange((eEvent)ec.event(), ec.active(), ec.duration_s()));
  }
}
bool PBEvents::SerializeFromString(const std::string& src, std::vector<SEEventChange>& dst, eSerializationFormat m, Logger* logger)
{
  CDM_BIND::EventChangeListData data;
  if (!PBUtils::SerializeFromString(src, data, m, logger))
    return false;
  Serialize(data, dst);
  return true;
}

CDM_BIND::EventChangeListData* PBEvents::Unload(const SEEventManager& src, bool active_only)
{
  CDM_BIND::EventChangeListData* dst = new CDM_BIND::EventChangeListData();
  if (active_only)
  {
    std::vector<SEEventChange> tmp;
    src.GetActiveEvents(tmp);
    Serialize(tmp, *dst);
  }
  else
  {
    Serialize(src.m_Events, *dst);
  }
  return dst;
}
void PBEvents::Serialize(const std::vector<SEEventChange>& src, CDM_BIND::EventChangeListData& dst)
{
  for (const SEEventChange& ec : src)
  {
    CDM_BIND::EventChangeData* ecData = dst.add_eventchange();
    ecData->set_event((CDM_BIND::eEvent)ec.GetEvent());
    ecData->set_active(ec.GetActive());
    ecData->set_duration_s(ec.GetDuration_s());
  }
}
bool PBEvents::SerializeToString(const std::vector<SEEventChange>& src, std::string& dst, eSerializationFormat m, Logger* logger)
{
  CDM_BIND::EventChangeListData data;
  Serialize(src, data);
  if (!PBUtils::SerializeToString(data, dst, m, logger))
    return false;
  return true;
}
