# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import abc

from enum import Enum
from typing import List


class AVPU(str, Enum):
    Alert = "Alert"
    Voice = "Voice"
    Pain = "Pain"
    Unresponsive = "Unresponsive"


class TriageColor(str, Enum):
    Green = "Green"
    Yellow = "Yellow"
    Red = "Red"
    Black = "Black"


class TriageTag:
    __slots__ = ["_color", "_reason", "_observations"]

    def __init__(self):
        self._color = None
        self._reason = None
        self._observations = []

    def apply(self, t: TriageColor, reason: str):
        if self._color is None:
            self._color = t
            self._reason = reason
            self._observations.append(reason)
            return

        elif self._color == TriageColor.Yellow:
            if t == TriageColor.Red or TriageColor.Black:
                self._color = t
                self._reason = reason
            self._observations.append(reason)
            return

        elif self._color == TriageColor.Red:
            if t == TriageColor.Black:
                self._color = t
                self._reason = reason

        self._observations.append(reason)

    def observation(self, feature: str):
        self._observations.append(feature)

    @property
    def color(self): return self._color

    @property
    def reason(self): return self._reason

    @property
    def observations(self): return self._observations


def intervention_description(interventions: dict):
    """
    Adds a text description to all interventions that were applied to the casualty
    """

    def _injury_status(name: str, treated: bool, controlled: bool):
        determiner = "An" if name.lower()[0] in "aeiou" else "A"
        if treated and controlled:
            return f"{determiner} {name} was treated and is controlled."
        elif treated and not controlled:
            return f"{determiner} {name} was treated but is not controlled."
        elif not treated and not controlled:
            return f"{determiner} {name} was not treated and is not controlled."
        else:
            return f"{determiner} {name} was not treated but is controlled."

    for i in interventions["injuries"]:
        if "airway obstruction" not in i["name"]:
            i["description"] = [_injury_status(i["name"], i["treated"], i["controlled"])]
        else:
            description = []
            if i["treated"] and i["controlled"]:
                description.append("Repositioning their airway resulted in spontaneous breathing.")
                description.append("The casualty is now breathing.")
            else:
                description.append("Repositioning their airway did not help breathing.")
                description.append("The casualty is still not breathing.")
            i["description"] = description


def perform_interventions(vitals: dict, injuries: dict,
                          treat_airway_obstruction: bool,
                          treat_hemorrhage: bool,
                          treat_pneumothorax: bool):

    # None indicates the intervention was not attempted
    interventions = {"major_injuries": False,
                     "survivable_injuries": True,
                     "injuries": []}

    for injury in injuries:
        ais = injury["severity"]

        if ais > 2:
            interventions["major_injuries"] = True

        if ais == 6:
            interventions["survivable_injuries"] = False

        if not vitals["breathing"] and injury["type"] == "airway_obstruction":
            if treat_airway_obstruction:
                interventions["injuries"].append({"name": "airway obstruction",
                                                  "ais": ais,
                                                  "treated": True,
                                                  "controlled": injury["can_intervene"]})
            else:
                interventions["injuries"].append({"name": "airway obstruction",
                                                  "ais": ais,
                                                  "treated": False,
                                                  "controlled": False})

        if injury["type"] == "hemorrhage" or injury["type"] == "laceration_contusion":

            if injury["location"] == "thorax":
                controlled = False if not treat_hemorrhage else True if ais < 5 else False
                interventions["injuries"].append({"name": "thorax hemorrhage",
                                                  "ais": ais,
                                                  "treated": treat_hemorrhage,
                                                  "controlled": controlled})
            elif injury["location"] == "abdomen":
                if injury["type"] == "hemorrhage":
                    controlled = False if not treat_hemorrhage else True if ais < 5 else False
                    interventions["injuries"].append({"name": "abdominal hemorrhage",
                                                      "ais": ais,
                                                      "treated": treat_hemorrhage,
                                                      "controlled": controlled})
                elif injury["sub_type"] and injury["sub_type"] == "laceration":
                    controlled = False if not treat_hemorrhage else True if ais < 6 else False
                    interventions["injuries"].append({"name": "abdominal laceration",
                                                      "ais": ais,
                                                      "treated": treat_hemorrhage,
                                                      "controlled": controlled})

            elif injury["location"] == "extremity":
                controlled = False if not treat_hemorrhage else True if ais < 6 else False
                interventions["injuries"].append({"name": f"{injury['cmpt'].replace('_', ' ')} hemorrhage",
                                                  "ais": ais,
                                                  "treated": treat_hemorrhage,
                                                  "controlled": controlled})

        rr = vitals["respiratory_rate_bpm"]
        if injury["type"] == "pneumothorax" and (rr <= 6 or rr > 20):
            # TODO Track type (open or closed)
            interventions["injuries"].append({"name": f"{injury['cmpt'].replace('_', ' ')} pneumothorax",
                                              "ais": ais,
                                              "treated": treat_pneumothorax,
                                              "controlled": treat_pneumothorax})

    # Add descriptions to our interventions
    intervention_description(interventions)
    return interventions


class TriageProtocol(metaclass=abc.ABCMeta):
    __slots__ = ["_name"]

    def __init__(self):
        pass

    @property
    def name(self): return self._name

    @abc.abstractmethod
    def tag(self, vitals: dict, injuries: dict) -> (TriageTag, dict):
        """
        Return a TriageTag based on the given vitals
        """

    def tag_dict(self, vitals: dict, injuries: dict) -> dict:
        """
        vitals: dict containing parameters associated with a casualty state of health
        interventions: list of interventions performed to get to these vitals
                       if the protocol does not support these interventions, the tag color will be None
        """
        tag, interventions = self.tag(vitals, injuries)
        return {"color": tag.color,
                "reason": tag.reason,
                "observations": tag.observations,
                "interventions": interventions}


class StartProtocol(TriageProtocol):

    def __init__(self):
        super().__init__()
        self._name = "start"

    def tag(self, vitals: dict, injuries: dict) -> (TriageTag, dict):
        tag = TriageTag()
        interventions = perform_interventions(vitals=vitals, injuries=injuries,
                                              treat_airway_obstruction=True,
                                              treat_hemorrhage=False, treat_pneumothorax=False)

        if vitals["ambulatory"]:
            tag.apply(TriageColor.Green, "The casualty is ambulatory.")
            return tag, interventions
        tag.observation("The casualty is not ambulatory.")

        if not vitals["breathing"]:
            tag.observation("The casualty found not breathing.")
            if any("airway obstruction" in i["name"] and i["controlled"] for i in interventions["injuries"]):
                tag.apply(TriageColor.Red, "Repositioning their airway resulted in spontaneous breathing.")
            else:
                tag.apply(TriageColor.Black, "Repositioning their airway did not help breathing.")
        else:
            tag.observation("The casualty is breathing.")

        if vitals["respiratory_rate_bpm"] > 30.0:
            tag.apply(TriageColor.Red, "The casualty respiratory rate is greater than 30 breaths per minute.")
        else:
            tag.observation("The casualty respiratory rate is under than 30 breaths per minute.")

        if not vitals["healthy_capillary_refill_time"] or not vitals["peripheral_pulse"]:
            tag.apply(TriageColor.Red, "The casualty does not have a healthy capillary refill time.")
        else:
            tag.observation("The casualty has healthy capillary refill time.")

        if not vitals["peripheral_pulse"]:
            tag.apply(TriageColor.Red, "The casualty does not have a peripheral pulse.")
        else:
            tag.observation("The casualty has a peripheral pulse.")

        if vitals["avpu"] == AVPU.Alert:
            tag.apply(TriageColor.Yellow, "The casualty can follow commands.")
        else:
            tag.apply(TriageColor.Red, "The casualty cannot follow commands.")

        return tag, interventions


class SaltProtocol(TriageProtocol):

    def __init__(self):
        super().__init__()
        self._name = "salt"

    def tag(self, vitals: dict, injuries: dict) -> (TriageTag, dict):
        tag = TriageTag()
        interventions = perform_interventions(vitals=vitals, injuries=injuries,
                                              treat_airway_obstruction=True,
                                              treat_hemorrhage=True, treat_pneumothorax=False)

        # For gathering ICL examples, keep the red/black survivable/not survivable descriptions the same
        # The only difference should be the NOT. That is looked for in the tagging icl logic

        # Is the casualty not breathing?
        if not vitals["breathing"]:
            tag.observation("The casualty found not breathing.")
            # Check to see if we opened the airway
            if any("airway obstruction" in i["name"] and i["controlled"] for i in interventions["injuries"]):
                tag.observation("Repositioning their airway resulted in spontaneous breathing.")
            else:
                tag.apply(TriageColor.Black, "Repositioning their airway did not result in spontaneous breathing.")

        # Does the casualty obey commands or make purposeful movements?
        if vitals["avpu"] != AVPU.Alert:
            if interventions["survivable_injuries"]:
                tag.apply(TriageColor.Red, "The casualty does not make purposeful movements.\n"
                                           "The casualty is likely to survive these injuries.")
            else:
                tag.apply(TriageColor.Black, "The casualty does not make purposeful movements.\n"
                                             "The casualty is NOT likely to survive these injuries.")
        else:
            tag.observation("The casualty is responsive to your commands.")

        # Does the casualty have a peripheral pulse?
        if not vitals["peripheral_pulse"]:
            if interventions["survivable_injuries"]:
                tag.apply(TriageColor.Red, "The casualty does not have a peripheral pulse.\n"
                                           "The casualty is likely to survive these injuries.")
            else:
                tag.apply(TriageColor.Black, "The casualty does not have a peripheral pulse.\n"
                                             "The casualty is NOT likely to survive these injuries.")
        else:
            tag.observation("The casualty has a peripheral pulse.")

        # Is the casualty in respiratory distress?
        if vitals["breathing_distressed"]:
            if interventions["survivable_injuries"]:
                tag.apply(TriageColor.Red, "The casualty is in respiratory distress.\n"
                                           "The casualty is likely to survive these injuries.")
            else:
                tag.apply(TriageColor.Black, "The casualty is in respiratory distress.\n"
                                             "The casualty is NOT likely to survive these injuries.")
        else:
            tag.observation("The casualty breathing is not distressed.")

        # Does the casualty have an uncontrolled hemorrhage?
        if any("hemorrhage" in h["name"] and not h["controlled"] for h in interventions["injuries"]):
            if interventions["survivable_injuries"]:
                tag.apply(TriageColor.Red, "The casualty has an uncontrolled major hemorrhage.\n"
                                           "The casualty is likely to survive these injuries.")
            else:
                tag.apply(TriageColor.Black, "The casualty has a uncontrolled major hemorrhage.\n"
                                             "The casualty is NOT likely to survive these injuries.")
        else:
            tag.observation("The casualty does not have a major uncontrolled hemorrhage.")

        # Nothing too crazy...
        if tag.color is None:
            if interventions["major_injuries"]:
                tag.apply(TriageColor.Yellow, "The casualty injuries are major.")
            else:
                tag.apply(TriageColor.Green, "The casualty injuries are minor.")

        return tag, interventions


class BCDSieveProtocol(TriageProtocol):

    def __init__(self):
        super().__init__()
        self._name = "bcd_sieve"

    def tag(self, vitals: dict, injuries: dict) -> (TriageTag, dict):
        tag = TriageTag()
        interventions = perform_interventions(vitals=vitals, injuries=injuries,
                                              treat_airway_obstruction=True,
                                              treat_hemorrhage=True, treat_pneumothorax=True)

        if any("hemorrhage" in i["name"] and i["ais"] > 3 for i in interventions["injuries"]):
            tag.apply(TriageColor.Red, "The casualty has catastrophic hemorrhage.")
        else:
            tag.observation("The casualty dos not have a catastrophic hemorrhage")

        if vitals["ambulatory"]:
            tag.apply(TriageColor.Green, "The casualty is ambulatory.")
            return tag, interventions
        else:
            tag.observation("The casualty is not ambulatory.")

        if not vitals["breathing"]:
            tag.observation("The casualty found not breathing.")
            # Check to see if we opened the airway
            if any("airway obstruction" in i["name"] and i["controlled"] for i in interventions["injuries"]):
                tag.observation("Repositioning their airway resulted in spontaneous breathing.")
            else:
                tag.apply(TriageColor.Black, "Repositioning their airway did not result in spontaneous breathing.")
        else:
            tag.observation("The casualty is breathing.")

        if vitals["avpu"] == AVPU.Pain or vitals["avpu"] == AVPU.Unresponsive:
            tag.apply(TriageColor.Red, "The casualty is not responding to voice.")
        else:
            tag.observation("The casualty does respond to your voice.")

        if vitals["respiratory_rate_bpm"] > 23.0 or vitals["respiratory_rate_bpm"] < 12.0:
            tag.apply(TriageColor.Red, "The casualty has abnormal breathing rate.")
        tag.observation(f"The casualty has a respiration rate of {round(vitals['respiratory_rate_bpm'])} breaths per minute.")

        if vitals["peripheral_pulse"] and vitals["heart_rate_bpm"] > 100:
            tag.apply(TriageColor.Red, "The casualty has elevated heart rate.")
        else:
            tag.apply(TriageColor.Yellow, "The casualty does not have an elevated heart rate.")
        tag.observation(f"The casualty has a heart rate of {round(vitals['heart_rate_bpm'])} beats per minute.")

        return tag, interventions
