# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

from pulse.cdm.bind.ExtracorporealMembraneOxygenationDeviceActions_pb2 import ExtracorporealMembraneOxygenationDeviceActionData, ExtracorporealMembraneOxygenationDeviceConfigurationData
from pulse.cdm.extracorporeal_membrane_oxygenation_device_actions import SEExtracorporealMembraneOxygenationDeviceAction, SEExtracorporealMembraneOxygenationDeviceConfiguration
from pulse.cdm.io.extracorporeal_membrane_oxygenation_device import serialize_extracorporeal_membrane_oxygenation_device_settings_to_bind
from pulse.cdm.io.equipment_actions import serialize_equipment_action_from_bind, \
                                           serialize_equipment_action_to_bind

def serialize_extracorporeal_membrane_oxygenation_device_action_to_bind(src: SEExtracorporealMembraneOxygenationDeviceAction, dst:ExtracorporealMembraneOxygenationDeviceActionData):
    serialize_equipment_action_to_bind(src,dst.EquipmentAction)

def serialize_extracorporeal_membrane_oxygenation_device_action_from_bind(src: ExtracorporealMembraneOxygenationDeviceActionData, dst: SEExtracorporealMembraneOxygenationDeviceAction):
    serialize_equipment_action_from_bind(src.EquipmentAction, dst)

def serialize_extracorporeal_membrane_oxygenation_device_configuration_to_bind(src: SEExtracorporealMembraneOxygenationDeviceConfiguration, dst: ExtracorporealMembraneOxygenationDeviceConfigurationData):
    serialize_extracorporeal_membrane_oxygenation_device_action_to_bind(src, dst.ExtracorporealMembraneOxygenationDeviceAction)
    if src.has_settings_file():
        dst.SettingsFile = src.get_settings_file()
    elif src.has_settings():
        serialize_extracorporeal_membrane_oxygenation_device_settings_to_bind(src.get_settings(), dst.Settings)

def serialize_extracorporeal_membrane_oxygenation_device_configuration_from_bind(src: ExtracorporealMembraneOxygenationDeviceConfigurationData, dst: SEExtracorporealMembraneOxygenationDeviceConfiguration):
    serialize_extracorporeal_membrane_oxygenation_device_action_from_bind(src.ExtracorporealMembraneOxygenationDeviceAction, dst)
    raise Exception("serialize_extracorporeal_membrane_oxygenation_device_configuration_from_bind not implemented")