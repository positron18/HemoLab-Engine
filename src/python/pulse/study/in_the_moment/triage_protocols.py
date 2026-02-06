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
    __slots__ = ["_color", "_reason"]

    def __init__(self):
        self._color = None
        self._reason = None

    def apply(self, t: TriageColor, reason: str):
        if self._color is None:
            self._color = t
            self._reason = reason
            return

        elif self._color == TriageColor.Yellow:
            if t == TriageColor.Red or TriageColor.Black:
                self._color = t
                self._reason = reason
            return

        elif self._color == TriageColor.Red:
            if t == TriageColor.Black:
                self._color = t
                self._reason = reason

    @property
    def color(self): return self._color

    @property
    def reason(self): return self._reason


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

    if interventions["airway_obstruction"]:
        description = []
        if interventions["airway_obstruction"]["treated"] and interventions["airway_obstruction"]["controlled"]:
            description.append("Repositioning their airway resulted in spontaneous breathing.")
            description.append("Casualty is now breathing.")
        else:
            description.append("Repositioning their airway did not help breathing.")
            description.append("Casualty is still not breathing.")
        interventions["airway_obstruction"]["description"] = description

    if interventions["hemorrhages"]:
        for i in interventions["hemorrhages"]:
            i["description"] = [_injury_status(i["name"], i["treated"], i["controlled"])]

    if interventions["pneumothoraces"]:
        for i in interventions["pneumothoraces"]:
            i["description"] = [_injury_status(i["name"], i["treated"], i["controlled"])]


def perform_interventions(vitals: dict, injuries: dict,
                          treat_airway_obstruction: bool,
                          treat_hemorrhage: bool,
                          treat_pneumothorax: bool):

    # None indicates the intervention was not attempted
    interventions = {"major_injuries": False,
                     "survivable_injuries": True,
                     "airway_obstruction": None,
                     "hemorrhages": None,
                     "pneumothoraces": None}

    for injury in injuries:
        ais = injury["severity"]

        if ais > 3:
            interventions["major_injuries"] = True

        if ais == 6:
            interventions["survivable_injuries"] = False

        if not vitals["breathing"] and injury["type"] == "airway_obstruction":
            if treat_airway_obstruction:
                interventions["airway_obstruction"] = {"ais": ais,
                                                       "treated": True,
                                                       "controlled": injury["can_intervene"]}
            else:
                interventions["airway_obstruction"] = {"ais": ais,
                                                       "treated": False,
                                                       "controlled": False}

        if injury["type"] == "hemorrhage" or injury["type"] == "laceration_contusion":
            if not interventions["hemorrhages"]:
                interventions["hemorrhages"] = []

            if injury["location"] == "thorax":
                controlled = False if not treat_hemorrhage else True if ais < 5 else False
                interventions["hemorrhages"].append({"name": "thorax hemorrhage",
                                                     "ais": ais,
                                                     "treated": treat_hemorrhage,
                                                     "controlled": controlled})
            elif injury["location"] == "abdomen":
                if injury["type"] == "hemorrhage":
                    controlled = False if not treat_hemorrhage else True if ais < 5 else False
                    interventions["hemorrhages"].append({"name": "abdominal hemorrhage",
                                                         "ais": ais,
                                                         "treated": treat_hemorrhage,
                                                         "controlled": controlled})
                elif injury["sub_type"] and injury["sub_type"] == "laceration":
                    controlled = False if not treat_hemorrhage else True if ais < 6 else False
                    interventions["hemorrhages"].append({"name": "abdominal laceration",
                                                         "ais": ais,
                                                         "treated": treat_hemorrhage,
                                                         "controlled": controlled})

            elif injury["location"] == "extremity":
                controlled = False if not treat_hemorrhage else True if ais < 6 else False
                interventions["hemorrhages"].append({"name": f"{injury['cmpt'].replace('_', ' ')} hemorrhage",
                                                     "ais": ais,
                                                     "treated": treat_hemorrhage,
                                                     "controlled": controlled})

        rr = vitals["respiratory_rate_bpm"]
        if injury["type"] == "pneumothorax" and (rr <= 6 or rr > 20):
            if not interventions["pneumothoraces"]:
                interventions["pneumothoraces"] = []
            # TODO Track type (open or closed)
            interventions["pneumothoraces"].append({"name": f"{injury['cmpt'].replace('_', ' ')} pneumothorax",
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
            tag.apply(TriageColor.Green, "Casualty is ambulatory.")
            return tag, interventions

        if not vitals["breathing"]:
            if interventions["airway_obstruction"] and interventions["airway_obstruction"]["controlled"]:
                tag.apply(TriageColor.Red, "Casualty was not breathing.\n"
                                           "Repositioning their airway resulted in spontaneous breathing.")
            else:
                tag.apply(TriageColor.Black, "Casualty is not breathing.\n"
                                             "Repositioning their airway did not help breathing.")

        if vitals["respiratory_rate_bpm"] > 30.0:
            tag.apply(TriageColor.Red, "Casualty respiratory rate greater than 30 breaths per minute.")

        if not vitals["healthy_capillary_refill_time"] or not vitals["peripheral_pulse"]:
            tag.apply(TriageColor.Red, "Casualty does not have a healthy capillary refill time.")

        if vitals["avpu"] == AVPU.Alert:
            tag.apply(TriageColor.Yellow, "Casualty is unable to walk, but can follow commands.")
        else:
            tag.apply(TriageColor.Red, "Casualty is unable to follow commands.")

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
            # Check to see if we opened the airway
            if interventions["airway_obstruction"] and interventions["airway_obstruction"]["controlled"]:
                pass
            else:
                tag.apply(TriageColor.Black, "Casualty is not breathing.\n"
                                             "Repositioning their airway did not result in spontaneous breathing.")

        # Does the casualty obey commands or make purposeful movements?
        if vitals["avpu"] == AVPU.Pain or vitals["avpu"] == AVPU.Unresponsive:
            if interventions["survivable_injuries"]:
                tag.apply(TriageColor.Red, "Casualty does not obey commands or make purposeful movements.\n"
                                           "Casualty is likely to survive these injuries.")
            else:
                tag.apply(TriageColor.Black, "Casualty does not obey commands or make purposeful movements.\n"
                                             "Casualty is NOT likely to survive these injuries.")

        # Does the casualty have a peripheral pulse?
        elif not vitals["peripheral_pulse"]:
            if interventions["survivable_injuries"]:
                tag.apply(TriageColor.Red, "Casualty does not have a peripheral pulse.\n"
                                           "Casualty is likely to survive these injuries.")
            else:
                tag.apply(TriageColor.Black, "Casualty does not have a peripheral pulse.\n"
                                             "Casualty is NOT likely to survive these injuries.")

        # Is the casualty in respiratory distress?
        elif vitals["breathing_distressed"]:
            if interventions["survivable_injuries"]:
                tag.apply(TriageColor.Red, "Casualty is in respiratory distress.\n"
                                           "Casualty is likely to survive these injuries.")
            else:
                tag.apply(TriageColor.Black, "Casualty is in respiratory distress.\n"
                                             "Casualty is NOT likely to survive these injuries.")

        # Does the casualty have any uncontrolled hemorrhages?
        elif interventions["hemorrhages"] and any(not h["controlled"] for h in interventions["hemorrhages"]):
            if interventions["survivable_injuries"]:
                tag.apply(TriageColor.Red, "Casualty has an uncontrolled major hemorrhage.\n"
                                           "Casualty is likely to survive these injuries.")
            else:
                tag.apply(TriageColor.Black, "Casualty has a uncontrolled major hemorrhage.\n"
                                             "Casualty is NOT likely to survive these injuries.")

        # Nothing too crazy...
        else:
            if interventions["major_injuries"]:
                tag.apply(TriageColor.Yellow, "Casualty injuries are major.")
            else:
                tag.apply(TriageColor.Green, "Casualty injuries are minor.")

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

        if interventions["hemorrhages"] and any(h["ais"] > 3 for h in interventions["hemorrhages"]):
            tag.apply(TriageColor.Red, "Casualty has catastrophic hemorrhage.")

        if vitals["ambulatory"]:
            tag.apply(TriageColor.Green, "Casualty is ambulatory.")
            return tag, interventions

        if not vitals["breathing"]:
            # Check to see if we opened the airway
            if interventions["airway_obstruction"] and interventions["airway_obstruction"]["controlled"]:
                pass
            else:
                tag.apply(TriageColor.Black, "Casualty is not breathing.\n"
                                             "Repositioning their airway did not result in spontaneous breathing.")

        if vitals["avpu"] == AVPU.Pain or vitals["avpu"] == AVPU.Unresponsive:
            tag.apply(TriageColor.Red, "Casualty is not responding to voice.")

        # TODO Should we put in specific values instead of general descriptions?

        if vitals["respiratory_rate_bpm"] > 23.0 or vitals["respiratory_rate_bpm"] < 12.0:
            tag.apply(TriageColor.Red, "Casualty has abnormal breathing rate.")

        if vitals["heart_rate_bpm"] > 100:
            tag.apply(TriageColor.Red, "Casualty has elevated heart rate.")
        else:
            tag.apply(TriageColor.Yellow, "Casualty has normal heart rate.")

        return tag, interventions
