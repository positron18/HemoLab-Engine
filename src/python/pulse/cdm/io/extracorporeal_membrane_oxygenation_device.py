# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

from pulse.cdm.extracorporeal_membrane_oxygenation_device import SEExtracorporealMembraneOxygenationDeviceSettings
from pulse.cdm.bind.ExtracorporealMembraneOxygenationDevice_pb2 import ExtracorporealMembraneOxygenationDeviceSettingsData
from pulse.cdm.io.scalars import *

def serialize_extracorporeal_membrane_oxygenation_device_settings_to_bind(src: SEExtracorporealMembraneOxygenationDeviceSettings, dst: ExtracorporealMembraneOxygenationDeviceSettingsData):
    # Locations
    dst.InletLocation = src.get_inlet_location().value
    dst.OutletLocation = src.get_outlet_location().value
    
    # Pump
    if src.has_pump_flow():
        serialize_scalar_volume_per_time_to_bind(src.get_pump_flow(), dst.PumpFlow)
    
    # Oxygenator Rates
    if src.has_carbon_dioxide_rate():
        serialize_scalar_volume_per_time_to_bind(src.get_carbon_dioxide_rate(), dst.CarbonDioxideRate)
    if src.has_oxygen_rate():
        serialize_scalar_volume_per_time_to_bind(src.get_oxygen_rate(), dst.OxygenRate)
    
    # Oxygenator Diffusing Parameters
    if src.has_carbon_dioxide_membrane_diffusing_capacity():
        serialize_scalar_volume_per_time_pressure_to_bind(src.get_carbon_dioxide_membrane_diffusing_capacity(), dst.CarbonDioxideMembraneDiffusingCapacity)
    if src.has_fraction_of_inspired_oxygen():
        serialize_scalar_0to1_to_bind(src.get_fraction_of_inspired_oxygen(), dst.FractionOfSweepGasOxygen)
    if src.has_oxygen_membrane_diffusing_capacity():
        serialize_scalar_volume_per_time_pressure_to_bind(src.get_oxygen_membrane_diffusing_capacity(), dst.OxygenMembraneDiffusingCapacity)
    if src.has_supply_pressure():
        serialize_scalar_pressure_to_bind(src.get_supply_pressure(), dst.SweepGasPressure)
    if src.has_sweep_gas_flow():
        serialize_scalar_volume_per_time_to_bind(src.get_sweep_gas_flow(), dst.SweepGasFlow)
    
    # Fluid Administration
    if src.has_bag_compound():
        dst.BagCompound = src.get_bag_compound()
    if src.has_bag_volume():
        serialize_scalar_volume_to_bind(src.get_bag_volume(), dst.BagVolume)
    if src.has_infuser_rate():
        serialize_scalar_volume_per_time_to_bind(src.get_infuser_rate(), dst.InfuserRate)
    
    # Volumes
    if src.has_drainage_cannula_volume():
        serialize_scalar_volume_to_bind(src.get_drainage_cannula_volume(), dst.DrainageCannulaVolume)
    if src.has_drainage_limb_volume():
        serialize_scalar_volume_to_bind(src.get_drainage_limb_volume(), dst.DrainageLimbVolume)
    if src.has_infuser_volume():
        serialize_scalar_volume_to_bind(src.get_infuser_volume(), dst.InfuserVolume)
    if src.has_inlet_probe_volume():
        serialize_scalar_volume_to_bind(src.get_inlet_probe_volume(), dst.InletProbeVolume)
    if src.has_outlet_probe_volume():
        serialize_scalar_volume_to_bind(src.get_outlet_probe_volume(), dst.OutletProbeVolume)
    if src.has_oxygenator_liquid_volume():
        serialize_scalar_volume_to_bind(src.get_oxygenator_liquid_volume(), dst.OxygenatorLiquidVolume)
    if src.has_pump_volume():
        serialize_scalar_volume_to_bind(src.get_pump_volume(), dst.PumpVolume)
    if src.has_return_cannula_volume():
        serialize_scalar_volume_to_bind(src.get_return_cannula_volume(), dst.ReturnCannulaVolume)
    if src.has_return_limb_volume():
        serialize_scalar_volume_to_bind(src.get_return_limb_volume(), dst.ReturnLimbVolume)
    
    # Gas Volumes
    if src.has_oxygenator_gas_volume():
        serialize_scalar_volume_to_bind(src.get_oxygenator_gas_volume(), dst.OxygenatorGasVolume)
    
    # Resistances
    if src.has_drainage_cannula_resistance():
        serialize_scalar_pressure_time_per_volume_to_bind(src.get_drainage_cannula_resistance(), dst.DrainageCannulaResistance)
    if src.has_drainage_limb_resistance():
        serialize_scalar_pressure_time_per_volume_to_bind(src.get_drainage_limb_resistance(), dst.DrainageLimbResistance)
    if src.has_oxygenator_resistance():
        serialize_scalar_pressure_time_per_volume_to_bind(src.get_oxygenator_resistance(), dst.OxygenatorResistance)
    if src.has_return_cannula_resistance():
        serialize_scalar_pressure_time_per_volume_to_bind(src.get_return_cannula_resistance(), dst.ReturnCannulaResistance)
    if src.has_return_limb_resistance():
        serialize_scalar_pressure_time_per_volume_to_bind(src.get_return_limb_resistance(), dst.ReturnLimbResistance)

def serialize_extracorporeal_membrane_oxygenation_device_from_bind(src: ExtracorporealMembraneOxygenationDeviceSettingsData, dst: SEExtracorporealMembraneOxygenationDeviceSettings):
    dst.clear()
    
    # Locations
    if src.HasField('InletLocation'):
        dst.set_inlet_location(src.InletLocation)
    if src.HasField('OutletLocation'):
        dst.set_outlet_location(src.OutletLocation)
    
    # Pump
    if src.HasField('PumpFlow'):
        serialize_scalar_volume_per_time_from_bind(src.PumpFlow, dst.get_pump_flow())
    
    # Oxygenator Rates
    if src.HasField('CarbonDioxideRate'):
        serialize_scalar_volume_per_time_from_bind(src.CarbonDioxideRate, dst.get_carbon_dioxide_rate())
    if src.HasField('OxygenRate'):
        serialize_scalar_volume_per_time_from_bind(src.OxygenRate, dst.get_oxygen_rate())
    
    # Oxygenator Diffusing Parameters
    if src.HasField('CarbonDioxideMembraneDiffusingCapacity'):
        serialize_scalar_volume_per_time_pressure_from_bind(src.CarbonDioxideMembraneDiffusingCapacity, dst.get_carbon_dioxide_membrane_diffusing_capacity())
    if src.HasField('FractionOfSweepGasOxygen'):
        serialize_scalar_0to1_from_bind(src.FractionOfSweepGasOxygen, dst.get_fraction_of_inspired_oxygen())
    if src.HasField('OxygenMembraneDiffusingCapacity'):
        serialize_scalar_volume_per_time_pressure_from_bind(src.OxygenMembraneDiffusingCapacity, dst.get_oxygen_membrane_diffusing_capacity())
    if src.HasField('SweepGasPressure'):
        serialize_scalar_pressure_from_bind(src.SweepGasPressure, dst.get_supply_pressure())
    if src.HasField('SweepGasFlow'):
        serialize_scalar_volume_per_time_from_bind(src.SweepGasFlow, dst.get_sweep_gas_flow())
    
    # Fluid Administration
    if src.HasField('BagCompound'):
        dst.set_bag_compound(src.BagCompound)
    if src.HasField('BagVolume'):
        serialize_scalar_volume_from_bind(src.BagVolume, dst.get_bag_volume())
    if src.HasField('InfuserRate'):
        serialize_scalar_volume_per_time_from_bind(src.InfuserRate, dst.get_infuser_rate())
    
    # Volumes
    if src.HasField('DrainageCannulaVolume'):
        serialize_scalar_volume_from_bind(src.DrainageCannulaVolume, dst.get_drainage_cannula_volume())
    if src.HasField('DrainageLimbVolume'):
        serialize_scalar_volume_from_bind(src.DrainageLimbVolume, dst.get_drainage_limb_volume())
    if src.HasField('InfuserVolume'):
        serialize_scalar_volume_from_bind(src.InfuserVolume, dst.get_infuser_volume())
    if src.HasField('InletProbeVolume'):
        serialize_scalar_volume_from_bind(src.InletProbeVolume, dst.get_inlet_probe_volume())
    if src.HasField('OutletProbeVolume'):
        serialize_scalar_volume_from_bind(src.OutletProbeVolume, dst.get_outlet_probe_volume())
    if src.HasField('OxygenatorLiquidVolume'):
        serialize_scalar_volume_from_bind(src.OxygenatorLiquidVolume, dst.get_oxygenator_liquid_volume())
    if src.HasField('PumpVolume'):
        serialize_scalar_volume_from_bind(src.PumpVolume, dst.get_pump_volume())
    if src.HasField('ReturnCannulaVolume'):
        serialize_scalar_volume_from_bind(src.ReturnCannulaVolume, dst.get_return_cannula_volume())
    if src.HasField('ReturnLimbVolume'):
        serialize_scalar_volume_from_bind(src.ReturnLimbVolume, dst.get_return_limb_volume())
    
    # Gas Volumes
    if src.HasField('OxygenatorGasVolume'):
        serialize_scalar_volume_from_bind(src.OxygenatorGasVolume, dst.get_oxygenator_gas_volume())
    
    # Resistances
    if src.HasField('DrainageCannulaResistance'):
        serialize_scalar_pressure_time_per_volume_from_bind(src.DrainageCannulaResistance, dst.get_drainage_cannula_resistance())
    if src.HasField('DrainageLimbResistance'):
        serialize_scalar_pressure_time_per_volume_from_bind(src.DrainageLimbResistance, dst.get_drainage_limb_resistance())
    if src.HasField('OxygenatorResistance'):
        serialize_scalar_pressure_time_per_volume_from_bind(src.OxygenatorResistance, dst.get_oxygenator_resistance())
    if src.HasField('ReturnCannulaResistance'):
        serialize_scalar_pressure_time_per_volume_from_bind(src.ReturnCannulaResistance, dst.get_return_cannula_resistance())
    if src.HasField('ReturnLimbResistance'):
        serialize_scalar_pressure_time_per_volume_from_bind(src.ReturnLimbResistance, dst.get_return_limb_resistance())