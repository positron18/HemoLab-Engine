# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.
import logging

from pulse.cdm.engine import eEvent, SEDataRequest, SEDataRequestManager, SELiquidCompartmentsSubstanceModification
from pulse.cdm.scalars import FrequencyUnit, VolumeUnit, MassUnit, MassPerVolumeUnit, SEScalarMass
from pulse.engine.PulseEngine import PulseEngine

_log = logging.getLogger("pulse")


def how_to_deposit_mass():
    pulse = PulseEngine()
    pulse.set_log_filename("./test_results/howto/HowTo_DepositMass.py/HowTo_DepositMass.py.log")
    pulse.log_to_console(True)

    sub_name = "Fentanyl"
    data_requests = [
        SEDataRequest.create_physiology_request("RespirationRate", unit=FrequencyUnit.Per_min),
        SEDataRequest.create_physiology_request("TidalVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_physiology_request("TotalLungVolume", unit=VolumeUnit.mL),
        SEDataRequest.create_liquid_compartment_substance_request("LeftLungTissueIntracellular",
                                                                  sub_name, "Mass", unit=MassUnit.ug),
        SEDataRequest.create_liquid_compartment_substance_request("RightLungTissueIntracellular",
                                                                  sub_name, "Mass", unit=MassUnit.ug),
        SEDataRequest.create_liquid_compartment_substance_request("LeftLungTissueIntracellular",
                                                                  sub_name, "MassDeposited", unit=MassUnit.ug),
        SEDataRequest.create_liquid_compartment_substance_request("RightLungTissueIntracellular",
                                                                  sub_name, "MassDeposited", unit=MassUnit.ug),
        SEDataRequest.create_substance_request(sub_name, "PlasmaConcentration", MassPerVolumeUnit.ug_Per_L),
        SEDataRequest.create_liquid_compartment_substance_request("BrainTissueIntracellular",
                                                                  sub_name, "Concentration", unit=MassPerVolumeUnit.ug_Per_mL),
    ]
    data_req_mgr = SEDataRequestManager(data_requests)
    data_req_mgr.set_results_filename("./test_results/howto/HowTo_DepositMass.py/HowTo_DepositMass.py.csv")
    # NOTE: No data requests are being provided, so Pulse will return the default vitals data
    if not pulse.serialize_from_file("./states/StandardMale@0s.json", data_req_mgr):
        print("Unable to load initial state file")
        return

    lcsm = SELiquidCompartmentsSubstanceModification()
    lcsm.get_modifier("LeftLungTissueIntracellular", sub_name).mass_increment.set_value(0.063, MassUnit.ug)
    lcsm.get_modifier("RightLungTissueIntracellular", sub_name).mass_increment.set_value(0.075, MassUnit.ug)
    # Get some data from the engine
    tgt_breaths = 30
    while tgt_breaths > 0:
        pulse.advance_time()
        events = pulse.pull_active_events()
        for ec in events:
            if ec.event == eEvent.StartOfInhale:
                tgt_breaths -= 1
                _log.info("Start of Inhale")
                pulse.process_action(lcsm)

    pulse.pull_data()
    pulse.print_results()


def main():
    logging.basicConfig(level=logging.INFO, format='%(levelname)s: %(message)s')
    how_to_deposit_mass()


if __name__ == "__main__":
    main()

