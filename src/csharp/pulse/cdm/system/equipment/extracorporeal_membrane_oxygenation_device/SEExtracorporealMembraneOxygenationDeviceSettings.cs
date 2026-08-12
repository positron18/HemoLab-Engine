/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

using System.Collections.Generic;

namespace Pulse.CDM
{
  public enum eExtracorporealMembraneOxygenationDevice_CannulationLocation : int
  {
    NullCannulationLocation = 0,
    InternalJugular,
    RightFemoralVein,
    LeftFemoralVein,
    RightSubclavianVein,
    LeftSubclavianVein,
    RightFemoralArtery,
    LeftFemoralArtery,
    RightAxillaryArtery,
    LeftAxillaryArtery,
    CarotidArtery,
    RightAtrium,
    AscendingAorta,
    SuperiorVenaCava,
    InferiorVenaCava
  }

  public class SEExtracorporealMembraneOxygenationDeviceSettings : SEEquipment
  {
    protected eExtracorporealMembraneOxygenationDevice_CannulationLocation inlet_location;
    protected eExtracorporealMembraneOxygenationDevice_CannulationLocation outlet_location;
    
    // Pump
    protected SEScalarVolumePerTime pump_flow;
    
    // Oxygenator Rates
    protected SEScalarVolumePerTime carbon_dioxide_rate;
    protected SEScalarVolumePerTime oxygen_rate;
    
    // Oxygenator Diffusing Parameters
    protected SEScalarVolumePerTimePressure carbon_dioxide_membrane_diffusing_capacity;
    protected SEScalar0To1 fraction_of_inspired_oxygen;
    protected SEScalarVolumePerTimePressure oxygen_membrane_diffusing_capacity;
    protected SEScalarPressure supply_pressure;
    protected SEScalarVolumePerTime sweep_gas_flow;
    
    // Fluid Administration
    protected string bag_compound;
    protected SEScalarVolume bag_volume;
    protected SEScalarVolumePerTime infuser_rate;
    
    // Volumes
    protected SEScalarVolume drainage_cannula_volume;
    protected SEScalarVolume drainage_limb_volume;
    protected SEScalarVolume infuser_volume;
    protected SEScalarVolume inlet_probe_volume;
    protected SEScalarVolume outlet_probe_volume;
    protected SEScalarVolume oxygenator_volume;
    protected SEScalarVolume pump_volume;
    protected SEScalarVolume return_cannula_volume;
    protected SEScalarVolume return_limb_volume;
    
    // Gas Volumes
    protected SEScalarVolume blender_volume;
    protected SEScalarVolume oxygenator_gas_volume;
    
    // Resistances
    protected SEScalarPressureTimePerVolume drainage_cannula_resistance;
    protected SEScalarPressureTimePerVolume drainage_limb_resistance;
    protected SEScalarPressureTimePerVolume oxygenator_resistance;
    protected SEScalarPressureTimePerVolume return_cannula_resistance;
    protected SEScalarPressureTimePerVolume return_limb_resistance;

    public SEExtracorporealMembraneOxygenationDeviceSettings()
    {
      inlet_location = eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation;
      outlet_location = eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation;
      
      pump_flow = null;
      carbon_dioxide_rate = null;
      oxygen_rate = null;
      
      carbon_dioxide_membrane_diffusing_capacity = null;
      fraction_of_inspired_oxygen = null;
      oxygen_membrane_diffusing_capacity = null;
      supply_pressure = null;
      sweep_gas_flow = null;
      
      bag_compound = null;
      bag_volume = null;
      infuser_rate = null;
      
      drainage_cannula_volume = null;
      drainage_limb_volume = null;
      infuser_volume = null;
      inlet_probe_volume = null;
      outlet_probe_volume = null;
      oxygenator_volume = null;
      pump_volume = null;
      return_cannula_volume = null;
      return_limb_volume = null;
      
      blender_volume = null;
      oxygenator_gas_volume = null;
      
      drainage_cannula_resistance = null;
      drainage_limb_resistance = null;
      oxygenator_resistance = null;
      return_cannula_resistance = null;
      return_limb_resistance = null;
    }

    public override void Clear()
    {
      base.Clear();
      inlet_location = eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation;
      outlet_location = eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation;
      
      if (pump_flow != null)
        pump_flow.Invalidate();
      if (carbon_dioxide_rate != null)
        carbon_dioxide_rate.Invalidate();
      if (oxygen_rate != null)
        oxygen_rate.Invalidate();
      
      if (carbon_dioxide_membrane_diffusing_capacity != null)
        carbon_dioxide_membrane_diffusing_capacity.Invalidate();
      if (fraction_of_inspired_oxygen != null)
        fraction_of_inspired_oxygen.Invalidate();
      if (oxygen_membrane_diffusing_capacity != null)
        oxygen_membrane_diffusing_capacity.Invalidate();
      if (supply_pressure != null)
        supply_pressure.Invalidate();
      if (sweep_gas_flow != null)
        sweep_gas_flow.Invalidate();

      bag_compound = null;
      if (bag_volume != null)
        bag_volume.Invalidate();
      if (infuser_rate != null)
        infuser_rate.Invalidate();
      
      if (drainage_cannula_volume != null)
        drainage_cannula_volume.Invalidate();
      if (drainage_limb_volume != null)
        drainage_limb_volume.Invalidate();
      if (infuser_volume != null)
        infuser_volume.Invalidate();
      if (inlet_probe_volume != null)
        inlet_probe_volume.Invalidate();
      if (outlet_probe_volume != null)
        outlet_probe_volume.Invalidate();
      if (oxygenator_volume != null)
        oxygenator_volume.Invalidate();
      if (pump_volume != null)
        pump_volume.Invalidate();
      if (return_cannula_volume != null)
        return_cannula_volume.Invalidate();
      if (return_limb_volume != null)
        return_limb_volume.Invalidate();
      
      if (blender_volume != null)
        blender_volume.Invalidate();
      if (oxygenator_gas_volume != null)
        oxygenator_gas_volume.Invalidate();
      
      if (drainage_cannula_resistance != null)
        drainage_cannula_resistance.Invalidate();
      if (drainage_limb_resistance != null)
        drainage_limb_resistance.Invalidate();
      if (oxygenator_resistance != null)
        oxygenator_resistance.Invalidate();
      if (return_cannula_resistance != null)
        return_cannula_resistance.Invalidate();
      if (return_limb_resistance != null)
        return_limb_resistance.Invalidate();
    }

    public void Copy(SEExtracorporealMembraneOxygenationDeviceSettings from)
    {
      base.Copy(from);
      
      if (from.HasInletLocation())
        SetInletLocation(from.GetInletLocation());
      if (from.HasOutletLocation())
        SetOutletLocation(from.GetOutletLocation());
      
      if (from.HasPumpFlow())
        GetPumpFlow().Set(from.GetPumpFlow());
      if (from.HasCarbonDioxideRate())
        GetCarbonDioxideRate().Set(from.GetCarbonDioxideRate());
      if (from.HasOxygenRate())
        GetOxygenRate().Set(from.GetOxygenRate());
      
      if (from.HasCarbonDioxideMembraneDiffusingCapacity())
        GetCarbonDioxideMembraneDiffusingCapacity().Set(from.GetCarbonDioxideMembraneDiffusingCapacity());
      if (from.HasFractionOfSweepGasOxygen())
        GetFractionOfSweepGasOxygen().Set(from.GetFractionOfSweepGasOxygen());
      if (from.HasOxygenMembraneDiffusingCapacity())
        GetOxygenMembraneDiffusingCapacity().Set(from.GetOxygenMembraneDiffusingCapacity());
      if (from.HasSweepGasPressure())
        GetSweepGasPressure().Set(from.GetSweepGasPressure());
      if (from.HasSweepGasFlow())
        GetSweepGasFlow().Set(from.GetSweepGasFlow());
      
      if (from.HasBagCompound())
        SetBagCompound(from.GetBagCompound());
      if (from.HasBagVolume())
        GetBagVolume().Set(from.GetBagVolume());
      if (from.HasInfuserRate())
        GetInfuserRate().Set(from.GetInfuserRate());
      
      if (from.HasDrainageCannulaVolume())
        GetDrainageCannulaVolume().Set(from.GetDrainageCannulaVolume());
      if (from.HasDrainageLimbVolume())
        GetDrainageLimbVolume().Set(from.GetDrainageLimbVolume());
      if (from.HasInfuserVolume())
        GetInfuserVolume().Set(from.GetInfuserVolume());
      if (from.HasInletProbeVolume())
        GetInletProbeVolume().Set(from.GetInletProbeVolume());
      if (from.HasOutletProbeVolume())
        GetOutletProbeVolume().Set(from.GetOutletProbeVolume());
      if (from.HasOxygenatorLiquidVolume())
        GetOxygenatorLiquidVolume().Set(from.GetOxygenatorLiquidVolume());
      if (from.HasPumpVolume())
        GetPumpVolume().Set(from.GetPumpVolume());
      if (from.HasReturnCannulaVolume())
        GetReturnCannulaVolume().Set(from.GetReturnCannulaVolume());
      if (from.HasReturnLimbVolume())
        GetReturnLimbVolume().Set(from.GetReturnLimbVolume());
      
      if (from.HasOxygenatorGasVolume())
        GetOxygenatorGasVolume().Set(from.GetOxygenatorGasVolume());
      
      if (from.HasDrainageCannulaResistance())
        GetDrainageCannulaResistance().Set(from.GetDrainageCannulaResistance());
      if (from.HasDrainageLimbResistance())
        GetDrainageLimbResistance().Set(from.GetDrainageLimbResistance());
      if (from.HasOxygenatorResistance())
        GetOxygenatorResistance().Set(from.GetOxygenatorResistance());
      if (from.HasReturnCannulaResistance())
        GetReturnCannulaResistance().Set(from.GetReturnCannulaResistance());
      if (from.HasReturnLimbResistance())
        GetReturnLimbResistance().Set(from.GetReturnLimbResistance());
    }

    // Location Getters/Setters
    public eExtracorporealMembraneOxygenationDevice_CannulationLocation GetInletLocation() { return inlet_location; }
    public void SetInletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation loc) { inlet_location = loc; }
    public bool HasInletLocation() { return inlet_location != eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation; }

    public eExtracorporealMembraneOxygenationDevice_CannulationLocation GetOutletLocation() { return outlet_location; }
    public void SetOutletLocation(eExtracorporealMembraneOxygenationDevice_CannulationLocation loc) { outlet_location = loc; }
    public bool HasOutletLocation() { return outlet_location != eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation; }

    // Pump
    public SEScalarVolumePerTime GetPumpFlow() { if (pump_flow == null) pump_flow = new SEScalarVolumePerTime(); return pump_flow; }
    public bool HasPumpFlow() { return pump_flow == null ? false : pump_flow.IsValid(); }

    // Oxygenator Rates
    public SEScalarVolumePerTime GetCarbonDioxideRate() { if (carbon_dioxide_rate == null) carbon_dioxide_rate = new SEScalarVolumePerTime(); return carbon_dioxide_rate; }
    public bool HasCarbonDioxideRate() { return carbon_dioxide_rate == null ? false : carbon_dioxide_rate.IsValid(); }

    public SEScalarVolumePerTime GetOxygenRate() { if (oxygen_rate == null) oxygen_rate = new SEScalarVolumePerTime(); return oxygen_rate; }
    public bool HasOxygenRate() { return oxygen_rate == null ? false : oxygen_rate.IsValid(); }

    // Oxygenator Diffusing Parameters
    public SEScalarVolumePerTimePressure GetCarbonDioxideMembraneDiffusingCapacity() { if (carbon_dioxide_membrane_diffusing_capacity == null) carbon_dioxide_membrane_diffusing_capacity = new SEScalarVolumePerTimePressure(); return carbon_dioxide_membrane_diffusing_capacity; }
    public bool HasCarbonDioxideMembraneDiffusingCapacity() { return carbon_dioxide_membrane_diffusing_capacity == null ? false : carbon_dioxide_membrane_diffusing_capacity.IsValid(); }

    public SEScalar0To1 GetFractionOfSweepGasOxygen() { if (fraction_of_inspired_oxygen == null) fraction_of_inspired_oxygen = new SEScalar0To1(); return fraction_of_inspired_oxygen; }
    public bool HasFractionOfSweepGasOxygen() { return fraction_of_inspired_oxygen == null ? false : fraction_of_inspired_oxygen.IsValid(); }

    public SEScalarVolumePerTimePressure GetOxygenMembraneDiffusingCapacity() { if (oxygen_membrane_diffusing_capacity == null) oxygen_membrane_diffusing_capacity = new SEScalarVolumePerTimePressure(); return oxygen_membrane_diffusing_capacity; }
    public bool HasOxygenMembraneDiffusingCapacity() { return oxygen_membrane_diffusing_capacity == null ? false : oxygen_membrane_diffusing_capacity.IsValid(); }

    public SEScalarPressure GetSweepGasPressure() { if (supply_pressure == null) supply_pressure = new SEScalarPressure(); return supply_pressure; }
    public bool HasSweepGasPressure() { return supply_pressure == null ? false : supply_pressure.IsValid(); }

    public SEScalarVolumePerTime GetSweepGasFlow() { if (sweep_gas_flow == null) sweep_gas_flow = new SEScalarVolumePerTime(); return sweep_gas_flow; }
    public bool HasSweepGasFlow() { return sweep_gas_flow == null ? false : sweep_gas_flow.IsValid(); }

    // Fluid Administration
    public string GetBagCompound() { return bag_compound; }
    public void SetBagCompound(string compound) { bag_compound = compound; }
    public bool HasBagCompound() { return !string.IsNullOrEmpty(bag_compound); }

    public SEScalarVolume GetBagVolume() { if (bag_volume == null) bag_volume = new SEScalarVolume(); return bag_volume; }
    public bool HasBagVolume() { return bag_volume == null ? false : bag_volume.IsValid(); }

    public SEScalarVolumePerTime GetInfuserRate() { if (infuser_rate == null) infuser_rate = new SEScalarVolumePerTime(); return infuser_rate; }
    public bool HasInfuserRate() { return infuser_rate == null ? false : infuser_rate.IsValid(); }

    // Volumes
    public SEScalarVolume GetDrainageCannulaVolume() { if (drainage_cannula_volume == null) drainage_cannula_volume = new SEScalarVolume(); return drainage_cannula_volume; }
    public bool HasDrainageCannulaVolume() { return drainage_cannula_volume == null ? false : drainage_cannula_volume.IsValid(); }

    public SEScalarVolume GetDrainageLimbVolume() { if (drainage_limb_volume == null) drainage_limb_volume = new SEScalarVolume(); return drainage_limb_volume; }
    public bool HasDrainageLimbVolume() { return drainage_limb_volume == null ? false : drainage_limb_volume.IsValid(); }

    public SEScalarVolume GetInfuserVolume() { if (infuser_volume == null) infuser_volume = new SEScalarVolume(); return infuser_volume; }
    public bool HasInfuserVolume() { return infuser_volume == null ? false : infuser_volume.IsValid(); }

    public SEScalarVolume GetInletProbeVolume() { if (inlet_probe_volume == null) inlet_probe_volume = new SEScalarVolume(); return inlet_probe_volume; }
    public bool HasInletProbeVolume() { return inlet_probe_volume == null ? false : inlet_probe_volume.IsValid(); }

    public SEScalarVolume GetOutletProbeVolume() { if (outlet_probe_volume == null) outlet_probe_volume = new SEScalarVolume(); return outlet_probe_volume; }
    public bool HasOutletProbeVolume() { return outlet_probe_volume == null ? false : outlet_probe_volume.IsValid(); }

    public SEScalarVolume GetOxygenatorLiquidVolume() { if (oxygenator_volume == null) oxygenator_volume = new SEScalarVolume(); return oxygenator_volume; }
    public bool HasOxygenatorLiquidVolume() { return oxygenator_volume == null ? false : oxygenator_volume.IsValid(); }

    public SEScalarVolume GetPumpVolume() { if (pump_volume == null) pump_volume = new SEScalarVolume(); return pump_volume; }
    public bool HasPumpVolume() { return pump_volume == null ? false : pump_volume.IsValid(); }

    public SEScalarVolume GetReturnCannulaVolume() { if (return_cannula_volume == null) return_cannula_volume = new SEScalarVolume(); return return_cannula_volume; }
    public bool HasReturnCannulaVolume() { return return_cannula_volume == null ? false : return_cannula_volume.IsValid(); }

    public SEScalarVolume GetReturnLimbVolume() { if (return_limb_volume == null) return_limb_volume = new SEScalarVolume(); return return_limb_volume; }
    public bool HasReturnLimbVolume() { return return_limb_volume == null ? false : return_limb_volume.IsValid(); }

    // Gas Volumes
    public SEScalarVolume GetOxygenatorGasVolume() { if (oxygenator_gas_volume == null) oxygenator_gas_volume = new SEScalarVolume(); return oxygenator_gas_volume; }
    public bool HasOxygenatorGasVolume() { return oxygenator_gas_volume == null ? false : oxygenator_gas_volume.IsValid(); }

    // Resistances
    public SEScalarPressureTimePerVolume GetDrainageCannulaResistance() { if (drainage_cannula_resistance == null) drainage_cannula_resistance = new SEScalarPressureTimePerVolume(); return drainage_cannula_resistance; }
    public bool HasDrainageCannulaResistance() { return drainage_cannula_resistance == null ? false : drainage_cannula_resistance.IsValid(); }

    public SEScalarPressureTimePerVolume GetDrainageLimbResistance() { if (drainage_limb_resistance == null) drainage_limb_resistance = new SEScalarPressureTimePerVolume(); return drainage_limb_resistance; }
    public bool HasDrainageLimbResistance() { return drainage_limb_resistance == null ? false : drainage_limb_resistance.IsValid(); }

    public SEScalarPressureTimePerVolume GetOxygenatorResistance() { if (oxygenator_resistance == null) oxygenator_resistance = new SEScalarPressureTimePerVolume(); return oxygenator_resistance; }
    public bool HasOxygenatorResistance() { return oxygenator_resistance == null ? false : oxygenator_resistance.IsValid(); }

    public SEScalarPressureTimePerVolume GetReturnCannulaResistance() { if (return_cannula_resistance == null) return_cannula_resistance = new SEScalarPressureTimePerVolume(); return return_cannula_resistance; }
    public bool HasReturnCannulaResistance() { return return_cannula_resistance == null ? false : return_cannula_resistance.IsValid(); }

    public SEScalarPressureTimePerVolume GetReturnLimbResistance() { if (return_limb_resistance == null) return_limb_resistance = new SEScalarPressureTimePerVolume(); return return_limb_resistance; }
    public bool HasReturnLimbResistance() { return return_limb_resistance == null ? false : return_limb_resistance.IsValid(); }

    public override string ToString()
    {
      string str = "ECMO Settings:" +
        "\n\tInlet Location: " + (HasInletLocation() ? eExtracorporealMembraneOxygenationDevice.CannulationLocation_Name(GetInletLocation()) : "Not Provided") +
        "\n\tOutlet Location: " + (HasOutletLocation() ? eExtracorporealMembraneOxygenationDevice.CannulationLocation_Name(GetOutletLocation()) : "Not Provided") +
        // Pump
        "\n\tPump Flow: " + (HasPumpFlow() ? GetPumpFlow().ToString() : "Not Provided") +
        // Oxygenator Rates
        "\n\tCarbon Dioxide Rate: " + (HasCarbonDioxideRate() ? GetCarbonDioxideRate().ToString() : "Not Provided") +
        "\n\tOxygen Rate: " + (HasOxygenRate() ? GetOxygenRate().ToString() : "Not Provided") +
        // Oxygenator Diffusing Parameters
        "\n\tCarbon Dioxide Membrane Diffusing Capacity: " + (HasCarbonDioxideMembraneDiffusingCapacity() ? GetCarbonDioxideMembraneDiffusingCapacity().ToString() : "Not Provided") +
        "\n\tFraction Of Inspired Oxygen: " + (HasFractionOfSweepGasOxygen() ? GetFractionOfSweepGasOxygen().ToString() : "Not Provided") +
        "\n\tOxygen Membrane Diffusing Capacity: " + (HasOxygenMembraneDiffusingCapacity() ? GetOxygenMembraneDiffusingCapacity().ToString() : "Not Provided") +
        "\n\tSupply Pressure: " + (HasSweepGasPressure() ? GetSweepGasPressure().ToString() : "Not Provided") +
        "\n\tSweep Gas Flow: " + (HasSweepGasFlow() ? GetSweepGasFlow().ToString() : "Not Provided") +
        // Fluid Administration
        "\n\tBag Compound: " + (HasBagCompound() ? GetBagCompound() : "Not Provided") +
        "\n\tBag Volume: " + (HasBagVolume() ? GetBagVolume().ToString() : "Not Provided") +
        "\n\tInfuser Rate: " + (HasInfuserRate() ? GetInfuserRate().ToString() : "Not Provided") +
        // Volumes
        "\n\tDrainage Cannula Volume: " + (HasDrainageCannulaVolume() ? GetDrainageCannulaVolume().ToString() : "Not Provided") +
        "\n\tDrainage Limb Volume: " + (HasDrainageLimbVolume() ? GetDrainageLimbVolume().ToString() : "Not Provided") +
        "\n\tInfuser Volume: " + (HasInfuserVolume() ? GetInfuserVolume().ToString() : "Not Provided") +
        "\n\tInlet Probe Volume: " + (HasInletProbeVolume() ? GetInletProbeVolume().ToString() : "Not Provided") +
        "\n\tOutlet Probe Volume: " + (HasOutletProbeVolume() ? GetOutletProbeVolume().ToString() : "Not Provided") +
        "\n\tOxygenator Liquid Volume: " + (HasOxygenatorLiquidVolume() ? GetOxygenatorLiquidVolume().ToString() : "Not Provided") +
        "\n\tPump Volume: " + (HasPumpVolume() ? GetPumpVolume().ToString() : "Not Provided") +
        "\n\tReturn Cannula Volume: " + (HasReturnCannulaVolume() ? GetReturnCannulaVolume().ToString() : "Not Provided") +
        "\n\tReturn Limb Volume: " + (HasReturnLimbVolume() ? GetReturnLimbVolume().ToString() : "Not Provided") +
        // Gas Volumes
        "\n\tOxygenator Gas Volume: " + (HasOxygenatorGasVolume() ? GetOxygenatorGasVolume().ToString() : "Not Provided") +
        // Resistances
        "\n\tDrainage Cannula Resistance: " + (HasDrainageCannulaResistance() ? GetDrainageCannulaResistance().ToString() : "Not Provided") +
        "\n\tDrainage Limb Resistance: " + (HasDrainageLimbResistance() ? GetDrainageLimbResistance().ToString() : "Not Provided") +
        "\n\tOxygenator Resistance: " + (HasOxygenatorResistance() ? GetOxygenatorResistance().ToString() : "Not Provided") +
        "\n\tReturn Cannula Resistance: " + (HasReturnCannulaResistance() ? GetReturnCannulaResistance().ToString() : "Not Provided") +
        "\n\tReturn Limb Resistance: " + (HasReturnLimbResistance() ? GetReturnLimbResistance().ToString() : "Not Provided");

      return str;
    }
  }
}
