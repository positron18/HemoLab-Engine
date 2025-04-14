/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
PUSH_PROTO_WARNINGS
#include "pulse/cdm/bind/ExtracorporealMembraneOxygenationDevice.pb.h"
POP_PROTO_WARNINGS
#include "cdm/io/protobuf/PBExtracorporealMembraneOxygenationDevice.h"
#include "cdm/io/protobuf/PBSubstance.h"
#include "cdm/io/protobuf/PBProperties.h"
#include "cdm/io/protobuf/PBUtils.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/SEExtracorporealMembraneOxygenationDevice.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/substance/SESubstanceCompound.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/utils/FileUtils.h"

const std::string& eExtracorporealMembraneOxygenationDevice_CannulationLocation_Name(eExtracorporealMembraneOxygenationDevice_CannulationLocation m)
{
  return CDM_BIND::eExtracorporealMembraneOxygenationDeviceCannulationLocation_Name((CDM_BIND::eExtracorporealMembraneOxygenationDeviceCannulationLocation)m);
}


void PBExtracorporealMembraneOxygenationDevice::Load(const CDM_BIND::ExtracorporealMembraneOxygenationDeviceData& src, SEExtracorporealMembraneOxygenationDevice& dst, const SESubstanceManager& subMgr)
{
  dst.Clear();
  PBExtracorporealMembraneOxygenationDevice::Serialize(src, dst, subMgr);
  dst.StateChange();
}
void PBExtracorporealMembraneOxygenationDevice::Serialize(const CDM_BIND::ExtracorporealMembraneOxygenationDeviceData& src, SEExtracorporealMembraneOxygenationDevice& dst, const SESubstanceManager& subMgr)
{
  if (src.has_settings())
    PBExtracorporealMembraneOxygenationDevice::Load(src.settings(), dst.GetSettings(), subMgr);
}
CDM_BIND::ExtracorporealMembraneOxygenationDeviceData* PBExtracorporealMembraneOxygenationDevice::Unload(const SEExtracorporealMembraneOxygenationDevice& src)
{
  CDM_BIND::ExtracorporealMembraneOxygenationDeviceData* dst = new CDM_BIND::ExtracorporealMembraneOxygenationDeviceData();
  PBExtracorporealMembraneOxygenationDevice::Serialize(src, *dst);
  return dst;
}
void PBExtracorporealMembraneOxygenationDevice::Serialize(const SEExtracorporealMembraneOxygenationDevice& src, CDM_BIND::ExtracorporealMembraneOxygenationDeviceData& dst)
{
  if (src.HasSettings())
    dst.set_allocated_settings(PBExtracorporealMembraneOxygenationDevice::Unload(*src.m_Settings));
}

void PBExtracorporealMembraneOxygenationDevice::Load(const CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData& src, SEExtracorporealMembraneOxygenationDeviceSettings& dst, const SESubstanceManager& subMgr)
{
  dst.Clear();
  PBExtracorporealMembraneOxygenationDevice::Serialize(src, dst, subMgr);
}
void PBExtracorporealMembraneOxygenationDevice::Serialize(const CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData& src, SEExtracorporealMembraneOxygenationDeviceSettings& dst, const SESubstanceManager& subMgr)
{
  if (src.inflowlocation() != CDM_BIND::eExtracorporealMembraneOxygenationDeviceCannulationLocation::NullCannulationLocation)
    dst.SetInflowLocation((eExtracorporealMembraneOxygenationDevice_CannulationLocation)src.inflowlocation());
  if (src.outflowlocation() != CDM_BIND::eExtracorporealMembraneOxygenationDeviceCannulationLocation::NullCannulationLocation)
    dst.SetOutflowLocation((eExtracorporealMembraneOxygenationDevice_CannulationLocation)src.outflowlocation());

  if (src.has_oxygenatorvolume())
    PBProperty::Load(src.oxygenatorvolume(), dst.GetOxygenatorVolume());
  if (src.has_transfusionflow())
    PBProperty::Load(src.transfusionflow(), dst.GetTransfusionFlow());

  if (!src.substancecompound().empty())
  {
    const SESubstanceCompound* c = subMgr.GetCompound(src.substancecompound());
    if (c != nullptr)
      dst.SetSubstanceCompound(*c);
    else
      dst.Error("Unknown compound requsted for ExtracorporealMembraneOxygenationDevice " + src.substancecompound());
  }

  const SESubstance* substance;
  for (int i = 0; i < src.substanceconcentrations_size(); i++)
  {
    const CDM_BIND::SubstanceConcentrationData& cData = src.substanceconcentrations(i);
    substance = subMgr.GetSubstance(cData.name());
    if (substance == nullptr)
    {
      /// \fatal Could not load find substance compound component for specified substance
      dst.Fatal("Could not load find substance component : " + cData.name());
      continue;
    }
    SESubstanceConcentration& sc = dst.GetSubstanceConcentration(*substance);
    PBSubstance::Load(cData, sc);
  }
}

CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData* PBExtracorporealMembraneOxygenationDevice::Unload(const SEExtracorporealMembraneOxygenationDeviceSettings& src)
{
  CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData* dst = new CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData();
  PBExtracorporealMembraneOxygenationDevice::Serialize(src, *dst);
  return dst;
}
void PBExtracorporealMembraneOxygenationDevice::Serialize(const SEExtracorporealMembraneOxygenationDeviceSettings& src, CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData& dst)
{
  dst.set_inflowlocation((CDM_BIND::eExtracorporealMembraneOxygenationDeviceCannulationLocation)src.GetInflowLocation());
  dst.set_outflowlocation((CDM_BIND::eExtracorporealMembraneOxygenationDeviceCannulationLocation)src.GetOutflowLocation());

  if (src.HasOxygenatorVolume())
    dst.set_allocated_oxygenatorvolume(PBProperty::Unload(*src.m_OxygenatorVolume));
  if (src.HasTransfusionFlow())
    dst.set_allocated_transfusionflow(PBProperty::Unload(*src.m_TransfusionFlow));

  if(src.HasSubstanceCompound())
    dst.set_substancecompound(src.GetSubstanceCompound()->GetName());

  for (SESubstanceConcentration* sc : src.m_SubstanceConcentrations)
  {
    CDM_BIND::SubstanceConcentrationData* scData =
      dst.add_substanceconcentrations();
    PBSubstance::Serialize(*sc, *scData);
  }
}

bool PBExtracorporealMembraneOxygenationDevice::SerializeToString(const SEExtracorporealMembraneOxygenationDeviceSettings& src, std::string& output, eSerializationFormat m)
{
  CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData data;
  PBExtracorporealMembraneOxygenationDevice::Serialize(src, data);
  return PBUtils::SerializeToString(data, output, m, src.GetLogger());
}
bool PBExtracorporealMembraneOxygenationDevice::SerializeToFile(const SEExtracorporealMembraneOxygenationDeviceSettings& src, const std::string& filename)
{
  CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData data;
  PBExtracorporealMembraneOxygenationDevice::Serialize(src, data);
  return PBUtils::SerializeToFile(data, filename, src.GetLogger());
}

bool PBExtracorporealMembraneOxygenationDevice::SerializeFromString(const std::string& src, SEExtracorporealMembraneOxygenationDeviceSettings& dst, eSerializationFormat m, const SESubstanceManager& subMgr)
{
  CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData data;
  if (!PBUtils::SerializeFromString(src, data, m, dst.GetLogger()))
    return false;
  PBExtracorporealMembraneOxygenationDevice::Load(data, dst, subMgr);
  return true;
}
bool PBExtracorporealMembraneOxygenationDevice::SerializeFromFile(const std::string& filename, SEExtracorporealMembraneOxygenationDeviceSettings& dst, const SESubstanceManager& subMgr)
{
  CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData data;
  if (!PBUtils::SerializeFromFile(filename, data, dst.GetLogger()))
    return false;
  PBExtracorporealMembraneOxygenationDevice::Load(data, dst, subMgr);
  return true;
}
