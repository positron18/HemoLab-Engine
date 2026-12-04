# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

from pulse.cdm.equipment_actions import SEEquipmentAction
from pulse.cdm.extracorporeal_membrane_oxygenation_device import SEExtracorporealMembraneOxygenationDeviceSettings, eSwitch
from pulse.cdm.scalars import SEScalarPressure, SEScalar0To1, SEScalarTime, \
                              SEScalarFrequency, SEScalarVolumePerTime, SEScalarVolume
from enum import Enum


class SEExtracorporealMembraneOxygenationDeviceAction(SEEquipmentAction):
    def __init__(self):
        super().__init__()


class SEExtracorporealMembraneOxygenationDeviceConfiguration(SEExtracorporealMembraneOxygenationDeviceAction):
    __slots__ = ["_settings_file",
                 "_settings"]

    def __init__(self):
        super().__init__()
        self._settings_file = None
        self._settings = None

    def clear(self):
        self._settings_file = None
        self._settings = None

    def copy(self, src):
        if not isinstance(src, SEExtracorporealMembraneOxygenationDeviceConfiguration):
            raise Exception("Provided argument must be a SEExtracorporealMembraneOxygenationDeviceConfiguration")
        self.clear()
        self._settings_file = src._settings_file
        if src.has_settings():
            self.get_settings().copy(src._settings)

    def is_valid(self):
        return self.has_settings() or self.has_settings_file()

    def is_active(self):
        return True

    def has_settings_file(self):
        return self._settings_file is not None
    def get_settings_file(self):
        return self._settings_file
    def set_settings_file(self, filename: str):
        self._settings_file = filename

    def has_settings(self):
        return self._settings is not None
    def get_settings(self):
        if self._settings is None:
            self._settings = SEExtracorporealMembraneOxygenationDeviceSettings()
        return self._settings
