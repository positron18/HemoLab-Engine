# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.
from pulse.cdm.engine import SEDataRequestManager, SEDataRequest
from pulse.cdm.enums import eSerializationFormat
from pulse.cdm.patient_actions import SEThermalBurn, SEBurnWound, eThermalBurn_Compartment
from pulse.cdm.scalars import FrequencyUnit, PressureUnit, VolumeUnit, PowerUnit
from pulse.engine.PulseEngine import PulseEngine

def HowTo_ThermalBurn():
    pulse = PulseEngine()
    pulse.set_log_filename("./test_results/howto/HowTo_ThermalBurn.py/HowTo_ThermalBurn.log")
    pulse.log_to_console(True)

    data_requests = [
        SEDataRequest.create_physiology_request("HeartRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("MeanArterialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("OxygenSaturation"),
        SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("BloodVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_physiology_request("TotalMetabolicRate", unit=PowerUnit.W),
        SEDataRequest.create_physiology_request("ExtracellularFluidVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_action_data_request("ThermalBurn", "TotalBodySurfaceArea"),
        SEDataRequest.create_action_data_request("ThermalBurn", "TotalWeightedSeverity"),
    ]
    data_req_mgr = SEDataRequestManager(data_requests)
    # NOTE: If No data requests are being provided, Pulse will return the default vitals data
    # In addition to getting this data back via this API
    # You can have Pulse write the data you have requested to a CSV file
    data_req_mgr.set_results_filename("./test_results/howto/HowTo_ThermalBurn.py/HowTo_ThermalBurn.csv")

    # NOTE: No data requests are being provided, so Pulse will return the default vitals data
    if not pulse.serialize_from_file("./states/StandardMale@0s.json", data_req_mgr):
        print("Unable to load initial state file")
        return

    # Get some data from the engine
    pulse.pull_data()
    pulse.print_results()

    burn = SEThermalBurn()
    w = burn.get_wound(eThermalBurn_Compartment.LeftHand)
    w.get_surface_area_fraction().set_value(0.5)
    w.get_severity().set_value(0.6)
    pulse.process_action(burn)

    # Advance some time and print out the vitals
    pulse.advance_time_s(300)
    pulse.pull_data()
    pulse.print_results()

HowTo_ThermalBurn()
