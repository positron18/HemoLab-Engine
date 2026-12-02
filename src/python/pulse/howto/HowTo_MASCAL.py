# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import logging

from pulse.cdm.engine import SEDataRequest, SEDataRequestManager
from pulse.cdm.patient_actions import (
    SEAirwayObstruction,
    SEHemorrhage,
    SEThermalBurn,
    eAirwayObstructionResistanceType,
    eHemorrhage_Compartment,
    eThermalBurn_Compartment,
)
from pulse.cdm.scalars import (
    ElectricPotentialUnit,
    FrequencyUnit,
    PressureUnit,
    TemperatureUnit,
    VolumePerTimeUnit,
    VolumeUnit,
)
from pulse.engine.PulseEngine import PulseEngine

_log = logging.getLogger("pulse")


def data_reqs():
    return [
        SEDataRequest.create_physiology_request(
            "HeartRate", unit=FrequencyUnit.Per_min
        ),
        SEDataRequest.create_physiology_request(
            "ArterialPressure", unit=PressureUnit.mmHg
        ),
        SEDataRequest.create_physiology_request(
            "MeanArterialPressure", unit=PressureUnit.mmHg
        ),
        SEDataRequest.create_physiology_request(
            "SystolicArterialPressure", unit=PressureUnit.mmHg
        ),
        SEDataRequest.create_physiology_request(
            "DiastolicArterialPressure", unit=PressureUnit.mmHg
        ),
        SEDataRequest.create_physiology_request("OxygenSaturation"),
        SEDataRequest.create_physiology_request(
            "EndTidalCarbonDioxidePressure", unit=PressureUnit.mmHg
        ),
        SEDataRequest.create_physiology_request(
            "RespirationRate", unit=FrequencyUnit.Per_min
        ),
        SEDataRequest.create_physiology_request(
            "SkinTemperature", unit=TemperatureUnit.C
        ),
        SEDataRequest.create_physiology_request(
            "CardiacOutput", unit=VolumePerTimeUnit.L_Per_min
        ),
        SEDataRequest.create_physiology_request("BloodVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_ecg_request(
            "Lead3ElectricPotential", unit=ElectricPotentialUnit.mV
        ),
        SEDataRequest.create_gas_compartment_substance_request(
            "Trachea", "CarbonDioxide", "PartialPressure", unit=PressureUnit.mmHg
        ),
        SEDataRequest.create_physiology_request(
            "TotalHemorrhageRate", unit=VolumePerTimeUnit.mL_Per_min
        ),
        SEDataRequest.create_physiology_request(
            "TotalHemorrhagedVolume", unit=VolumeUnit.mL
        ),
        SEDataRequest.create_physiology_request(
            "ExtracellularFluidVolume", unit=VolumeUnit.mL
        ),
        SEDataRequest.create_action_data_request("ThermalBurn", "TotalBodySurfaceArea"),
        SEDataRequest.create_action_data_request(
            "ThermalBurn", "TotalWeightedSeverity"
        ),
    ]


def how_to_mass_casualty():
    pts = [PulseEngine() for _ in range(4)]
    for i in range(len(pts)):
        pts[i].set_log_filename(f"./test_results/howto/HowTo_MASCAL/soldier_{i}.log")
        mgr = SEDataRequestManager(data_reqs())
        mgr.set_results_filename(
            f"./test_results/howto/HowTo_MASCAL/soldier_{i}_results.csv"
        )
        if not pts[i].serialize_from_file("./states/Soldier@0s.json", mgr):
            print(f"Engine {i} failed to initialize")

    airway_obstruction = SEAirwayObstruction()
    airway_obstruction.set_comment("Patient's airways are obstructed")
    airway_obstruction.get_severity().set_value(0.7)
    airway_obstruction.set_resistance_Type(eAirwayObstructionResistanceType.Oscillating)
    pts[0].process_action(airway_obstruction)

    hemorrhage = SEHemorrhage()
    hemorrhage.set_comment("Laceration to the leg")
    hemorrhage.set_compartment(eHemorrhage_Compartment.RightLeg)
    hemorrhage.get_severity().set_value(0.8)
    pts[2].process_action(hemorrhage)

    burn = SEThermalBurn()
    w = burn.get_wound(eThermalBurn_Compartment.LeftHand)
    w.get_surface_area_fraction().set_value(0.5)
    w.get_severity().set_value(0.6)
    pts[3].process_action(burn)

    t_max = 20 * 60
    for t in range(t_max):
        print(f"\rt={t}/{t_max}", end="")
        for pt in pts:
            pt.advance_time_s(1)
            pt.pull_data()
    print()


def main():
    logging.basicConfig(level=logging.INFO, format="%(levelname)s: %(message)s")
    how_to_mass_casualty()


if __name__ == "__main__":
    main()

