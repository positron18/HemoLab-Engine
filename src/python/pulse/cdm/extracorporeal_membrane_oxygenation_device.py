# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

from enum import Enum
from pulse.cdm.enums import eSwitch
from pulse.cdm.equipment import SEEquipment
from pulse.cdm.substance import SESubstanceFraction, \
                                SESubstanceConcentration
from pulse.cdm.scalars import SEScalarFrequency, SEScalarPressureTimePerVolume, SEScalarVolumePerTime, \
                              SEScalarPressure, SEScalarTime, SEScalarVolume, SEScalarVolumePerPressure, \
                              SEScalar0To1, SEScalarVolumePerTimePressure, MassPerVolumeUnit

class eExtracorporealMembraneOxygenationDevice_CannulationLocation(Enum):
    NullCannulationLocation = 0
    InternalJugular = 1
    RightFemoralVein = 2
    LeftFemoralVein = 3
    RightSubclavianVein = 4
    LeftSubclavianVein = 5
    RightFemoralArtery = 6
    LeftFemoralArtery = 7
    RightAxillaryArtery = 8
    LeftAxillaryArtery = 9
    CarotidArtery = 10
    RightAtrium = 11
    AscendingAorta = 12
    SuperiorVenaCava = 13
    InferiorVenaCava = 14

class SEExtracorporealMembraneOxygenationDeviceSettings(SEEquipment):
    __slots__ = ["_inlet_location",
                 "_outlet_location",
                 "_pump_flow",
                 "_carbon_dioxide_rate",
                 "_oxygen_rate",
                 "_carbon_dioxide_membrane_diffusing_capacity",
                 "_fraction_of_inspired_oxygen",
                 "_oxygen_membrane_diffusing_capacity",
                 "_supply_pressure",
                 "_sweep_gas_flow",
                 "_bag_compound",
                 "_bag_volume",
                 "_infuser_rate",
                 "_drainage_cannula_volume",
                 "_drainage_limb_volume",
                 "_infuser_volume",
                 "_inlet_probe_volume",
                 "_outlet_probe_volume",
                 "_oxygenator_liquid_volume",
                 "_pump_volume",
                 "_return_cannula_volume",
                 "_return_limb_volume",
                 "_oxygenator_gas_volume",
                 "_drainage_cannula_resistance",
                 "_drainage_limb_resistance",
                 "_oxygenator_resistance",
                 "_return_cannula_resistance",
                 "_return_limb_resistance"]

    def __init__(self):
        super().__init__()
        self._inlet_location = eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation
        self._outlet_location = eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation
        
        # Pump
        self._pump_flow = None
        
        # Oxygenator Rates
        self._carbon_dioxide_rate = None
        self._oxygen_rate = None
        
        # Oxygenator Diffusion
        self._carbon_dioxide_membrane_diffusing_capacity = None
        self._fraction_of_inspired_oxygen = None
        self._oxygen_membrane_diffusing_capacity = None
        self._supply_pressure = None
        self._sweep_gas_flow = None
        
        # Fluid Administration
        self._bag_compound = None
        self._bag_volume = None
        self._infuser_rate = None
        
        # Liquid Volumes
        self._drainage_cannula_volume = None
        self._drainage_limb_volume = None
        self._infuser_volume = None
        self._inlet_probe_volume = None
        self._outlet_probe_volume = None
        self._oxygenator_liquid_volume = None
        self._pump_volume = None
        self._return_cannula_volume = None
        self._return_limb_volume = None
        
        # Gas Volumes
        self._oxygenator_gas_volume = None
        
        # Resistances
        self._drainage_cannula_resistance = None
        self._drainage_limb_resistance = None
        self._oxygenator_resistance = None
        self._return_cannula_resistance = None
        self._return_limb_resistance = None

    def clear(self):
        self._inlet_location = eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation
        self._outlet_location = eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation
        
        # Clear all scalar values
        if self._pump_flow is not None: self._pump_flow.invalidate()
        if self._carbon_dioxide_rate is not None: self._carbon_dioxide_rate.invalidate()
        if self._oxygen_rate is not None: self._oxygen_rate.invalidate()
        if self._carbon_dioxide_membrane_diffusing_capacity is not None: self._carbon_dioxide_membrane_diffusing_capacity.invalidate()
        if self._fraction_of_inspired_oxygen is not None: self._fraction_of_inspired_oxygen.invalidate()
        if self._oxygen_membrane_diffusing_capacity is not None: self._oxygen_membrane_diffusing_capacity.invalidate()
        if self._supply_pressure is not None: self._supply_pressure.invalidate()
        if self._sweep_gas_flow is not None: self._sweep_gas_flow.invalidate()
        
        self._bag_compound = None
        if self._bag_volume is not None: self._bag_volume.invalidate()
        if self._infuser_rate is not None: self._infuser_rate.invalidate()
        
        if self._drainage_cannula_volume is not None: self._drainage_cannula_volume.invalidate()
        if self._drainage_limb_volume is not None: self._drainage_limb_volume.invalidate()
        if self._infuser_volume is not None: self._infuser_volume.invalidate()
        if self._inlet_probe_volume is not None: self._inlet_probe_volume.invalidate()
        if self._outlet_probe_volume is not None: self._outlet_probe_volume.invalidate()
        if self._oxygenator_liquid_volume is not None: self._oxygenator_liquid_volume.invalidate()
        if self._pump_volume is not None: self._pump_volume.invalidate()
        if self._return_cannula_volume is not None: self._return_cannula_volume.invalidate()
        if self._return_limb_volume is not None: self._return_limb_volume.invalidate()
        
        if self._oxygenator_gas_volume is not None: self._oxygenator_gas_volume.invalidate()
        
        if self._drainage_cannula_resistance is not None: self._drainage_cannula_resistance.invalidate()
        if self._drainage_limb_resistance is not None: self._drainage_limb_resistance.invalidate()
        if self._oxygenator_resistance is not None: self._oxygenator_resistance.invalidate()
        if self._return_cannula_resistance is not None: self._return_cannula_resistance.invalidate()
        if self._return_limb_resistance is not None: self._return_limb_resistance.invalidate()

    def copy(self, src):
        if not isinstance(src, SEExtracorporealMembraneOxygenationDeviceSettings):
            raise Exception("Provided argument must be a SEExtracorporealMembraneOxygenationDeviceSettings")
        self.clear()
        self._inlet_location = src._inlet_location
        self._outlet_location = src._outlet_location

        if src.has_pump_flow(): self.get_pump_flow().set(src._pump_flow)
        if src.has_carbon_dioxide_rate(): self.get_carbon_dioxide_rate().set(src._carbon_dioxide_rate)
        if src.has_oxygen_rate(): self.get_oxygen_rate().set(src._oxygen_rate)
        if src.has_carbon_dioxide_membrane_diffusing_capacity(): self.get_carbon_dioxide_membrane_diffusing_capacity().set(src._carbon_dioxide_membrane_diffusing_capacity)
        if src.has_fraction_of_inspired_oxygen(): self.get_fraction_of_inspired_oxygen().set(src._fraction_of_inspired_oxygen)
        if src.has_oxygen_membrane_diffusing_capacity(): self.get_oxygen_membrane_diffusing_capacity().set(src._oxygen_membrane_diffusing_capacity)
        if src.has_supply_pressure(): self.get_supply_pressure().set(src._supply_pressure)
        if src.has_sweep_gas_flow(): self.get_sweep_gas_flow().set(src._sweep_gas_flow)

        self._bag_compound = src._bag_compound
        if src.has_bag_volume(): self.get_bag_volume().set(src._bag_volume)
        if src.has_infuser_rate(): self.get_infuser_rate().set(src._infuser_rate)

        if src.has_drainage_cannula_volume(): self.get_drainage_cannula_volume().set(src._drainage_cannula_volume)
        if src.has_drainage_limb_volume(): self.get_drainage_limb_volume().set(src._drainage_limb_volume)
        if src.has_infuser_volume(): self.get_infuser_volume().set(src._infuser_volume)
        if src.has_inlet_probe_volume(): self.get_inlet_probe_volume().set(src._inlet_probe_volume)
        if src.has_outlet_probe_volume(): self.get_outlet_probe_volume().set(src._outlet_probe_volume)
        if src.has_oxygenator_liquid_volume(): self.get_oxygenator_liquid_volume().set(src._oxygenator_liquid_volume)
        if src.has_pump_volume(): self.get_pump_volume().set(src._pump_volume)
        if src.has_return_cannula_volume(): self.get_return_cannula_volume().set(src._return_cannula_volume)
        if src.has_return_limb_volume(): self.get_return_limb_volume().set(src._return_limb_volume)

        if src.has_oxygenator_gas_volume(): self.get_oxygenator_gas_volume().set(src._oxygenator_gas_volume)

        if src.has_drainage_cannula_resistance(): self.get_drainage_cannula_resistance().set(src._drainage_cannula_resistance)
        if src.has_drainage_limb_resistance(): self.get_drainage_limb_resistance().set(src._drainage_limb_resistance)
        if src.has_oxygenator_resistance(): self.get_oxygenator_resistance().set(src._oxygenator_resistance)
        if src.has_return_cannula_resistance(): self.get_return_cannula_resistance().set(src._return_cannula_resistance)
        if src.has_return_limb_resistance(): self.get_return_limb_resistance().set(src._return_limb_resistance)

    # Cannulation Location methods
    def get_inlet_location(self):
        return self._inlet_location
    def set_inlet_location(self, t: eExtracorporealMembraneOxygenationDevice_CannulationLocation):
        self._inlet_location = t
    def has_inlet_location(self):
        return self._inlet_location != eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation

    def get_outlet_location(self):
        return self._outlet_location
    def set_outlet_location(self, t: eExtracorporealMembraneOxygenationDevice_CannulationLocation):
        self._outlet_location = t
    def has_outlet_location(self):
        return self._outlet_location != eExtracorporealMembraneOxygenationDevice_CannulationLocation.NullCannulationLocation

    # Pump
    def has_pump_flow(self):
        return False if self._pump_flow is None else self._pump_flow.is_valid()
    def get_pump_flow(self):
        if self._pump_flow is None:
            self._pump_flow = SEScalarVolumePerTime()
        return self._pump_flow

    # Oxygenator Rates
    def has_carbon_dioxide_rate(self):
        return False if self._carbon_dioxide_rate is None else self._carbon_dioxide_rate.is_valid()
    def get_carbon_dioxide_rate(self):
        if self._carbon_dioxide_rate is None:
            self._carbon_dioxide_rate = SEScalarVolumePerTime()
        return self._carbon_dioxide_rate

    def has_oxygen_rate(self):
        return False if self._oxygen_rate is None else self._oxygen_rate.is_valid()
    def get_oxygen_rate(self):
        if self._oxygen_rate is None:
            self._oxygen_rate = SEScalarVolumePerTime()
        return self._oxygen_rate

    # Oxygenator Diffusion
    def has_carbon_dioxide_membrane_diffusing_capacity(self):
        return False if self._carbon_dioxide_membrane_diffusing_capacity is None else self._carbon_dioxide_membrane_diffusing_capacity.is_valid()
    def get_carbon_dioxide_membrane_diffusing_capacity(self):
        if self._carbon_dioxide_membrane_diffusing_capacity is None:
            self._carbon_dioxide_membrane_diffusing_capacity = SEScalarVolumePerTimePressure()
        return self._carbon_dioxide_membrane_diffusing_capacity

    def has_fraction_of_inspired_oxygen(self):
        return False if self._fraction_of_inspired_oxygen is None else self._fraction_of_inspired_oxygen.is_valid()
    def get_fraction_of_inspired_oxygen(self):
        if self._fraction_of_inspired_oxygen is None:
            self._fraction_of_inspired_oxygen = SEScalar0To1()
        return self._fraction_of_inspired_oxygen

    def has_oxygen_membrane_diffusing_capacity(self):
        return False if self._oxygen_membrane_diffusing_capacity is None else self._oxygen_membrane_diffusing_capacity.is_valid()
    def get_oxygen_membrane_diffusing_capacity(self):
        if self._oxygen_membrane_diffusing_capacity is None:
            self._oxygen_membrane_diffusing_capacity = SEScalarVolumePerTimePressure()
        return self._oxygen_membrane_diffusing_capacity

    def has_supply_pressure(self):
        return False if self._supply_pressure is None else self._supply_pressure.is_valid()
    def get_supply_pressure(self):
        if self._supply_pressure is None:
            self._supply_pressure = SEScalarPressure()
        return self._supply_pressure

    def has_sweep_gas_flow(self):
        return False if self._sweep_gas_flow is None else self._sweep_gas_flow.is_valid()
    def get_sweep_gas_flow(self):
        if self._sweep_gas_flow is None:
            self._sweep_gas_flow = SEScalarVolumePerTime()
        return self._sweep_gas_flow

    # Fluid Administration
    def get_bag_compound(self):
        return self._bag_compound
    def set_bag_compound(self, sc: str):
        self._bag_compound = sc
    def has_bag_compound(self):
        return self._bag_compound is not None

    def has_bag_volume(self):
        return False if self._bag_volume is None else self._bag_volume.is_valid()
    def get_bag_volume(self):
        if self._bag_volume is None:
            self._bag_volume = SEScalarVolume()
        return self._bag_volume

    def has_infuser_rate(self):
        return False if self._infuser_rate is None else self._infuser_rate.is_valid()
    def get_infuser_rate(self):
        if self._infuser_rate is None:
            self._infuser_rate = SEScalarVolumePerTime()
        return self._infuser_rate

    # Liquid Volumes
    def has_drainage_cannula_volume(self):
        return False if self._drainage_cannula_volume is None else self._drainage_cannula_volume.is_valid()
    def get_drainage_cannula_volume(self):
        if self._drainage_cannula_volume is None:
            self._drainage_cannula_volume = SEScalarVolume()
        return self._drainage_cannula_volume

    def has_drainage_limb_volume(self):
        return False if self._drainage_limb_volume is None else self._drainage_limb_volume.is_valid()
    def get_drainage_limb_volume(self):
        if self._drainage_limb_volume is None:
            self._drainage_limb_volume = SEScalarVolume()
        return self._drainage_limb_volume

    def has_infuser_volume(self):
        return False if self._infuser_volume is None else self._infuser_volume.is_valid()
    def get_infuser_volume(self):
        if self._infuser_volume is None:
            self._infuser_volume = SEScalarVolume()
        return self._infuser_volume

    def has_inlet_probe_volume(self):
        return False if self._inlet_probe_volume is None else self._inlet_probe_volume.is_valid()
    def get_inlet_probe_volume(self):
        if self._inlet_probe_volume is None:
            self._inlet_probe_volume = SEScalarVolume()
        return self._inlet_probe_volume

    def has_outlet_probe_volume(self):
        return False if self._outlet_probe_volume is None else self._outlet_probe_volume.is_valid()
    def get_outlet_probe_volume(self):
        if self._outlet_probe_volume is None:
            self._outlet_probe_volume = SEScalarVolume()
        return self._outlet_probe_volume

    def has_oxygenator_liquid_volume(self):
        return False if self._oxygenator_liquid_volume is None else self._oxygenator_liquid_volume.is_valid()
    def get_oxygenator_liquid_volume(self):
        if self._oxygenator_liquid_volume is None:
            self._oxygenator_liquid_volume = SEScalarVolume()
        return self._oxygenator_liquid_volume

    def has_pump_volume(self):
        return False if self._pump_volume is None else self._pump_volume.is_valid()
    def get_pump_volume(self):
        if self._pump_volume is None:
            self._pump_volume = SEScalarVolume()
        return self._pump_volume

    def has_return_cannula_volume(self):
        return False if self._return_cannula_volume is None else self._return_cannula_volume.is_valid()
    def get_return_cannula_volume(self):
        if self._return_cannula_volume is None:
            self._return_cannula_volume = SEScalarVolume()
        return self._return_cannula_volume

    def has_return_limb_volume(self):
        return False if self._return_limb_volume is None else self._return_limb_volume.is_valid()
    def get_return_limb_volume(self):
        if self._return_limb_volume is None:
            self._return_limb_volume = SEScalarVolume()
        return self._return_limb_volume

    # Gas Volumes
    def has_oxygenator_gas_volume(self):
        return False if self._oxygenator_gas_volume is None else self._oxygenator_gas_volume.is_valid()
    def get_oxygenator_gas_volume(self):
        if self._oxygenator_gas_volume is None:
            self._oxygenator_gas_volume = SEScalarVolume()
        return self._oxygenator_gas_volume

    # Resistances
    def has_drainage_cannula_resistance(self):
        return False if self._drainage_cannula_resistance is None else self._drainage_cannula_resistance.is_valid()
    def get_drainage_cannula_resistance(self):
        if self._drainage_cannula_resistance is None:
            self._drainage_cannula_resistance = SEScalarPressureTimePerVolume()
        return self._drainage_cannula_resistance

    def has_drainage_limb_resistance(self):
        return False if self._drainage_limb_resistance is None else self._drainage_limb_resistance.is_valid()
    def get_drainage_limb_resistance(self):
        if self._drainage_limb_resistance is None:
            self._drainage_limb_resistance = SEScalarPressureTimePerVolume()
        return self._drainage_limb_resistance

    def has_oxygenator_resistance(self):
        return False if self._oxygenator_resistance is None else self._oxygenator_resistance.is_valid()
    def get_oxygenator_resistance(self):
        if self._oxygenator_resistance is None:
            self._oxygenator_resistance = SEScalarPressureTimePerVolume()
        return self._oxygenator_resistance

    def has_return_cannula_resistance(self):
        return False if self._return_cannula_resistance is None else self._return_cannula_resistance.is_valid()
    def get_return_cannula_resistance(self):
        if self._return_cannula_resistance is None:
            self._return_cannula_resistance = SEScalarPressureTimePerVolume()
        return self._return_cannula_resistance

    def has_return_limb_resistance(self):
        return False if self._return_limb_resistance is None else self._return_limb_resistance.is_valid()
    def get_return_limb_resistance(self):
        if self._return_limb_resistance is None:
            self._return_limb_resistance = SEScalarPressureTimePerVolume()
        return self._return_limb_resistance