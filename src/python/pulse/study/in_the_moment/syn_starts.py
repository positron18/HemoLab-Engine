# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import json
from pathlib import Path

from generate_dataset.triage_validator import STARTTriageValidator

def main():
    validator = STARTTriageValidator()

    """
    with open("../../datasets/Syn-STARTS_datasets/all_scenarios.json", 'r') as file:
        all_scenarios = json.load(file)
    for scenario in all_scenarios:
        validator.validate(scenario)
    """

    pulse_casualties_filename = Path("./test_results/itm/triage_study/10000_casualties.json")
    with open(pulse_casualties_filename, 'r') as file:
        pulse_casualties = json.load(file)

    # Validation counts, should equal the number of tagged pulse casualties
    num_pulse_casualties = 0
    correct_tags = 0
    plausible_vitals = 0
    consistent_narrative = 0
    for id, casualty in pulse_casualties.items():
        if not casualty["specification"]["pulse"]:
            continue  # Pulse did not simulate this casualty
        num_pulse_casualties += 1
        triage_at_15m_from_injury = casualty["visits"]["15"]["triage"]
        pulse_vitals = triage_at_15m_from_injury["vitals"]
        pulse_start_tag = triage_at_15m_from_injury["tags"]["start"]["color"]

        descriptions = set()
        descriptions.update(triage_at_15m_from_injury["injury_description"])
        descriptions.update(triage_at_15m_from_injury["vitals_description"])
        tags = triage_at_15m_from_injury["tags"]
        for tag in tags.values():
            descriptions.update(tag["observations"])
            for i in tag["interventions"]["injuries"]:
                if i["treated"]:
                    descriptions.update(i["description"])

        # Translate pulse information to SynSTARTS structure
        def breathing_after_maneuver(observations: set):
            for observation in observations:
                if "Reposition" in observation:
                    if "did not" in observation:
                        vitals_info["respirations"]["breathing_after_maneuver"] = False
                    else:
                        vitals_info["respirations"]["breathing_after_maneuver"] = True

        respiration_rate = pulse_vitals["respiratory_rate_bpm"]
        if respiration_rate == 0:
            respiration_rate = None

        vitals_info = {"can_walk": pulse_vitals["ambulatory"],
                       "respirations": {
                           "rate" : respiration_rate,
                           "initial_breathing": pulse_vitals["breathing"],
                            },
                       "perfusion": {
                           "capillary_refill_seconds": 1 if pulse_vitals["healthy_capillary_refill_time"] else 3,
                           "radial_pulse_present": pulse_vitals["peripheral_pulse"],
                            },
                       "mental_status": {
                           "obeys_commands": True if pulse_vitals["avpu"] == "Alert" else False,
                            }
                       }
        breathing_after_maneuver(descriptions)

        syn_starts = {"triage_tag": pulse_start_tag,
                      "patient_description": (" ".join(descriptions)),
                      "vitals_info": vitals_info
                     }
        # Look for and debug a specific case
        #if id == '25':
        #    print("Here")
        result = validator.validate(syn_starts)
        if result["triage_validation"]["is_correct"]:
            correct_tags += 1
        else:
            pass # Here to catch breakpoints in PyCharm
        if result["plausibility_validation"]["is_plausible"]:
            plausible_vitals += 1
        else:
            print(f"Vitals plausibility validation failed for {id}")
            for error in result["plausibility_validation"]["errors"]:
                print(f"\t{error}")
        if result["narrative_consistency_validation"]["is_consistent"]:
            consistent_narrative += 1
        else:
            # pass # Here to catch breakpoints in PyCharm
            print(f"Narrative consistency validation failed for {id}")
            for error in result["narrative_consistency_validation"]["errors"]:
                print(f"\t{error}")

    print(f"{correct_tags} casualties were tagged correctly out of {num_pulse_casualties}. {(correct_tags/num_pulse_casualties*100):.1f}%")
    print(f"{plausible_vitals} casualties have plausible vitals out of {num_pulse_casualties}. {(plausible_vitals/num_pulse_casualties*100):.1f}%")
    print(f"{consistent_narrative} casualties have a consistent narrative out of {num_pulse_casualties}. {(consistent_narrative/num_pulse_casualties*100):.1f}%")



if __name__ == "__main__":
    main()
