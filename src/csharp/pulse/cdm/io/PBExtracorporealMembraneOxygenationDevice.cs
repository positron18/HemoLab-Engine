/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

namespace Pulse.CDM
{
  static class eExtracorporealMembraneOxygenationDevice
  {
    public static string CannulationLocation_Name(this eExtracorporealMembraneOxygenationDevice_CannulationLocation w)
    {
      return ((pulse.cdm.bind.eExtracorporealMembraneOxygenationDeviceCannulationLocation)(int)w).ToString();
    }
  }
  public class PBExtracorporealMembraneOxygenationDevice
  {
    public static void Load(pulse.cdm.bind.ExtracorporealMembraneOxygenationDeviceSettingsData src, SEExtracorporealMembraneOxygenationDeviceSettings dst)
    {
      Serialize(src, dst);
    }

    public static void Serialize(pulse.cdm.bind.ExtracorporealMembraneOxygenationDeviceSettingsData src, SEExtracorporealMembraneOxygenationDeviceSettings dst)
    {
      dst.Clear();
      
      // Locations
      dst.SetInletLocation((eExtracorporealMembraneOxygenationDevice_CannulationLocation)src.InletLocation);
      dst.SetOutletLocation((eExtracorporealMembraneOxygenationDevice_CannulationLocation)src.OutletLocation);

      // Pump
      if (src.PumpFlow != null)
        PBProperty.Load(src.PumpFlow, dst.GetPumpFlow());

      // Oxygenator Rates
      if (src.CarbonDioxideRate != null)
        PBProperty.Load(src.CarbonDioxideRate, dst.GetCarbonDioxideRate());
      if (src.OxygenRate != null)
        PBProperty.Load(src.OxygenRate, dst.GetOxygenRate());

      // Oxygenator Diffusing Parameters
      if (src.CarbonDioxideMembraneDiffusingCapacity != null)
        PBProperty.Load(src.CarbonDioxideMembraneDiffusingCapacity, dst.GetCarbonDioxideMembraneDiffusingCapacity());
      if (src.FractionOfSweepGasOxygen != null)
        PBProperty.Load(src.FractionOfSweepGasOxygen, dst.GetFractionOfSweepGasOxygen());
      if (src.OxygenMembraneDiffusingCapacity != null)
        PBProperty.Load(src.OxygenMembraneDiffusingCapacity, dst.GetOxygenMembraneDiffusingCapacity());
      if (src.SweepGasPressure != null)
        PBProperty.Load(src.SweepGasPressure, dst.GetSweepGasPressure());
      if (src.SweepGasFlow != null)
        PBProperty.Load(src.SweepGasFlow, dst.GetSweepGasFlow());

      // Fluid Administration
      if (!string.IsNullOrEmpty(src.BagCompound))
        dst.SetBagCompound(src.BagCompound);
      if (src.BagVolume != null)
        PBProperty.Load(src.BagVolume, dst.GetBagVolume());
      if (src.InfuserRate != null)
        PBProperty.Load(src.InfuserRate, dst.GetInfuserRate());

      // Volumes
      if (src.DrainageCannulaVolume != null)
        PBProperty.Load(src.DrainageCannulaVolume, dst.GetDrainageCannulaVolume());
      if (src.DrainageLimbVolume != null)
        PBProperty.Load(src.DrainageLimbVolume, dst.GetDrainageLimbVolume());
      if (src.InfuserVolume != null)
        PBProperty.Load(src.InfuserVolume, dst.GetInfuserVolume());
      if (src.InletProbeVolume != null)
        PBProperty.Load(src.InletProbeVolume, dst.GetInletProbeVolume());
      if (src.OutletProbeVolume != null)
        PBProperty.Load(src.OutletProbeVolume, dst.GetOutletProbeVolume());
      if (src.OxygenatorLiquidVolume != null)
        PBProperty.Load(src.OxygenatorLiquidVolume, dst.GetOxygenatorLiquidVolume());
      if (src.PumpVolume != null)
        PBProperty.Load(src.PumpVolume, dst.GetPumpVolume());
      if (src.ReturnCannulaVolume != null)
        PBProperty.Load(src.ReturnCannulaVolume, dst.GetReturnCannulaVolume());
      if (src.ReturnLimbVolume != null)
        PBProperty.Load(src.ReturnLimbVolume, dst.GetReturnLimbVolume());

      // Gas Volumes
      if (src.OxygenatorGasVolume != null)
        PBProperty.Load(src.OxygenatorGasVolume, dst.GetOxygenatorGasVolume());

      // Resistances
      if (src.DrainageCannulaResistance != null)
        PBProperty.Load(src.DrainageCannulaResistance, dst.GetDrainageCannulaResistance());
      if (src.DrainageLimbResistance != null)
        PBProperty.Load(src.DrainageLimbResistance, dst.GetDrainageLimbResistance());
      if (src.OxygenatorResistance != null)
        PBProperty.Load(src.OxygenatorResistance, dst.GetOxygenatorResistance());
      if (src.ReturnCannulaResistance != null)
        PBProperty.Load(src.ReturnCannulaResistance, dst.GetReturnCannulaResistance());
      if (src.ReturnLimbResistance != null)
        PBProperty.Load(src.ReturnLimbResistance, dst.GetReturnLimbResistance());
    }

    public static pulse.cdm.bind.ExtracorporealMembraneOxygenationDeviceSettingsData Unload(SEExtracorporealMembraneOxygenationDeviceSettings src)
    {
      pulse.cdm.bind.ExtracorporealMembraneOxygenationDeviceSettingsData dst = new pulse.cdm.bind.ExtracorporealMembraneOxygenationDeviceSettingsData();
      Unload(src, dst);
      return dst;
    }

    protected static void Unload(SEExtracorporealMembraneOxygenationDeviceSettings src, pulse.cdm.bind.ExtracorporealMembraneOxygenationDeviceSettingsData dst)
    {
      // Locations
      dst.InletLocation = (pulse.cdm.bind.eExtracorporealMembraneOxygenationDeviceCannulationLocation)(int)src.GetInletLocation();
      dst.OutletLocation = (pulse.cdm.bind.eExtracorporealMembraneOxygenationDeviceCannulationLocation)(int)src.GetOutletLocation();

      // Pump
      if (src.HasPumpFlow())
        dst.PumpFlow = PBProperty.Unload(src.GetPumpFlow());

      // Oxygenator Rates
      if (src.HasCarbonDioxideRate())
        dst.CarbonDioxideRate = PBProperty.Unload(src.GetCarbonDioxideRate());
      if (src.HasOxygenRate())
        dst.OxygenRate = PBProperty.Unload(src.GetOxygenRate());

      // Oxygenator Diffusing Parameters
      if (src.HasCarbonDioxideMembraneDiffusingCapacity())
        dst.CarbonDioxideMembraneDiffusingCapacity = PBProperty.Unload(src.GetCarbonDioxideMembraneDiffusingCapacity());
      if (src.HasFractionOfSweepGasOxygen())
        dst.FractionOfSweepGasOxygen = PBProperty.Unload(src.GetFractionOfSweepGasOxygen());
      if (src.HasOxygenMembraneDiffusingCapacity())
        dst.OxygenMembraneDiffusingCapacity = PBProperty.Unload(src.GetOxygenMembraneDiffusingCapacity());
      if (src.HasSweepGasPressure())
        dst.SweepGasPressure = PBProperty.Unload(src.GetSweepGasPressure());
      if (src.HasSweepGasFlow())
        dst.SweepGasFlow = PBProperty.Unload(src.GetSweepGasFlow());

      // Fluid Administration
      if (src.HasBagCompound())
        dst.BagCompound = src.GetBagCompound();
      if (src.HasBagVolume())
        dst.BagVolume = PBProperty.Unload(src.GetBagVolume());
      if (src.HasInfuserRate())
        dst.InfuserRate = PBProperty.Unload(src.GetInfuserRate());

      // Volumes
      if (src.HasDrainageCannulaVolume())
        dst.DrainageCannulaVolume = PBProperty.Unload(src.GetDrainageCannulaVolume());
      if (src.HasDrainageLimbVolume())
        dst.DrainageLimbVolume = PBProperty.Unload(src.GetDrainageLimbVolume());
      if (src.HasInfuserVolume())
        dst.InfuserVolume = PBProperty.Unload(src.GetInfuserVolume());
      if (src.HasInletProbeVolume())
        dst.InletProbeVolume = PBProperty.Unload(src.GetInletProbeVolume());
      if (src.HasOutletProbeVolume())
        dst.OutletProbeVolume = PBProperty.Unload(src.GetOutletProbeVolume());
      if (src.HasOxygenatorLiquidVolume())
        dst.OxygenatorLiquidVolume = PBProperty.Unload(src.GetOxygenatorLiquidVolume());
      if (src.HasPumpVolume())
        dst.PumpVolume = PBProperty.Unload(src.GetPumpVolume());
      if (src.HasReturnCannulaVolume())
        dst.ReturnCannulaVolume = PBProperty.Unload(src.GetReturnCannulaVolume());
      if (src.HasReturnLimbVolume())
        dst.ReturnLimbVolume = PBProperty.Unload(src.GetReturnLimbVolume());

      // Gas Volumes
      if (src.HasOxygenatorGasVolume())
        dst.OxygenatorGasVolume = PBProperty.Unload(src.GetOxygenatorGasVolume());

      // Resistances
      if (src.HasDrainageCannulaResistance())
        dst.DrainageCannulaResistance = PBProperty.Unload(src.GetDrainageCannulaResistance());
      if (src.HasDrainageLimbResistance())
        dst.DrainageLimbResistance = PBProperty.Unload(src.GetDrainageLimbResistance());
      if (src.HasOxygenatorResistance())
        dst.OxygenatorResistance = PBProperty.Unload(src.GetOxygenatorResistance());
      if (src.HasReturnCannulaResistance())
        dst.ReturnCannulaResistance = PBProperty.Unload(src.GetReturnCannulaResistance());
      if (src.HasReturnLimbResistance())
        dst.ReturnLimbResistance = PBProperty.Unload(src.GetReturnLimbResistance());
    }
  }
}
