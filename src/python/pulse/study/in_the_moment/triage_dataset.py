# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import abc
import dataframe_image as dfi
import json
import logging
import pandas as pd

from pathlib import Path
from typing import List

import PyPulse
from pulse.cdm.engine import SEAction, SEDataRequest
from pulse.cdm.physiology import eHeartRhythm
from pulse.cdm.scalars import PressureUnit, FrequencyUnit, VolumePerTimeUnit, VolumeUnit, TimeUnit
from pulse.cdm.utils.markdown import table


_log = logging.getLogger("pulse")

class PulseData:
    __slots__ = ["_values", "_data_requests"]

    def __init__(self):
        self._values = None
        # Make sure the accessor methods below are in sync with this order and units
        # !!! ALSO UPDATE THE DEATH CHECKER !!!
        self._data_requests = [
            SEDataRequest.create_physiology_request("HeartRate", unit=FrequencyUnit.Per_min),
            SEDataRequest.create_physiology_request("HeartRhythm"),
            SEDataRequest.create_physiology_request("CardiacOutput", unit=VolumePerTimeUnit.L_Per_min),
            SEDataRequest.create_physiology_request("ArterialPressure", unit=PressureUnit.mmHg),
            SEDataRequest.create_physiology_request("MeanArterialPressure", unit=PressureUnit.mmHg),
            SEDataRequest.create_physiology_request("SystolicArterialPressure", unit=PressureUnit.mmHg),
            SEDataRequest.create_physiology_request("DiastolicArterialPressure", unit=PressureUnit.mmHg),
            SEDataRequest.create_physiology_request("BloodVolume", unit=VolumeUnit.mL),
            SEDataRequest.create_physiology_request("TotalHemorrhageRate", unit=VolumePerTimeUnit.mL_Per_min),
            SEDataRequest.create_physiology_request("TotalHemorrhagedVolume", unit=VolumeUnit.mL),
            SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min),
            SEDataRequest.create_physiology_request("EndTidalCarbonDioxidePressure", unit=PressureUnit.mmHg),
            SEDataRequest.create_physiology_request("OxygenSaturation"),
            SEDataRequest.create_physiology_request("PeripheralPerfusionIndex"),
            SEDataRequest.create_liquid_compartment_substance_request("BrainVasculature",
                                                                      "Oxygen", "PartialPressure",
                                                                      unit=PressureUnit.mmHg),
        ]

    @property
    def data_requests(self): return self._data_requests

    def set_values(self, values: list):
        self._values = values

    def _get_value(self, idx, dr_unit, to_unit):
        if to_unit == dr_unit:
            return self._values[idx]
        return PyPulse.convert(self._values[idx],
                               dr_unit.get_string(),
                               to_unit.get_string())

    def get_time(self, unit: TimeUnit):
        return self._get_value(0, TimeUnit.s, unit)

    def get_hr(self, unit: FrequencyUnit):
        return self._get_value(1, FrequencyUnit.Per_min, unit)

    def get_heart_rhythm(self):
        return eHeartRhythm(self._values[2])

    def get_cardiac_output(self, unit: VolumePerTimeUnit):
        return self._get_value(3, VolumePerTimeUnit.L_Per_min, unit)

    def get_arterial_pressure(self, unit: PressureUnit):
        return self._get_value(4, PressureUnit.mmHg, unit)

    def get_map(self, unit: PressureUnit):
        return self._get_value(5, PressureUnit.mmHg, unit)

    def get_systolic_pressure(self, unit: PressureUnit):
        return self._get_value(6, PressureUnit.mmHg, unit)

    def get_diastolic_pressure(self, unit: PressureUnit):
        return self._get_value(7, PressureUnit.mmHg, unit)

    def get_blood_volume(self, unit: VolumeUnit):
        return self._get_value(8, VolumeUnit.mL, unit)

    def get_hemorrhage_rate(self, unit: VolumePerTimeUnit):
        return self._get_value(9, VolumePerTimeUnit.mL_Per_min, unit)

    def get_hemorrhaged_volume(self, unit: VolumeUnit):
        return self._get_value(10, VolumeUnit.mL, unit)

    def get_rr(self, unit: FrequencyUnit):
        return self._get_value(11, FrequencyUnit.Per_min, unit)

    def get_etco2(self, unit: PressureUnit):
        return self._get_value(12, PressureUnit.mmHg, unit)

    def get_spo2(self):
        return self._values[13]

    def get_ppi(self):
        return self._values[14]

    def get_brain_o2_pp(self, unit: PressureUnit):
        return self._get_value(15, PressureUnit.mmHg, unit)


class TriageDataset(metaclass=abc.ABCMeta):

    @abc.abstractmethod
    def generate_dataset(self, population_size: int):
        pass

    @abc.abstractmethod
    def injury_description(self,
                           injuries: List[dict],
                           vitals: dict) -> List[str]:
        pass

    @staticmethod
    def vitals_description(vitals: dict) -> List[str]:
        pass

    @abc.abstractmethod
    def injury_actions(self, injuries: list) -> List[SEAction]:
        pass

    @abc.abstractmethod
    def calculate_triage_vitals(self, synthetic_patient: dict, active_events: dict, pulse_data: PulseData):
        pass

    @abc.abstractmethod
    def injury_interventions(self, synthetic_injuries: list, pulse_injuries: list, vitals: dict):
        pass


def convert_keys_to_int(obj):
    new_obj = {}
    for k, v in obj.items():
        try:
            new_obj[int(k)] = v
        except ValueError:
            new_obj[k] = v
    return new_obj


def create_report(basename: str, data, fields, headings, widths=None):
    align = []
    for i in range(len(fields)):
        align.append(('^', '^'))
    f = open(str(basename) + ".md", "w")
    table(f, data, fields, headings, align)
    f.close()

    # Write out table as png
    wrapped_headers = headings  # ["<br>".join(textwrap.wrap(h, width=20)) for h in headings]
    df = pd.DataFrame(data, columns=wrapped_headers)
    df.style.format(escape="html")  # Actually wrap column names
    df_styler = df.style.hide(axis="index") \
        .set_properties(subset=wrapped_headers[1:], **{'text-align': 'center'}) \
        .set_properties(subset=[wrapped_headers[0]], **{'text-align': 'left'}) \
        .set_properties(**{'border': '1px black solid'})
    if widths:
        for i, width in enumerate(widths):
            df_styler = df_styler.set_properties(subset=wrapped_headers[i], **{'width': width})
    df_styler.set_table_styles(table_styles=[
        {'selector': 'th.col_heading', 'props': 'text-align: center; border: 1px black solid;'},
    ], overwrite=False)
    img_filename = str(basename) + ".png"
    _log.info(f"Writing {img_filename}")
    dfi.export(df_styler, img_filename, table_conversion='chrome', chrome_path=None, fontsize=4, max_cols=200, max_rows=200, dpi=600)


# Load the versioned dataset and update the json to the latest structure
def upgrade_mhsrs2025(filename: Path):
    with open(filename, 'r') as ef:
        eval_study = json.load(ef)
    _log.info(f"There are {len(eval_study)} casualties in {filename}")
    pulse_casualties = 0
    for pid, run in eval_study.items():
        # Update the specification
        spec = run["specification"]
        # This dataset removed non pulse compatible patients
        # So mark all patients in this set are Pulse compatible
        spec["pulse"] = True
        # Add units to keys
        if "age" in spec:
            spec["age_yr"] = spec["age"]
            spec.pop("age", None)
        if "height" in spec:
            spec["height_cm"] = spec["height"]
            spec.pop("height", None)
        if "heart_rate" in spec:
            spec["heart_rate_bpm"] = spec["heart_rate"]
            spec.pop("heart_rate", None)

        run.pop("final", None)
        run.pop("death", None)

        visits = run["visits"]
        if len(visits) == 0:
            visits["15.0"] = {"triage": {"tags": {"bcd_sieve": {"color": "Black",
                                                                "reason": "Death"},
                                                  "salt": {"color": "Black",
                                                           "reason": "Death"},
                                                  "start": {"color": "Black",
                                                            "reason": "Death"}}}}
        else:
            for time_s, visit in visits.items():
                visit.pop("intervention", None)
                triage = visit["triage"]
                vitals = triage["vitals"]
                if "age" in vitals:
                    vitals["age_yr"] = vitals["age"]
                    vitals.pop("age", None)

                vitals.pop("iss", None)
                vitals.pop("visible_hemorrhage_severity", None)
                # I could transfer these to tag protocols... but I don't think they are needed for making plots
                vitals.pop("interventions", None)
                vitals.pop("major_injuries", None)
                vitals.pop("survivable_injuries", None)

                tags = triage["tags"]
                if "start_color" in tags:
                    bcd_sieve = {"color": tags["bcd_sieve"], "reason": tags["bcd_sieve_reason"]}
                    salt = {"color": tags["salt"], "reason": tags["salt_reason"]}
                    start = {"color": tags["start"], "reason": tags["start_reason"]}
                    # No observations or interventions per protocol
                    tags.clear()
                    tags["bcd_sieve"] = bcd_sieve
                    tags["salt"] = salt
                    tags["start"] = start

    # Replace the file we loaded
    _log.info(f"Writing updated dict to {filename}...")
    with open(filename, 'w') as f:
        json.dump(eval_study, f, indent=2)


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format='%(asctime)s -  %(message)s', datefmt='%Y-%m-%d %H:%M:%S')
    upgrade_mhsrs2025(Path("./test_results/itm/mhsrs2025_triage_study/10000_casualties.json"))