# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

from pulse.engine.PulseEngine import PulseEngine
from pulse.cdm.extracorporeal_membrane_oxygenation_device import \
    SEExtracorporealMembraneOxygenationDeviceSettings, eExtracorporealMembraneOxygenationDevice_CannulationLocation
from pulse.cdm.extracorporeal_membrane_oxygenation_device_actions import SEExtracorporealMembraneOxygenationDeviceConfiguration
from pulse.cdm.scalars import FrequencyUnit, MassUnit, MassPerVolumeUnit, \
    PressureUnit, PressureTimePerVolumeUnit, VolumeUnit, \
    VolumePerTimeMassUnit, VolumePerTimeUnit
from pulse.cdm.engine import SEDataRequest, SEDataRequestManager


def HowTo_ExtracorporealMembraneOxygenationDevice():
    pulse = PulseEngine()
    pulse.set_log_filename("./test_results/howto/HowTo_ExtracorporealMembraneOxygenationDevice.py.log")
    pulse.log_to_console(True)

    data_requests = [
        SEDataRequest.create_physiology_request("BloodPH"),
        SEDataRequest.create_physiology_request("BloodVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_physiology_request("CardiacOutput", unit=VolumePerTimeUnit.L_Per_min),
        SEDataRequest.create_physiology_request("EndTidalCarbonDioxidePressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("HeartRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("Hematocrit"),
        SEDataRequest.create_physiology_request("OxygenSaturation"),
        SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("SystolicArterialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("DiastolicArterialPressure", unit=PressureUnit.mmHg),
        SEDataRequest.create_physiology_request("TidalVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_physiology_request("TotalPulmonaryVentilation", unit=VolumePerTimeUnit.L_Per_min),
        SEDataRequest.create_substance_request("Bicarbonate", "BloodConcentration", unit=MassPerVolumeUnit.g_Per_L),
        SEDataRequest.create_substance_request("CarbonDioxide", "AlveolarTransfer", unit=VolumePerTimeUnit.mL_Per_s),
        SEDataRequest.create_substance_request("Oxygen", "AlveolarTransfer", unit=VolumePerTimeUnit.mL_Per_s),
        SEDataRequest.create_substance_request("Sodium", "BloodConcentration", unit=MassPerVolumeUnit.g_Per_L),
        SEDataRequest.create_substance_request("Sodium", "Clearance-RenalClearance",
                                               unit=VolumePerTimeMassUnit.mL_Per_min_kg),
        SEDataRequest.create_substance_request("Sodium", "MassInBody", unit=MassUnit.g),
        SEDataRequest.create_liquid_compartment_substance_request("Aorta", "CarbonDioxide", "PartialPressure",
                                                                  unit=PressureUnit.mmHg),
        SEDataRequest.create_liquid_compartment_substance_request("Aorta", "Oxygen", "PartialPressure",
                                                                  unit=PressureUnit.mmHg),
        # ECMO Data
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("BloodFlow",
                                                                                unit=VolumePerTimeUnit.L_Per_min),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("DrainagePressure",
                                                                                unit=PressureUnit.mmHg),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("InletOxygenSaturation"),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("OutletOxygenSaturation"),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("MembraneLungOxygenContribution",
                                                                                unit=VolumePerTimeUnit.mL_Per_min),
        SEDataRequest.create_extracorporeal_membrane_oxygenation_device_request("MembraneLungCarbonDioxideContribution",
                                                                                unit=VolumePerTimeUnit.mL_Per_min),
        # ECMO Compartments
        SEDataRequest.create_liquid_compartment_request("ExtracorporealMembraneOxygenationDeviceOxygenatorLiquid",
                                                        "InFlow", unit=VolumePerTimeUnit.mL_Per_s),
        SEDataRequest.create_liquid_compartment_request("ExtracorporealMembraneOxygenationDeviceOxygenatorLiquid",
                                                        "OutFlow", unit=VolumePerTimeUnit.mL_Per_s),
        SEDataRequest.create_liquid_compartment_substance_request(
            "ExtracorporealMembraneOxygenationDeviceOxygenatorLiquid", "Sodium", "Concentration",
            unit=MassPerVolumeUnit.g_Per_dL),
        SEDataRequest.create_liquid_compartment_substance_request("VenaCava", "Sodium", "Concentration",
                                                                  unit=MassPerVolumeUnit.g_Per_dL),
        SEDataRequest.create_liquid_compartment_substance_request("Aorta", "Sodium", "Concentration",
                                                                  unit=MassPerVolumeUnit.g_Per_dL),
    ]

    data_mgr = SEDataRequestManager(data_requests)
    data_mgr.set_results_filename("./test_results/howto/HowTo_ExtracorporealMembraneOxygenationDevice.py.csv")

    # Load the initial patient state
    if not pulse.serialize_from_file("./states/StandardMale@0s.json", data_mgr):
        print("Unable to load initial state file")
        return

    # Run for 30s to establish baseline
    pulse.advance_time_s(30)
    results = pulse.pull_data()
    data_mgr.to_console(results)

    # Setup a VV ECMO device for respiratory support
    cfg = SEExtracorporealMembraneOxygenationDeviceConfiguration()
    settings = cfg.get_settings()
    settings.set_inlet_location(eExtracorporealMembraneOxygenationDevice_CannulationLocation.RightFemoralVein)
    settings.set_outlet_location(eExtracorporealMembraneOxygenationDevice_CannulationLocation.InternalJugular)
    settings.get_pump_flow().set_value(4.5, VolumePerTimeUnit.L_Per_min)
    settings.get_oxygen_rate().set_value(250, VolumePerTimeUnit.mL_Per_min)
    settings.get_carbon_dioxide_rate().set_value(200, VolumePerTimeUnit.mL_Per_min)

    # Provide blood
    settings.get_bag_volume().set_value(500, VolumeUnit.mL)
    settings.get_infuser_rate().set_value(100.0, VolumePerTimeUnit.mL_Per_hr)
    settings.set_bag_compound("Blood")

    # Set volumes
    settings.get_drainage_cannula_volume().set_value(40, VolumeUnit.mL)
    settings.get_return_cannula_volume().set_value(50, VolumeUnit.mL)
    settings.get_drainage_limb_volume().set_value(100, VolumeUnit.mL)
    settings.get_return_limb_volume().set_value(120, VolumeUnit.mL)
    settings.get_infuser_volume().set_value(1000, VolumeUnit.mL)
    settings.get_pump_volume().set_value(200, VolumeUnit.mL)
    settings.get_oxygenator_liquid_volume().set_value(300, VolumeUnit.mL)
    settings.get_inlet_probe_volume().set_value(5, VolumeUnit.mL)
    settings.get_outlet_probe_volume().set_value(5, VolumeUnit.mL)

    # Set resistances
    settings.get_drainage_cannula_resistance().set_value(1.0, PressureTimePerVolumeUnit.mmHg_s_Per_mL)
    settings.get_drainage_limb_resistance().set_value(0.5, PressureTimePerVolumeUnit.mmHg_s_Per_mL)
    settings.get_oxygenator_resistance().set_value(0.1, PressureTimePerVolumeUnit.mmHg_s_Per_mL)
    settings.get_return_cannula_resistance().set_value(1.0, PressureTimePerVolumeUnit.mmHg_s_Per_mL)
    settings.get_return_limb_resistance().set_value(0.5, PressureTimePerVolumeUnit.mmHg_s_Per_mL)

    pulse.process_action(cfg)

    # Run for 60s with VV ECMO
    pulse.advance_time_s(60)
    results = pulse.pull_data()
    data_mgr.to_console(results)

    # Change to a VA ECMO device for cardiac and respiratory support
    settings.set_inlet_location(eExtracorporealMembraneOxygenationDevice_CannulationLocation.RightFemoralVein)
    settings.set_outlet_location(
        eExtracorporealMembraneOxygenationDevice_CannulationLocation.CarotidArtery)  # Change to arterial return
    settings.get_pump_flow().set_value(1.0, VolumePerTimeUnit.L_Per_min)
    settings.get_oxygen_rate().set_value(100, VolumePerTimeUnit.mL_Per_min)
    settings.get_carbon_dioxide_rate().set_value(50, VolumePerTimeUnit.mL_Per_min)

    # Provide saline instead of blood
    settings.get_bag_volume().set_value(500, VolumeUnit.mL)
    settings.get_infuser_rate().set_value(50.0, VolumePerTimeUnit.mL_Per_hr)
    settings.set_bag_compound("Saline")

    pulse.process_action(cfg)

    # Run for 60s with VA ECMO
    pulse.advance_time_s(60)
    results = pulse.pull_data()
    data_mgr.to_console(results)

    print("Finished")


HowTo_ExtracorporealMembraneOxygenationDevice()
