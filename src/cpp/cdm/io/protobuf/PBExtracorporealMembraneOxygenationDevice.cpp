/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
PUSH_PROTO_WARNINGS
#include "pulse/cdm/bind/ExtracorporealMembraneOxygenationDevice.pb.h"
POP_PROTO_WARNINGS
#include "cdm/io/protobuf/PBExtracorporealMembraneOxygenationDevice.h"
#include "cdm/io/protobuf/PBProperties.h"
#include "cdm/io/protobuf/PBUtils.h"
#include "cdm/system/equipment/extracorporeal_membrane_oxygenation_device/SEExtracorporealMembraneOxygenationDevice.h"
#include "cdm/substance/SESubstance.h"
#include "cdm/substance/SESubstanceCompound.h"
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
  if (src.has_bagvolume())
    PBProperty::Load(src.bagvolume(), dst.GetBagVolume());
  if (src.has_bloodflow())
    PBProperty::Load(src.bloodflow(), dst.GetBloodFlow());
  if (src.has_drainagepressure())
    PBProperty::Load(src.drainagepressure(), dst.GetDrainagePressure());
  if (src.has_hemoglobinconcentration())
    PBProperty::Load(src.hemoglobinconcentration(), dst.GetHemoglobinConcentration());
  if (src.has_hydraulictransmembranepressuregradient())
    PBProperty::Load(src.hydraulictransmembranepressuregradient(), dst.GetHydraulicTransmembranePressureGradient());
  if (src.has_inletoxygensaturation())
    PBProperty::Load(src.inletoxygensaturation(), dst.GetInletOxygenSaturation());
  if (src.has_inletpressure())
    PBProperty::Load(src.inletpressure(), dst.GetInletPressure());
  if (src.has_membranelungoxygencontribution())
    PBProperty::Load(src.membranelungoxygencontribution(), dst.GetMembraneLungOxygenContribution());
  if (src.has_membranelungcarbondioxidecontribution())
    PBProperty::Load(src.membranelungcarbondioxidecontribution(), dst.GetMembraneLungCarbonDioxideContribution());
  if (src.has_outletoxygensaturation())
    PBProperty::Load(src.outletoxygensaturation(), dst.GetOutletOxygenSaturation());
  if (src.has_outletpressure())
    PBProperty::Load(src.outletpressure(), dst.GetOutletPressure());
  if (src.has_sweepgasflow())
    PBProperty::Load(src.sweepgasflow(), dst.GetSweepGasFlow());
  if (src.has_transmembranepressuregradient())
    PBProperty::Load(src.transmembranepressuregradient(), dst.GetTransmembranePressureGradient());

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
  if (src.HasBagVolume())
    dst.set_allocated_bagvolume(PBProperty::Unload(*src.m_BagVolume));
  if (src.HasBloodFlow())
    dst.set_allocated_bloodflow(PBProperty::Unload(*src.m_BloodFlow));
  if (src.HasDrainagePressure())
    dst.set_allocated_drainagepressure(PBProperty::Unload(*src.m_DrainagePressure));
  if (src.HasHemoglobinConcentration())
    dst.set_allocated_hemoglobinconcentration(PBProperty::Unload(*src.m_HemoglobinConcentration));
  if (src.HasHydraulicTransmembranePressureGradient())
    dst.set_allocated_hydraulictransmembranepressuregradient(PBProperty::Unload(*src.m_HydraulicTransmembranePressureGradient));
  if (src.HasInletOxygenSaturation())
    dst.set_allocated_inletoxygensaturation(PBProperty::Unload(*src.m_InletOxygenSaturation));
  if (src.HasInletPressure())
    dst.set_allocated_inletpressure(PBProperty::Unload(*src.m_InletPressure));
  if (src.HasMembraneLungOxygenContribution())
    dst.set_allocated_membranelungoxygencontribution(PBProperty::Unload(*src.m_MembraneLungOxygenContribution));
  if (src.HasMembraneLungCarbonDioxideContribution())
    dst.set_allocated_membranelungcarbondioxidecontribution(PBProperty::Unload(*src.m_MembraneLungCarbonDioxideContribution));
  if (src.HasOutletOxygenSaturation())
    dst.set_allocated_outletoxygensaturation(PBProperty::Unload(*src.m_OutletOxygenSaturation));
  if (src.HasOutletPressure())
    dst.set_allocated_outletpressure(PBProperty::Unload(*src.m_OutletPressure));
  if (src.HasSweepGasFlow())
    dst.set_allocated_sweepgasflow(PBProperty::Unload(*src.m_SweepGasFlow));
  if (src.HasTransmembranePressureGradient())
    dst.set_allocated_transmembranepressuregradient(PBProperty::Unload(*src.m_TransmembranePressureGradient));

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
  // Locations
  if (src.inletlocation() != CDM_BIND::NullCannulationLocation)
    dst.SetInletLocation((eExtracorporealMembraneOxygenationDevice_CannulationLocation)src.inletlocation());
  if (src.outletlocation() != CDM_BIND::NullCannulationLocation)
    dst.SetOutletLocation((eExtracorporealMembraneOxygenationDevice_CannulationLocation)src.outletlocation());

  // Pump
  if (src.has_pumpflow())
    PBProperty::Load(src.pumpflow(), dst.GetPumpFlow());

  // Oxygenator Rates
  if (src.has_carbondioxiderate())
    PBProperty::Load(src.carbondioxiderate(), dst.GetCarbonDioxideRate());
  if (src.has_oxygenrate())
    PBProperty::Load(src.oxygenrate(), dst.GetOxygenRate());

  // Oxygenator Diffusion
  if (src.has_carbondioxidemembranediffusingcapacity())
    PBProperty::Load(src.carbondioxidemembranediffusingcapacity(), dst.GetCarbonDioxideMembraneDiffusingCapacity());
  if (src.has_fractionofsweepgasoxygen())
    PBProperty::Load(src.fractionofsweepgasoxygen(), dst.GetFractionOfSweepGasOxygen());
  if (src.has_oxygenmembranediffusingcapacity())
    PBProperty::Load(src.oxygenmembranediffusingcapacity(), dst.GetOxygenMembraneDiffusingCapacity());
  if (src.has_sweepgaspressure())
    PBProperty::Load(src.sweepgaspressure(), dst.GetSweepGasPressure());
  if (src.has_sweepgasflow())
    PBProperty::Load(src.sweepgasflow(), dst.GetSweepGasFlow());

  // Fluid Administration
  if (!src.bagcompound().empty())
  {
    const SESubstanceCompound* c = subMgr.GetCompound(src.bagcompound());
    if (c != nullptr)
      dst.SetBagCompound(*c);
    else
      dst.Error("Unknown compound requsted for ECMO " + src.bagcompound());
  }
  if (src.has_bagvolume())
    PBProperty::Load(src.bagvolume(), dst.GetBagVolume());
  if (src.has_infuserrate())
    PBProperty::Load(src.infuserrate(), dst.GetInfuserRate());

  // Volumes
  if (src.has_drainagecannulavolume())
    PBProperty::Load(src.drainagecannulavolume(), dst.GetDrainageCannulaVolume());
  if (src.has_drainagelimbvolume())
    PBProperty::Load(src.drainagelimbvolume(), dst.GetDrainageLimbVolume());
  if (src.has_infuservolume())
    PBProperty::Load(src.infuservolume(), dst.GetInfuserVolume());
  if (src.has_inletprobevolume())
    PBProperty::Load(src.inletprobevolume(), dst.GetInletProbeVolume());
  if (src.has_outletprobevolume())
    PBProperty::Load(src.outletprobevolume(), dst.GetOutletProbeVolume());
  if (src.has_oxygenatorliquidvolume())
    PBProperty::Load(src.oxygenatorliquidvolume(), dst.GetOxygenatorLiquidVolume());
  if (src.has_pumpvolume())
    PBProperty::Load(src.pumpvolume(), dst.GetPumpVolume());
  if (src.has_returncannulavolume())
    PBProperty::Load(src.returncannulavolume(), dst.GetReturnCannulaVolume());
  if (src.has_returnlimbvolume())
    PBProperty::Load(src.returnlimbvolume(), dst.GetReturnLimbVolume());

  // Gas Volumes
  if (src.has_oxygenatorgasvolume())
    PBProperty::Load(src.oxygenatorgasvolume(), dst.GetOxygenatorGasVolume());

  // Resistances
  if (src.has_drainagecannularesistance())
    PBProperty::Load(src.drainagecannularesistance(), dst.GetDrainageCannulaResistance());
  if (src.has_drainagelimbresistance())
    PBProperty::Load(src.drainagelimbresistance(), dst.GetDrainageLimbResistance());
  if (src.has_oxygenatorresistance())
    PBProperty::Load(src.oxygenatorresistance(), dst.GetOxygenatorResistance());
  if (src.has_returncannularesistance())
    PBProperty::Load(src.returncannularesistance(), dst.GetReturnCannulaResistance());
  if (src.has_returnlimbresistance())
    PBProperty::Load(src.returnlimbresistance(), dst.GetReturnLimbResistance());
}

CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData* PBExtracorporealMembraneOxygenationDevice::Unload(const SEExtracorporealMembraneOxygenationDeviceSettings& src)
{
  CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData* dst = new CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData();
  PBExtracorporealMembraneOxygenationDevice::Serialize(src, *dst);
  return dst;
}

void PBExtracorporealMembraneOxygenationDevice::Serialize(const SEExtracorporealMembraneOxygenationDeviceSettings& src, CDM_BIND::ExtracorporealMembraneOxygenationDeviceSettingsData& dst)
{
  // Locations
  dst.set_inletlocation((CDM_BIND::eExtracorporealMembraneOxygenationDeviceCannulationLocation)src.GetInletLocation());
  dst.set_outletlocation((CDM_BIND::eExtracorporealMembraneOxygenationDeviceCannulationLocation)src.GetOutletLocation());

  // Pump
  if (src.HasPumpFlow())
    dst.set_allocated_pumpflow(PBProperty::Unload(*src.m_PumpFlow));

  // Oxygenator Rates
  if (src.HasCarbonDioxideRate())
    dst.set_allocated_carbondioxiderate(PBProperty::Unload(*src.m_CarbonDioxideRate));
  if (src.HasOxygenRate())
    dst.set_allocated_oxygenrate(PBProperty::Unload(*src.m_OxygenRate));

  // Oxygenator Diffusing Parameters
  if (src.HasCarbonDioxideMembraneDiffusingCapacity())
    dst.set_allocated_carbondioxidemembranediffusingcapacity(PBProperty::Unload(*src.m_CarbonDioxideMembraneDiffusingCapacity));
  if (src.HasFractionOfSweepGasOxygen())
    dst.set_allocated_fractionofsweepgasoxygen(PBProperty::Unload(*src.m_FractionOfSweepGasOxygen));
  if (src.HasOxygenMembraneDiffusingCapacity())
    dst.set_allocated_oxygenmembranediffusingcapacity(PBProperty::Unload(*src.m_OxygenMembraneDiffusingCapacity));
  if (src.HasSweepGasPressure())
    dst.set_allocated_sweepgaspressure(PBProperty::Unload(*src.m_SweepGasPressure));
  if (src.HasSweepGasFlow())
    dst.set_allocated_sweepgasflow(PBProperty::Unload(*src.m_SweepGasFlow));

  // Fluid Administration
  if (src.HasBagCompound())
    dst.set_bagcompound(src.GetBagCompound()->GetName());
  if (src.HasBagVolume())
    dst.set_allocated_bagvolume(PBProperty::Unload(*src.m_BagVolume));
  if (src.HasInfuserRate())
    dst.set_allocated_infuserrate(PBProperty::Unload(*src.m_InfuserRate));

  // Volumes
  if (src.HasDrainageCannulaVolume())
    dst.set_allocated_drainagecannulavolume(PBProperty::Unload(*src.m_DrainageCannulaVolume));
  if (src.HasDrainageLimbVolume())
    dst.set_allocated_drainagelimbvolume(PBProperty::Unload(*src.m_DrainageLimbVolume));
  if (src.HasInfuserVolume())
    dst.set_allocated_infuservolume(PBProperty::Unload(*src.m_InfuserVolume));
  if (src.HasInletProbeVolume())
    dst.set_allocated_inletprobevolume(PBProperty::Unload(*src.m_InletProbeVolume));
  if (src.HasOutletProbeVolume())
    dst.set_allocated_outletprobevolume(PBProperty::Unload(*src.m_OutletProbeVolume));
  if (src.HasOxygenatorLiquidVolume())
    dst.set_allocated_oxygenatorliquidvolume(PBProperty::Unload(*src.m_OxygenatorLiquidVolume));
  if (src.HasPumpVolume())
    dst.set_allocated_pumpvolume(PBProperty::Unload(*src.m_PumpVolume));
  if (src.HasReturnCannulaVolume())
    dst.set_allocated_returncannulavolume(PBProperty::Unload(*src.m_ReturnCannulaVolume));
  if (src.HasReturnLimbVolume())
    dst.set_allocated_returnlimbvolume(PBProperty::Unload(*src.m_ReturnLimbVolume));

  // Gas Volumes
  if (src.HasOxygenatorGasVolume())
    dst.set_allocated_oxygenatorgasvolume(PBProperty::Unload(*src.m_OxygenatorGasVolume));

  // Resistances
  if (src.HasDrainageCannulaResistance())
    dst.set_allocated_drainagecannularesistance(PBProperty::Unload(*src.m_DrainageCannulaResistance));
  if (src.HasDrainageLimbResistance())
    dst.set_allocated_drainagelimbresistance(PBProperty::Unload(*src.m_DrainageLimbResistance));
  if (src.HasOxygenatorResistance())
    dst.set_allocated_oxygenatorresistance(PBProperty::Unload(*src.m_OxygenatorResistance));
  if (src.HasReturnCannulaResistance())
    dst.set_allocated_returncannularesistance(PBProperty::Unload(*src.m_ReturnCannulaResistance));
  if (src.HasReturnLimbResistance())
    dst.set_allocated_returnlimbresistance(PBProperty::Unload(*src.m_ReturnLimbResistance));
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
