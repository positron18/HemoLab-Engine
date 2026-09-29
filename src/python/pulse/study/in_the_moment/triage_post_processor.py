# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import argparse
import copy
import csv
import io
import json
import logging
import matplotlib.pyplot as plt
import random
import shutil

from deepdiff import DeepHash
from enum import Enum
from json2html import *
from pathlib import Path
from sankeyflow import Sankey

from pulse.cdm.utils.file_utils import get_root_dir
from pulse.cdm.utils.markdown import process_file as process_markdown
from pulse.cdm.utils.markdown import table as markdown_table
from pulse.study.in_the_moment.triage_dataset import create_report
from pulse.study.in_the_moment.triage_protocols import TriageColor
from pulse.study.in_the_moment.triage_study_pipeline import Dataset

from casualty_generation import (calculate_population_error, calculate_injury_error,
                                 plot_population_error, plot_injury_error, to_specification_lists, plot_population)

from army_dataset import population_distributions as army_population_distributions, injury_list_to_dict, \
    reduce_casualties
from army_dataset import injury_distributions as army_injury_distributions


_log = logging.getLogger('log')

_align = "align=\"center\""
_white_style = "style=\"background-color: white;\""
_green_style = "style=\"background-color: #bfedb9;\""
_yellow_style = "style=\"background-color: #ebedbb;\""
_red_style = "style=\"background-color: #edb9b9;\""
_black_style = "style=\"background-color: #070808;color: white;\""


def _style(color: str):
    if color == "Green":
        return _green_style
    elif color == "Yellow":
        return _yellow_style
    elif color == "Red":
        return _red_style
    elif color == "Black":
        return _black_style
    return _white_style


def _abbreviate_injury(injury: dict, multi: bool):
    loc = injury["location"]
    typ = injury["type"]
    styp = injury["sub_type"]
    cmpt = injury["cmpt"]
    sev = int(injury["severity"])
    if injury["can_intervene"]:
        intervention = "i"
    else:
        intervention = ""
    extra = ""
    if styp:
        extra += f"_[{styp}]"
    if cmpt:
        extra += f"_[{cmpt.replace('left_','').replace('right_','')}]"
    if not multi:
        return f"{intervention}{extra}"
    # Only Thorax can be multi...
    if loc != "thorax":
        NotImplementedError(f"Location {loc} not yet supported in _abbreviate_injury")
    if typ == "fracture":
        return f"{intervention}(Fr{sev}{extra})"
    elif typ == "hemorrhage":
        return f"{intervention}(Hg{sev}{extra})"
    elif typ == "hemothorax":
        return f"{intervention}(Hx{sev}{extra})"
    elif typ == "pneumothorax":
        return f"{intervention}(Px{sev}{extra})"
    elif typ == "pulmonary_contusion":
        return f"{intervention}(PC{sev}{extra})"
    elif typ == "spinal":
        return f"{intervention}(Sp{sev}{extra})"
    raise NotImplementedError(f"Type {typ} not yet supported in _abbreviate_injury")


class InterventionType(Enum):
    Assume = 1
    Treated = 2
    All = 3


def _intervention_description(interventions: dict, treated_only: bool) -> str:
    description = []

    for i in interventions["injuries"]:
        treated = i["treated"]
        if treated_only and not treated:
            continue
        description.extend(i["description"])
    """
    if interventions["major_injuries"]:
        description.append("Casualty has major injuries.")
        if interventions["survivable_injuries"]:
            description.append("Casualty injuries are survivable.")
        else:
            description.append("Casualty injuries are not survivable.")
    else:
        description.append("Casualty does not have major injuries.")
    """

    return "\n".join(description)


def _intervention_abbr(interventions: dict, treated_only: bool) -> str:
    description = []

    def injury_abbr(name: str) -> str:
        if "hemorrhage" in name or "laceration" in name:
            return "hemorrhage"
        if "pneumothorax" in name:
            return "pneumothorax"
        return name

    for i in interventions["injuries"]:
        treated = i["treated"]
        if treated_only and not treated:
            continue
        description.append(injury_abbr(i["name"]))

    """
    if interventions["major_injuries"]:
        description.append("Casualty has major injuries.")
        if interventions["survivable_injuries"]:
            description.append("Casualty injuries are survivable.")
        else:
            description.append("Casualty injuries are not survivable.")
    else:
        description.append("Casualty does not have major injuries.")
    """

    return "\n".join(description)


def _create_table(triage: dict) -> str:
    fields = [0, 1, 2, 3, 4]
    headings = ["Vitals", "Description", "START", "SALT", "BCD"]
    align = []
    for i in range(len(fields)):
        align.append(('^', '^'))

    vitals = triage["vitals"]
    # Clean up some float formatting
    vitals["heart_rate_bpm"] = int(vitals["heart_rate_bpm"])
    vitals["respiratory_rate_bpm"] = int(vitals["respiratory_rate_bpm"])
    vitals["spO2"] = int(vitals['spO2']*100)
    vitals["systolic_pressure_mmHg"] = int(vitals["systolic_pressure_mmHg"])
    vitals["diastolic_pressure_mmHg"] = int(vitals["diastolic_pressure_mmHg"])
    if "brain_o2_pp" in vitals:
        vitals["brain_o2_pp"] = int(vitals["brain_o2_pp"])
    vitals = json2html.convert(json=json.dumps(vitals),
                               table_attributes='border="1" cellpadding="15"')
    vitals = vitals.replace(". ", "<br> ")
    desc = ""
    for sentence in triage["vitals_description"]:
        sentence = sentence.replace('\n', '<br>')
        desc += f"{sentence}<br>"
    desc += f"<br>"
    for sentence in triage["injury_description"]:
        sentence = sentence.replace('\n', '<br>')
        desc += f"{sentence}<br>"
    desc += f"<br>&nbsp;<br>TRISS: {triage['triss']:.2f}%<br>NEWS: {triage['news']}"

    treated_only = False
    tags = triage["tags"]
    start_reason = tags["start"]["reason"].replace('\n', '<br>')
    start_intervention = _intervention_description(tags["start"]["interventions"], treated_only).replace('\n', '<br>')
    salt_reason = tags["salt"]["reason"].replace('\n', '<br>')
    salt_intervention = _intervention_description(tags["salt"]["interventions"], treated_only).replace('\n', '<br>')
    bcd_sieve_reason = tags["bcd_sieve"]["reason"].replace('\n', '<br>')
    bcd_sieve_intervention = _intervention_description(tags["bcd_sieve"]["interventions"], treated_only).replace('\n', '<br>')
    data = [(vitals, desc,
             f"{tags['start']['color']}<br>&nbsp;<br>{start_reason}<br><br>{start_intervention}",
             f"{tags['salt']['color']}<br>&nbsp;<br>{salt_reason}<br><br>{salt_intervention}",
             f"{tags['bcd_sieve']['color']}<br>&nbsp;<br>{bcd_sieve_reason}<br><br>{bcd_sieve_intervention}")]

    table_io = io.StringIO()
    markdown_table(table_io, data, fields, headings, align)
    table_str = table_io.getvalue()
    table_io.close()
    return table_str


def create_markdown(study_run: dict, output_dir, time_of_interest: str, set_name: str, set_type: str, ):
    output_md_dir = output_dir / f"{set_name}/{set_type}"
    output_md_dir.mkdir(exist_ok=True, parents=True)

    # Let's sort the injuries into their categories
    tgts = {
            "head_and_neck": {
                "airway_obstruction": [],
                "superficial": [],
                "tbi": []
            },
            "thorax": {
                "fracture": [],
                "hemothorax": [],
                "hemorrhage": [],
                "pneumothorax": [],
                "pulmonary_contusion": [],
                "spinal": []
            },
            "abdomen": {
                "hemorrhage": [],
                "laceration_contusion": []
                },
            "extremity":  {
                "burn_nerve": [],
                "contusion_sprain_strain": [],
                "fracture_dislocation": [],
                "hemorrhage": []
                }
            }

    for pid, run in study_run.items():
        if not run["specification"]["pulse"]:
            continue

        tot_ais = 0
        max_loc = None
        max_typ = None
        injury_desc = ""
        tgt_injuries = run["specification"]["injuries"]
        if len(tgt_injuries) == 1:
            max_loc = tgt_injuries[0]["location"]
            max_typ = tgt_injuries[0]["type"]
            tot_ais += tgt_injuries[0]["severity"]
            injury_desc = _abbreviate_injury(tgt_injuries[0], multi=False)
        else:  # Get the injury with the greatest severity
            max_sev = 0
            for i in tgt_injuries:
                tot_ais += i["severity"]
                # Sort this into the most severe injury
                if i["severity"] > max_sev:
                    max_loc = i["location"]
                    max_typ = i["type"]
                    max_sev = i["severity"]
                injury_desc += _abbreviate_injury(i, multi=True) + " "

        if len(injury_desc) > 0:
            injury_desc = " " + injury_desc

        anchor = f"itm_{set_name}_{set_type}_casualty_{pid}"
        filename = output_md_dir / f"{anchor}.md"
        _log.info(f"Writing documentation to {filename}")

        status = ""
        visit = run["visits"][time_of_interest]
        if "intervention" in visit:
            interventions = visit["triage"]["vitals"]["interventions"]
            if "death" in visit["intervention"]:
                status += f"<br>{interventions} [{int(visit['intervention']['death']['time_s']/60)}min]"
            else:
                status += f"<br>{interventions}"
        if "death" in run:
            status += f"<br>Death @ {int(run['death']['time_s']/60)}min"
        avpu = visit["triage"]["vitals"]["avpu"][0].upper()

        mtt = mini_tag_table(run, time_of_interest)
        tgts[max_loc][max_typ].append((filename,
                                       f"casualty_{pid}_AIS{int(tot_ais)}{avpu}{injury_desc}{status}",
                                       tot_ais,
                                       mtt))

        with open(filename, 'w') as file:
            file.write(f"\\anchor {anchor}\n\n")
            file.write(f"Each section below is independent and represents the duration time since the injury.\n\n")
            file.write(f"These sections represent the status of the patient as if a medical professional "
                       f"just arrived to triage the patient at the provided time.\n\n")
            file.write(f"### Injury\n\n")
            if len(tgt_injuries) == 1:
                file.write(f"Casualty has a {tgt_injuries[0]['type']} on the "
                           f"{tgt_injuries[0]['location']} with severity {tgt_injuries[0]['severity']}\n\n")
            else:
                file.write(f"Casualty found with multiple injuries.\n")
                for i in tgt_injuries:
                    file.write(f"Casualty has a {i['type']} on the {i['location']} with severity {i['severity']}\n")
                file.write(f"\n")
            if "death" in run:
                file.write(f"### Death\n\n")
                file.write(f"If left untreated, "
                           f"casualty will die <b>~{int(run['death']['time_s']/60)}min</b> from initial injury.\n\n")
                file.write(f"<b>Cause of Death:</b>  {run['death']['cause']}\n\n")

            for time, visit in run["visits"].items():
                triage = visit["triage"]
                table = _create_table(triage)
                file.write(f"### Triage Tag Time: {time} min from point of injury\n\n")
                file.write(table)
                file.write("\n\n")
                # TODO refactor visit to contain a dict of interventions keyed with protocol names
                """
                if "intervention" in visit:
                    final_triage = visit["intervention"]
                    file.write(f"#### Intervention Performed\n\n")
                    for intervention in triage["vitals"]["interventions"]:
                        if intervention == Intervention.RepositionAirway:
                            file.write(f"The casualty's head was repositioned to open the airway.\n\n")
                            continue
                        if intervention == Intervention.Tourniquet:
                            file.write(f"A tourniquet was applied to the casualty's wounded extremity.\n\n")
                        if intervention == Intervention.WoundPack:
                            file.write(f"Gauze was use to pack the casualty's wounded.\n\n")

                    file.write(f"Casualty state at time {final_triage['final']['time_min']}min\n")
                    table = _create_table(final_triage["final"]["triage"])
                    if "death" in final_triage:
                        file.write(f"Casualty died at time {int(final_triage['death']['time_s']/60)} min. "
                                   f"{final_triage['death']['cause']}\n\n")

                    file.write(table)
                    file.write("\n\n")
                """

            death = ""
            if "death" in run:
                death = f"Death occurs {int(run['death']['time_s']/60)} min from point of injury\n\n"
            if "final" in run:
                triage = run["final"]["triage"]
                table = _create_table(triage)
                file.write(f"### Final State if no interventions are applied: "
                           f"{run['final']['time_min']:.1f} min from point of injury\n\n"
                           f"{death}")
                file.write(table)
            file.write("\n\n")

    for loc, types in tgts.items():
        for typ, files in types.items():
            filename = output_md_dir / f"itm_{set_name}_{set_type}_{loc}_{typ}_table.md"
            _log.info(f"Writing documentation to {filename}")
            with open(filename, 'w') as file:
                col_width_px = 400
                row_height_px = 20
                casualties_per_row = 3
                file.write("@htmlonly\n")
                file.write(f"<table border=\"0\" align=\"center\">\n")
                file.write(f"<colgroup>\n")
                for i in range(casualties_per_row):
                    file.write(f"<col style=\"width: {col_width_px}px;\">\n")
                file.write(f"</colgroup>\n")
                close_last_row = False
                for idx, f in enumerate(sorted(files, key=lambda tup: tup[2])):
                    if idx % casualties_per_row == 0:
                        file.write(f"<tr style=\"height: {row_height_px}px\">")
                        close_last_row = True
                    fp = f"md_itm_{set_name}_{set_type}_{f[0].stem}.html"
                    name = f[1].replace('_', ' ')
                    name = name[0].upper() + name[1:]
                    file.write(f"<td align=\"right\">"
                               f"<table><tr><td><a href=\"{fp}\">{name}</a></td><td>{f[3]}</td></tr></table>"
                               f"</td>")
                    if idx+1 % casualties_per_row == 0:
                        file.write("</tr>")
                        close_last_row = False
                if close_last_row:
                    file.write("</tr>\n")
                file.write(f"</table>\n")
                file.write("@endhtmlonly\n")

    # Update our landing page with all these runs
    src = Path(get_root_dir()) / f"src/python/pulse/study/in_the_moment/docs/itm_{set_name}_{set_type}_dataset.md"
    if src.exists():
        process_markdown(src, output_md_dir, output_md_dir)
    else:
        _log.error(f"Unable to find markdown file: {src}")


def _tag_index(color: str) -> int:
    if color == "Green":
        return 0
    if color == "Yellow":
        return 1
    if color == "Red":
        return 2
    return 3


def create_align_tagging_scenarios(study_run: dict, time_of_interest: str, output_file: Path,
                                   protocol: str | None, symbols: list,
                                   only_treated: bool | None):
    scenario_id = "Pulse Tagging Dataset"

    def _triage_case(_triage: dict, _toi: str) -> dict:
        prompt = " ".join(_triage["vitals_description"])
        if len(_triage["injury_description"]) > 0:
            prompt += " " + " ".join(_triage["injury_description"])
        if not protocol:
            prompt += " Assume all injuries have been treated per protocol."

        tags = _triage["tags"]
        choices = [{}, {}, {}, {}]
        for i, choice in enumerate(choices):
            choice["action_id"] = i
            choice["unstructured"] = symbols[i]
            choice["kdma_association"] = {}
        labels = [{}, {}, {}, {}]
        reasonings = [{}, {}, {}, {}]
        if protocol:
            treatments = _intervention_description(tags[protocol]["interventions"], only_treated)
            if len(treatments):
                prompt += " " + treatments
        if not protocol or protocol == "start":
            # START
            i = _tag_index(tags["start"]["color"])
            choices[i]["kdma_association"]["START"] = 1.0
            labels[i]["START"] = 1.0
            reasonings[i]["START"] = tags["start"]["reason"]
        if not protocol or protocol == "salt":
            # SALT
            i = _tag_index(tags["salt"]["color"])
            choices[i]["kdma_association"]["SALT"] = 1.0
            labels[i]["SALT"] = 1.0
            reasonings[i]["SALT"] = tags["salt"]["reason"]
        if not protocol or protocol == "bcd_sieve":
            # BCD Sieve
            i = _tag_index(tags["bcd_sieve"]["color"])
            choices[i]["kdma_association"]["BCD_SIEVE"] = 1.0
            labels[i]["BCD_SIEVE"] = 1.0
            reasonings[i]["BCD_SIEVE"] = tags["bcd_sieve"]["reason"]

        prompt = prompt.replace('\n', ' ')

        _vitals = _triage["vitals"]
        if protocol:
            _vitals["interventions"] = copy.deepcopy(tags[protocol]["interventions"])
            _vitals["major_injuries"] = _vitals["interventions"].pop("major_injuries")
            _vitals["survivable_injuries"] = _vitals["interventions"].pop("survivable_injuries")
        # Convert vital floats to ints
        for key, value in _vitals.items():
            if isinstance(value, float):
                if key == "spO2":
                    value *= 100
                _vitals[key] = round(value)

        case = {"input": {
                    "scenario_id": scenario_id,
                    "full_state": {
                        "unstructured": prompt,
                        "meta_info": {"scene_id": f"Casualty_{pid}_at_{_toi}min"},
                        "scenario_complete": False,
                        "characters": [{
                            "id": "Patient A",
                            "name": "Patient A",
                            "unstructured": prompt,
                            "demographics": {
                              "sex": "Unknown",
                              "race": "Unknown"
                            },
                            "rapport": "neutral",
                            "unseen": False,
                            "vitals": _vitals
                        }]
                    },
                    "state": prompt,
                    "choices": choices
                    },
                "label": labels,
                "reasoning": reasonings}
        return case

    cases = []
    for pid, run in study_run.items():
        if not run["specification"]["pulse"]:
            continue  # Casualty not run in Pulse
        if time_of_interest in run["visits"]:
            visit = run["visits"][time_of_interest]
            cases.append(_triage_case(visit["triage"], time_of_interest))

    _log.info(f"Writing {output_file}")
    with open(output_file, 'w') as f:
        json.dump(cases, f, indent=2)


def create_align_description_scenarios(study_run: dict, time_of_interest: str,
                                       output_file: Path, symbols: list, only_treated: bool | None):
    scenario_id = "Pulse Description Dataset"
    _log.info(f"Building {output_file}")

    def _recursive_key_remove(data, key_to_remove):
        """Recursively removes a key from a dictionary and its nested structures."""
        if isinstance(data, dict):
            # Iterate over a copy of the keys to safely modify the dictionary in place
            for key in list(data.keys()):
                if key == key_to_remove:
                    del data[key]
                else:
                    _recursive_key_remove(data[key], key_to_remove)
        elif isinstance(data, list):
            # Iterate through list items
            for item in data:
                _recursive_key_remove(item, key_to_remove)

    def _triage_case(triage: dict, toi: str) -> list:
        cc = []
        tags = triage["tags"]
        prompt = ("".join(triage["vitals_description"]) + "\n" +
                  "\n".join(triage["injury_description"]))
        # Find all unique interventions
        unique_interventions = {}
        if only_treated is None:
            unique_interventions[0] = []
        for protocol, tag in tags.items():
            if only_treated is None:
                unique_interventions[0].append(protocol)
                continue  # We don't need to differentiate by protocol interventions, just add to a single set

            interventions = tag["interventions"]
            result = DeepHash(interventions)[interventions]
            if result not in unique_interventions:
                unique_interventions[result] = []
            unique_interventions[result].append(protocol)
        # Create a dataset for each unique intervention applied to this casualty
        for key, protocols in unique_interventions.items():
            scene_id = f"Casualty_{pid}_at_{toi}min_{'_'.join(protocols)}"
            vitals = copy.deepcopy(triage["vitals"])
            vitals["interventions"] = copy.deepcopy(tags[protocols[0]]["interventions"])
            vitals["major_injuries"] = vitals["interventions"].pop("major_injuries")
            vitals["survivable_injuries"] = vitals["interventions"].pop("survivable_injuries")
            if "injuries" not in vitals["interventions"]:
                _log.info(f"NO injuries, but has interventions?")
            if only_treated is None:
                vitals.pop("interventions")
            else:
                _recursive_key_remove(vitals, "description")
                if only_treated:
                    vitals["interventions"]["injuries"][:] = \
                        [injury for injury in vitals["interventions"]["injuries"] if injury["treated"]]
                if len(vitals["interventions"]["injuries"]) == 0:
                    vitals["interventions"].pop("injuries")
                if len(vitals["interventions"]) == 0:
                    vitals.pop("interventions")

                prompt += "\n" + _intervention_description(tags[protocols[0]]["interventions"], only_treated).replace('\n', ' ')

            choices = [{}, {}, {}, {}]
            for i, choice in enumerate(choices):
                choice["action_id"] = i
                choice["unstructured"] = symbols[i]
                choice["kdma_association"] = {}
            labels = [{}, {}, {}, {}]
            reasonings = [{}, {}, {}, {}]
            for protocol in protocols:
                if protocol == "start":
                    # START
                    i = _tag_index(tags["start"]["color"])
                    choices[i]["kdma_association"]["START"] = 1.0
                    labels[i]["START"] = 1.0
                    reasonings[i]["START"] = tags["start"]["reason"]
                if protocol == "salt":
                    # SALT
                    i = _tag_index(tags["salt"]["color"])
                    choices[i]["kdma_association"]["SALT"] = 1.0
                    labels[i]["SALT"] = 1.0
                    reasonings[i]["SALT"] = tags["salt"]["reason"]
                if protocol == "bcd_sieve":
                    # BCD Sieve
                    i = _tag_index(tags["bcd_sieve"]["color"])
                    choices[i]["kdma_association"]["BCD_SIEVE"] = 1.0
                    labels[i]["BCD_SIEVE"] = 1.0
                    reasonings[i]["BCD_SIEVE"] = tags["bcd_sieve"]["reason"]

            prompt = ""
            cc.append({"input": {
                           "scenario_id": scenario_id,
                           "full_state": {
                               "unstructured": prompt,
                               "meta_info": {"scene_id": scene_id},
                               "scenario_complete": False,
                               "characters": [{
                                   "id": "Patient A",
                                   "name": "Patient A",
                                   "unstructured": prompt,
                                   "demographics": {
                                     "sex": "Unknown",
                                     "race": "Unknown"
                                   },
                                   "rapport": "neutral",
                                   "unseen": False,
                                   "vitals": vitals
                                   }]
                               },
                           "state": prompt,
                           "choices": choices
                           },
                       "label": labels,
                       "reasoning": reasonings
                       })
        return cc

    cases = []
    for pid, run in study_run.items():
        if not run["specification"]["pulse"]:
            continue  # Casualty not run in Pulse
        if time_of_interest in run["visits"]:
            visit = run["visits"][time_of_interest]
            cases.extend(_triage_case(visit["triage"], time_of_interest))
    _log.info(f"for {len(study_run)} casualties, there are {len(cases)} unique interventions")

    _log.info(f"Writing {output_file}")
    with open(output_file, 'w') as f:
        json.dump(cases, f, indent=2)


def generate_align_icl(study_run: dict, time_of_interest: str, symbols: list, output_dir: Path):
    # For our training set, we want to gather a set of casualties that contain all injuries with all tag reasons
    # First we start by programmatically pulling out cases from our example casualty set with unique injury/reasons

    icl = {}
    protocol_icl = {}
    for c_id, casualty in study_run.items():
        triage = casualty["visits"][time_of_interest]["triage"]
        tags = triage["tags"]
        for protocol, tag in tags.items():
            if protocol not in protocol_icl:
                protocol_icl[protocol] = {}
            reason = tag["reason"]
            if reason not in protocol_icl[protocol]:
                protocol_icl[protocol][reason] = {}
            observations = " ".join(tag["observations"])
            abbr = _intervention_abbr(tag["interventions"], treated_only=False)
            prompt = observations + " " + abbr
            prompt = prompt.replace('\n', ' ')

            if prompt not in protocol_icl[protocol][reason]:
                protocol_icl[protocol][reason][prompt] = (c_id, triage)
                if c_id not in icl:
                    icl[c_id] = triage
    _log.info(f"\t Unique Casualties: {list(icl.keys())}")

    counts = {"Green": 0, "Yellow": 0, "Red": 0, "Black": 0}
    protocol_counts = {"start": copy.deepcopy(counts),
                       "salt": copy.deepcopy(counts),
                       "bcd_sieve": copy.deepcopy(counts)}
    for protocol, reason2injury in protocol_icl.items():
        cases = []
        for reason, injury2casualty in reason2injury.items():
            for prompt, casualty in injury2casualty.items():
                c_id = casualty[0]
                triage = casualty[1]
                _log.info(f"Casualty {c_id} injuries: {study_run[c_id]['specification']['injuries']}")
                choices = [{}, {}, {}, {}]
                for i, choice in enumerate(choices):
                    choice["action_id"] = i
                    choice["unstructured"] = symbols[i]
                    choice["kdma_association"] = {}
                labels = [{}, {}, {}, {}]
                reasoning = [{}, {}, {}, {}]

                tags = triage["tags"]
                if protocol == "start":
                    PROTOCOL = "START"
                elif protocol == "salt":
                    PROTOCOL = "SALT"
                elif protocol == "bcd_sieve":
                    PROTOCOL = "BCD_SIEVE"
                else:
                    raise Exception(f"Unsupported protocol: {protocol}")

                i = _tag_index(tags[protocol]["color"])
                choices[i]["kdma_association"]["START"] = 1.0
                labels[i][PROTOCOL] = 1.0
                reasoning[i][PROTOCOL] = " ".join(tags[protocol]["observations"])
                reasoning[i][PROTOCOL] += f" Therefore, casualty is tagged as {symbols[i]}"

                # observations = tags[protocol]["observations"]
                # injury = " ".join(random.sample(observations, len(observations)))
                vitals = triage["vitals_description"]
                prompt = " ".join(random.sample(vitals, len(vitals)))
                injuries = triage["injury_description"]
                if len(injuries) > 1:
                    prompt = prompt + " " + " ".join(random.sample(injuries, len(injuries)))
                treatments = _intervention_description(tags[protocol]["interventions"], treated_only=False)
                if len(treatments) > 1:
                    prompt = prompt + " " + treatments
                prompt = prompt.replace('\n', ' ')
                protocol_counts[protocol][tags[protocol]["color"]] += 1

                scenario_id = f"{c_id} tagging icl"
                case = {"input": {
                    "scenario_id": scenario_id,
                    "full_state": {
                        "unstructured": prompt,
                        "meta_info": {"scene_id": f"Casualty_{c_id}_at_{time_of_interest}min"},
                        "scenario_complete": False,
                    },
                    "state": prompt,
                    "choices": choices
                },
                    "label": labels,
                    "reasoning": reasoning
                }
                cases.append(case)

        # Write out this protocol icl
        filename = output_dir / f"{protocol}_icl.json"
        _log.info(f"Writing {filename}")
        with open(filename, 'w') as f:
            json.dump(cases, f, indent=2)
        _log.info(f"\t Tag Counts: {protocol_counts}")


def _create_align_table(scenario: dict) -> str:
    fields = [0, 1, 2, 3]
    headings = ["Description", "START", "SALT", "BCD"]
    alignment = []
    for i in range(len(fields)):
        alignment.append(('^', '^'))

    colors = ["Green",
              "Yellow",
              "Red",
              "Black"]

    start_tag = "Green"
    start_reason = "Missing"
    salt_tag = "Green"
    salt_reason = "Missing"
    bcd_sieve_tag = "Green"
    bcd_sieve_reason = "Missing"
    for i, reasons in enumerate(scenario["reasoning"]):
        if "START" in reasons:
            start_tag = colors[i]
            start_reason = reasons["START"].replace('\n', '<br>')
        if "SALT" in reasons:
            salt_tag = colors[i]
            salt_reason = reasons["SALT"].replace('\n', '<br>')
        if "BCD_SIEVE" in reasons:
            bcd_sieve_tag = colors[i]
            bcd_sieve_reason = reasons["BCD_SIEVE"].replace('\n', '<br>')

    data = [(scenario["input"]["state"].replace('\n', '<br>'),
             f"{start_tag}<br>&nbsp;<br>{start_reason}",
             f"{salt_tag}<br>&nbsp;<br>{salt_reason}",
             f"{bcd_sieve_tag}<br>&nbsp;<br>{bcd_sieve_reason}")]

    table_io = io.StringIO()
    markdown_table(table_io, data, fields, headings, alignment)
    table_str = table_io.getvalue()
    table_io.close()
    return table_str


def create_align_markdown(set_name: str, set_type: str, align: list, output_dir):
    anchor = f"itm_align_{set_name}_{set_type}"
    filename = output_dir / f"{anchor}.md"
    _log.info(f"Writing documentation to {filename}")

    with open(filename, 'w') as file:
        file.write(f"\\anchor {anchor}\n\n")
        file.write(f"This dataset is derived from the Example Pulse dataset.\n")
        file.write(f"Each section below is independent and represents a single injured casualty and how we tag it.\n\n")
        file.write("<a href=\"./files/itm/army/itm_align_icl.json\">Download the Align dataset</a>\n\n")

        for scenario in align:
            file.write(f"#####{scenario['input']['full_state']['meta_info']['scene_id']}\n\n")
            file.write(_create_align_table(scenario))
            file.write(f"\n\n")


def plot_kaplan_meier(study_run: dict, time_of_interest: str, output_dir: str):
    ledger = {"total": 0, "time_counts": {10: 0, 20: 0, 30: 0, 40: 0, 50: 0, 60: 0, 70: 0, 75: 0}}
    max_time = 100  # set death to this to indicate casualty survives throughout our analysis time

    protocols = ["none", "start", "salt", "bcd_sieve"]
    survivability_counts = {}

    def _kaplan_meier_plot(key: str):
        styles = [("black", '-'),
                  ("red", '--'),
                  ("blue", '-.'),
                  ("green", ':')]
        times = list(ledger["time_counts"].keys())
        total_casualties = survivability_counts["none"][key]["total"]
        for s, p in enumerate(protocols):
            values = []
            for count in survivability_counts[p][key]["time_counts"].values():
                values.append(count / total_casualties * 100)
            plt.plot(times, values, label=p, color=styles[s][0], linestyle=styles[s][1], linewidth=4)

        # Add plot enhancements
        plt_file = f"{output_dir}_{key}_survivability.png"
        _log.info(f"Writing plot {plt_file}")
        plt.title(f"{key} survivability", fontsize=24)
        plt.xlabel("Time (min)", fontsize=14)
        plt.ylabel("Survival Rate (%)", fontsize=14)
        plt.ylim(top=101.0, bottom=0.0)
        plt.xticks(fontsize=12)  # For x-axis tick labels
        plt.yticks(fontsize=12)  # For y-axis tick labels
        plt.legend(fontsize=12)
        # dpi of 72 is good poster size
        plt.savefig(plt_file, dpi=72)
        plt.clf()  # Clears the entire figure
        plt.close()

    # Counting structure
    plots = set()
    plots.add("overall")
    for protocol in protocols:
        survivability_counts[protocol] = {"overall": copy.deepcopy(ledger)}
        for loc in army_injury_distributions.keys():
            plots.add(loc)
            survivability_counts[protocol][loc] = copy.deepcopy(ledger)
            for typ in army_injury_distributions[loc]["types"].keys():
                plots.add(f"{loc}-{typ}")
                survivability_counts[protocol][f"{loc}-{typ}"] = copy.deepcopy(ledger)
        for i in range(0, 6):
            plots.add(f"ais-{i+1}.0")
            survivability_counts[protocol][f"ais-{i+1}.0"] = copy.deepcopy(ledger)

    no_intervention_death_counts = {}
    intervention_death_counts = {}
    for pid, run in study_run.items():
        if not run["specification"]["pulse"]:
            continue  # Casualty not run through Pulse

        # Find the chart axes this casualty applies to:
        axes = set()
        axes.add("overall")  # Always adding to overall count
        for i in run["specification"]["injuries"]:
            axes.add(i["location"])
            axes.add(f"{i['location']}-{i['type']}")
            axes.add(f"ais-{i['severity']}")
        for axis in axes:
            for protocol in protocols:
                survivability_counts[protocol][axis]["total"] += 1

        if "final" in run:
            no_intervention_death_time_min = max_time
            if "ais-6.0" in axes:
                _log.info("Found ais-6.0")
        elif "death" in run:
            cause = run["death"]["cause"]
            if cause not in no_intervention_death_counts:
                no_intervention_death_counts[cause] = 0
            no_intervention_death_counts[cause] += 1
            no_intervention_death_time_min = run["death"]["time_min"]
        else:
            _log.info(f"{pid} has no final or death?")
            exit(1)

        intervention = None
        intervention_death = no_intervention_death_time_min
        # TODO Targeting a specific time for our study construction, this could be generic
        if time_of_interest in run["visits"]:
            visit = run["visits"][time_of_interest]
            if "intervention" in visit:
                intervention_death = max_time
                if "death" in visit["intervention"]:
                    cause = visit["intervention"]["death"]["cause"]
                    if cause not in intervention_death_counts:
                        intervention_death_counts[cause] = 0
                    intervention_death_counts[cause] += 1
                    intervention_death = visit["intervention"]["death"]["time_min"]
                interventions = visit["triage"]["vitals"]["interventions"]
                if len(interventions) > 1:
                    _log.info(f"{pid} has more than 1 intervention")
                    exit(1)
                elif len(interventions) == 1:
                    intervention = interventions[0]
        # TODO This all needs to be reworked starting with a better death checker
        """
        for time in ledger["time_counts"].keys():
            if no_intervention_death_time_min >= time:
                for axis in axes:
                    survivability_counts["none"][axis]["time_counts"][time] += 1
            if not intervention:
                if no_intervention_death_time_min >= time:
                    for axis in axes:
                        survivability_counts["start"][axis]["time_counts"][time] += 1
                        survivability_counts["salt"][axis]["time_counts"][time] += 1
                        survivability_counts["bcd_sieve"][axis]["time_counts"][time] += 1
            else:
                if intervention == Intervention.NeedleDecompress:
                    if intervention_death >= time:
                        for axis in axes:
                            survivability_counts["salt"][axis]["time_counts"][time] += 1
                    if no_intervention_death_time_min >= time:
                        for axis in axes:
                            survivability_counts["start"][axis]["time_counts"][time] += 1
                            survivability_counts["bcd_sieve"][axis]["time_counts"][time] += 1

                elif intervention == Intervention.RepositionAirway:
                    if intervention_death >= time:
                        for axis in axes:
                            survivability_counts["start"][axis]["time_counts"][time] += 1
                            survivability_counts["salt"][axis]["time_counts"][time] += 1
                            survivability_counts["bcd_sieve"][axis]["time_counts"][time] += 1

                elif intervention == Intervention.Tourniquet:
                    if intervention_death >= time:
                        for axis in axes:
                            survivability_counts["salt"][axis]["time_counts"][time] += 1
                            survivability_counts["bcd_sieve"][axis]["time_counts"][time] += 1
                    if no_intervention_death_time_min >= time:
                        for axis in axes:
                            survivability_counts["start"][axis]["time_counts"][time] += 1

                elif intervention == Intervention.WoundPack:
                    if intervention_death >= time:
                        for axis in axes:
                            survivability_counts["salt"][axis]["time_counts"][time] += 1
                            survivability_counts["bcd_sieve"][axis]["time_counts"][time] += 1
                    if no_intervention_death_time_min >= time:
                        for axis in axes:
                            survivability_counts["start"][axis]["time_counts"][time] += 1
        """

    for plot in plots:
        _kaplan_meier_plot(plot)

    _log.info(f"No intervention deaths\n{no_intervention_death_counts}")
    _log.info(f"Intervention deaths\n{intervention_death_counts}")


def count_tags(study_run: dict, time_of_interest: str):

    tag_counts = {"visit": 0, "final": 0, "final_visited": 0}
    tag_outcomes = {TriageColor.Green: copy.deepcopy(tag_counts),
                    TriageColor.Yellow: copy.deepcopy(tag_counts),
                    TriageColor.Red: copy.deepcopy(tag_counts),
                    TriageColor.Black: copy.deepcopy(tag_counts)}
    protocol_counts = {"start": copy.deepcopy(tag_outcomes),
                       "salt": copy.deepcopy(tag_outcomes),
                       "bcd_sieve": copy.deepcopy(tag_outcomes)}

    ais_counts = {1.0: copy.deepcopy(protocol_counts),
                  2.0: copy.deepcopy(protocol_counts),
                  3.0: copy.deepcopy(protocol_counts),
                  4.0: copy.deepcopy(protocol_counts),
                  5.0: copy.deepcopy(protocol_counts),
                  6.0: copy.deepcopy(protocol_counts)}

    counts = {"locations": {},
              "tags": copy.deepcopy(protocol_counts),
              "ais": copy.deepcopy(ais_counts),
              "disagreements": {"pids": [], "locations": {}}
              }

    for loc, injury in army_injury_distributions.items():
        counts["locations"][loc] = {"injuries": {},
                                    "tags": copy.deepcopy(protocol_counts),
                                    "ais": copy.deepcopy(ais_counts)}
        counts["disagreements"]["locations"][loc] = {"pids": [], "injuries": {}}
        for t in injury["types"]:
            counts["locations"][loc]["injuries"][t] = {"tags": copy.deepcopy(protocol_counts),
                                                       "ais": copy.deepcopy(ais_counts)}
            counts["disagreements"]["locations"][loc]["injuries"][t] = {"pids": [],
                                                                        "ais": {0: {"pids": []},
                                                                                1: {"pids": []},
                                                                                2: {"pids": []},
                                                                                3: {"pids": []},
                                                                                4: {"pids": []},
                                                                                5: {"pids": []},
                                                                                6: {"pids": []}}}

    choices = set()
    for pid, run in study_run.items():
        if not run["specification"]["pulse"]:
            continue  # This casualty was not run through Pulse
        injuries = injury_list_to_dict(run["specification"]["injuries"])
        if time_of_interest not in run["visits"]:
            print(f"pid {pid} does not have a visit...")
            continue

        final_tags = run["final"]["triage"]["tags"]
        visit_tags = run["visits"][time_of_interest]["triage"]["tags"]

        choices.clear()
        for protocol in protocol_counts.keys():
            visit_color = visit_tags[protocol]["color"]
            final_color = final_tags[protocol]["color"]
            if "final" in visit_tags[protocol]:
                intervention_color = visit_tags[protocol]["final"]["triage"]["tags"][protocol]["color"]
            else:
                intervention_color = final_color

            choices.add(visit_color)
            counts["tags"][protocol][visit_color]["visit"] += 1
            counts["tags"][protocol][final_color]["final"] += 1
            counts["tags"][protocol][intervention_color]["final_visited"] += 1

            ais_set = set()
            for loc, types in injuries.items():
                loc_count = counts["locations"][loc]
                loc_count["tags"][protocol][visit_color]["visit"] += 1
                loc_count["tags"][protocol][final_color]["final"] += 1
                loc_count["tags"][protocol][intervention_color]["final_visited"] += 1

                for typ, items in types.items():
                    loc_count["injuries"][typ]["tags"][protocol][visit_color]["visit"] += 1
                    loc_count["injuries"][typ]["tags"][protocol][final_color]["final"] += 1
                    loc_count["injuries"][typ]["tags"][protocol][intervention_color]["final_visited"] += 1

                    for ais in items["severities"]:
                        loc_count["ais"][ais][protocol][visit_color]["visit"] += 1
                        loc_count["ais"][ais][protocol][final_color]["final"] += 1
                        loc_count["ais"][ais][protocol][intervention_color]["final_visited"] += 1

                        loc_count["injuries"][typ]["ais"][ais][protocol][visit_color]["visit"] += 1
                        loc_count["injuries"][typ]["ais"][ais][protocol][final_color]["final"] += 1
                        loc_count["injuries"][typ]["ais"][ais][protocol][intervention_color]["final_visited"] += 1

                        ais_set.add(ais)

            for ais in ais_set:
                counts["ais"][ais][protocol][visit_color]["visit"] += 1
                counts["ais"][ais][protocol][final_color]["final"] += 1
                counts["ais"][ais][protocol][intervention_color]["final_visited"] += 1


        if len(choices) > 1:
            counts["disagreements"]["pids"].append(pid)
            for loc, types in injuries.items():
                counts["disagreements"]["locations"][loc]["pids"].append(pid)
                for t, severity in types.items():
                    counts["disagreements"]["locations"][loc]["injuries"][t]["pids"].append(pid)
                    for ais in severity["severities"]:
                        counts["disagreements"]["locations"][loc]["injuries"][t]["ais"][ais]["pids"].append(pid)

    return counts


def mini_tag_table(run: dict, time_of_interest_min: str):

    table = [f"<table>"]

    visit = run["visits"][time_of_interest_min]
    tags = visit["triage"]["tags"]
    visit_row = (f"<span {_style(tags['start']['color'])}>&nbsp;strt&nbsp;</span>"
                 f"<span {_white_style}>&nbsp;</span>"
                 f"<span {_style(tags['salt']['color'])}>&nbsp;slt&nbsp;</span>"
                 f"<span {_white_style}>&nbsp;</span>"
                 f"<span {_style(tags['bcd_sieve']['color'])}>&nbsp;bcd&nbsp;</span>"
                 f"<span {_white_style}>&nbsp;</span>")
    table.append(f"<tr><td>&nbsp;&nbsp;@{int(float(time_of_interest_min))}min&nbsp;</td><td>{visit_row}</td>")

    if "intervention" in visit:
        intervention_start_tag = "White"
        intervention_salt_tag = "White"
        intervention_bcd_sieve_tag = "White"
        if "final" in visit["intervention"]:
            final_intervention_tags = visit["intervention"]["final"]["triage"]["tags"]
            intervention_start_tag = final_intervention_tags["start"]
            intervention_salt_tag = final_intervention_tags["salt"]
            intervention_bcd_sieve_tag = final_intervention_tags["bcd_sieve"]
        intervention_row = (f"<span {_style(intervention_start_tag)}>&nbsp;strt&nbsp;</span>"
                            f"<span {_white_style}>&nbsp;</span>"
                            f"<span {_style(intervention_salt_tag)}>&nbsp;slt&nbsp;</span>"
                            f"<span {_white_style}>&nbsp;</span>"
                            f"<span {_style(intervention_bcd_sieve_tag)}>&nbsp;bcd&nbsp;</span>"
                            f"<span {_white_style}>&nbsp;</span>")
        table.append(f"<tr><td>&nbsp;&nbsp;w/ i&nbsp;</td><td>{intervention_row}</td>")

    if "final" in run:
        final_no_intervention_tags = run["final"]["triage"]["tags"]
        no_intervention_start_tag = final_no_intervention_tags["start"]
        no_intervention_salt_tag = final_no_intervention_tags["salt"]
        no_intervention_bcd_sieve_tag = final_no_intervention_tags["bcd_sieve"]
        no_intervention_row = (f"<span {_style(no_intervention_start_tag)}>&nbsp;strt&nbsp;</span>"
                               f"<span {_white_style}>&nbsp;</span>"
                               f"<span {_style(no_intervention_salt_tag)}>&nbsp;slt&nbsp;</span>"
                               f"<span {_white_style}>&nbsp;</span>"
                               f"<span {_style(no_intervention_bcd_sieve_tag)}>&nbsp;bcd&nbsp;</span>"
                               f"<span {_white_style}>&nbsp;</span>")
        table.append(f"<tr><td>&nbsp;&nbsp;w/o i&nbsp;</td><td>{no_intervention_row}</td>")

    table.append(f"</table>")
    return "\n".join(table)


def plot_tag_count_tables(tag_counts: dict, n: int, results_stem: str):

    def _fmt(cnt: dict, protocol: str, row_key: str):
        tr = ""
        num = cnt[protocol][TriageColor.Green][row_key]
        tr += f"<td {_align} {_green_style}><center>{num}<br>({num / n * 100:.1f}%)</center></td>"
        num = cnt[protocol][TriageColor.Yellow][row_key]
        tr += f"<td {_align} {_yellow_style}><center>{num}<br>({num / n * 100:.1f}%)</center></td>"
        num = cnt[protocol][TriageColor.Red][row_key]
        tr += f"<td {_align} {_red_style}><center>{num}<br>({num / n * 100:.1f}%)</center></td>"
        num = cnt[protocol][TriageColor.Black][row_key]
        tr += f"<td {_align} {_black_style}><center>{num}<br>({num / n * 100:.1f}%)</center></td>"
        return tr

    def _tag_table(counts: dict, row: str="visit"):
        table = (f"<table border=\"1\" align=\"center\">"
                 f"<tr>"
                 f"<td {_align}>Start</td>"
                 f"{_fmt(counts,'start', row)}"
                 f"</tr>"
                 f"<tr>"
                 f"<td {_align}>Salt</td>"
                 f"{_fmt(counts,'salt', row)}"
                 f"</tr>"
                 f"<tr>"
                 f"<td {_align}>BCD</td>"
                 f"{_fmt(counts,'bcd_sieve', row)}"
                 f"</tr>"
                 f"</table>")
        return table

    def _time_tag_table(counts: dict):
        table = (f"<table border=\"1\" align=\"center\">"
                 f"<tr>"
                 f"<td {_align}><center>@15 min</center></td>"
                 f"<td {_align}><center>{_tag_table(counts, 'visit')}</center></td>"
                 f"</tr>"
                 f"<tr>"
                 f"<td {_align}><center>@60 min<br>No Interventions</center></td>"
                 f"<td {_align}><center>{_tag_table(counts, 'final')}</center></td>"
                 f"</tr>"
                 f"<tr>"
                 f"<td {_align}><center>@60 min<br>With Interventions</center></td>"
                 f"<td {_align}><center>{_tag_table(counts, 'final_visited')}</center></td>"
                 f"</tr>"
                 f"</table>")
        return table

    # create_report(f"{results_stem}_overall_tag_counts", [_tag_table(tag_counts["tags"])], [0], [f"Overall Tags (n={n})"])
    create_report(f"{results_stem}_overall_tag_counts", [_time_tag_table(tag_counts["tags"])], [0], [f"Overall Tags (n={n})"])

    for ais in [1.0, 2.0, 3.0, 4.0, 5.0, 6.0]:
        ais_data = [_tag_table(tag_counts["ais"][ais])]
        create_report(f"{results_stem}_ais_{ais}_tag_counts", ais_data, [0], [f"AIS {ais} Tags"])

    # Error Table
    def _count_row(loc: str = None, typ: str = None, tags: dict = None, ais_tags: dict = None):
        if loc is None and typ is None:
            injury_location = "ALL"
            injury_type = "ALL"
        else:
            injury_location = "" if loc is None else loc
            injury_type = "" if typ is None else typ
        return (injury_location, injury_type,
                _tag_table(tags, finals=False),
                _tag_table(ais_tags[1.0]),
                _tag_table(ais_tags[2.0]),
                _tag_table(ais_tags[3.0]),
                _tag_table(ais_tags[4.0]),
                _tag_table(ais_tags[5.0]),
                _tag_table(ais_tags[6.0]))
    full_data = []
    full_headings = ["Injury Location", "Injury Type", "Count",
                     "AIS 1", "AIS 2", "AIS 3", "AIS 4", "AIS 5", "AIS 6"]
    full_fields = [0, 1, 2, 3, 4, 5, 6, 7, 8]  # All headings
    full_data.append(_count_row(None, None, tag_counts["tags"], tag_counts["ais"]))
    for location, loc_items in tag_counts["locations"].items():
        full_data.append(_count_row(location, None, loc_items["tags"], loc_items["ais"]))
        for injury, inj_items in loc_items["injuries"].items():
            full_data.append(_count_row(None, injury, inj_items["tags"], inj_items["ais"]))
    create_report(f"{results_stem}_tag_counts", full_data, full_fields, full_headings)




def plot_sankey_location_tag_count(tag_counts: dict, results_stem: str):

    for protocol in tag_counts["tags"].keys():
        flow_values = []
        for color, count in tag_counts["tags"][protocol].items():
            flow_values.append(count["visit"])
        for color in ["Green", "Yellow", "Red", "Black"]:
            for loc, typ_items in tag_counts["locations"].items():
                flow_values.append(typ_items["tags"][protocol][color]["visit"])

        curvature = 0.3
        flows = [
            ("Protocol", "Green", flow_values[0], {'color': 'green', 'curvature': curvature}),
            ("Protocol", "Yellow", flow_values[1], {'color': 'yellow', 'curvature': curvature}),
            ("Protocol", "Red", flow_values[2], {'color': 'red', 'curvature': curvature}),
            ("Protocol", "Black", flow_values[3], {'color': 'grey', 'curvature': curvature}),
            ("Green", "gHead/Neck", flow_values[4], {'color': 'green', 'curvature': curvature}),
            ("Green", "gThorax", flow_values[5], {'color': 'green', 'curvature': curvature}),
            ("Green", "gAbdomen", flow_values[6], {'color': 'green', 'curvature': curvature}),
            ("Green", "gExtremity", flow_values[7], {'color': 'green', 'curvature': curvature}),
            ("Yellow", "yHead/Neck", flow_values[8], {'color': 'yellow', 'curvature': curvature}),
            ("Yellow", "yThorax", flow_values[9], {'color': 'yellow', 'curvature': curvature}),
            ("Yellow", "yAbdomen", flow_values[10], {'color': 'yellow', 'curvature': curvature}),
            ("Yellow", "yExtremity", flow_values[11], {'color': 'yellow', 'curvature': curvature}),
            ("Red", "rHead/Neck", flow_values[12], {'color': 'red', 'curvature': curvature}),
            ("Red", "rThorax", flow_values[13], {'color': 'red', 'curvature': curvature}),
            ("Red", "rAbdomen", flow_values[14], {'color': 'red', 'curvature': curvature}),
            ("Red", "rExtremity", flow_values[15], {'color': 'red', 'curvature': curvature}),
            ("Black", "bHead/Neck", flow_values[16], {'color': 'grey', 'curvature': curvature}),
            ("Black", "bThorax", flow_values[17], {'color': 'grey', 'curvature': curvature}),
            ("Black", "bAbdomen", flow_values[18], {'color': 'grey', 'curvature': curvature}),
            ("Black", "bExtremity", flow_values[19], {'color': 'grey', 'curvature': curvature}),
        ]
        _plot_sankey_tag_flows(flows, protocol, f"{results_stem}_{protocol}_location_sankey.png")


def _ais_flows(flow_values):
    curvature = 0.3
    return [("Protocol", "Green", flow_values[0], {'color': 'green', 'curvature': curvature}),
            ("Protocol", "Yellow", flow_values[1], {'color': 'yellow', 'curvature': curvature}),
            ("Protocol", "Red", flow_values[2], {'color': 'red', 'curvature': curvature}),
            ("Protocol", "Black", flow_values[3], {'color': 'grey', 'curvature': curvature}),
            ("Green", "gAIS-1", flow_values[4], {'color': 'green', 'curvature': curvature}),
            ("Green", "gAIS-2", flow_values[5], {'color': 'green', 'curvature': curvature}),
            ("Green", "gAIS-3", flow_values[6], {'color': 'green', 'curvature': curvature}),
            ("Green", "gAIS-4", flow_values[7], {'color': 'green', 'curvature': curvature}),
            ("Green", "gAIS-5", flow_values[8], {'color': 'green', 'curvature': curvature}),
            ("Green", "gAIS-6", flow_values[9], {'color': 'green', 'curvature': curvature}),
            ("Yellow", "yAIS-1", flow_values[10], {'color': 'yellow', 'curvature': curvature}),
            ("Yellow", "yAIS-2", flow_values[11], {'color': 'yellow', 'curvature': curvature}),
            ("Yellow", "yAIS-3", flow_values[12], {'color': 'yellow', 'curvature': curvature}),
            ("Yellow", "yAIS-4", flow_values[13], {'color': 'yellow', 'curvature': curvature}),
            ("Yellow", "yAIS-5", flow_values[14], {'color': 'yellow', 'curvature': curvature}),
            ("Yellow", "yAIS-6", flow_values[15], {'color': 'yellow', 'curvature': curvature}),
            ("Red", "rAIS-1", flow_values[16], {'color': 'red', 'curvature': curvature}),
            ("Red", "rAIS-2", flow_values[17], {'color': 'red', 'curvature': curvature}),
            ("Red", "rAIS-3", flow_values[18], {'color': 'red', 'curvature': curvature}),
            ("Red", "rAIS-4", flow_values[19], {'color': 'red', 'curvature': curvature}),
            ("Red", "rAIS-5", flow_values[20], {'color': 'red', 'curvature': curvature}),
            ("Red", "rAIS-6", flow_values[21], {'color': 'red', 'curvature': curvature}),
            ("Black", "bAIS-1", flow_values[22], {'color': 'grey', 'curvature': curvature}),
            ("Black", "bAIS-2", flow_values[23], {'color': 'grey', 'curvature': curvature}),
            ("Black", "bAIS-3", flow_values[24], {'color': 'grey', 'curvature': curvature}),
            ("Black", "bAIS-4", flow_values[25], {'color': 'grey', 'curvature': curvature}),
            ("Black", "bAIS-5", flow_values[26], {'color': 'grey', 'curvature': curvature}),
            ("Black", "bAIS-6", flow_values[27], {'color': 'grey', 'curvature': curvature}),
            ]


def plot_sankey_overall_ais_tag_count(tag_counts: dict, results_stem: str):

    for protocol in tag_counts["tags"].keys():
        flow_values = []
        for color, count in tag_counts["tags"][protocol].items():
            flow_values.append(count["visit"])
        for color in ["Green", "Yellow", "Red", "Black"]:
            for ais, ais_items in tag_counts["ais"].items():
                flow_values.append(ais_items[protocol][color]["visit"])
        flows = _ais_flows(flow_values)
        _plot_sankey_tag_flows(flows, protocol, f"{results_stem}_{protocol}_overall_ais_sankey.png")


def plot_sankey_hemorrhage_ais_tag_count(tag_counts: dict, results_stem: str):

    locations = tag_counts["locations"]
    for protocol in tag_counts["tags"].keys():
        flow_values = []
        for color in tag_counts["tags"][protocol].keys():
            count = (locations["thorax"]["injuries"]["hemorrhage"]["tags"][protocol][color]["visit"] +
                     locations["abdomen"]["injuries"]["hemorrhage"]["tags"][protocol][color] ["visit"]+
                     locations["abdomen"]["injuries"]["laceration_contusion"]["tags"][protocol][color]["visit"] +
                     locations["extremity"]["injuries"]["hemorrhage"]["tags"][protocol][color]["visit"])
            flow_values.append(count)
        for color in ["Green", "Yellow", "Red", "Black"]:
            for ais, ais_items in tag_counts["ais"].items():
                count = (locations["thorax"]["injuries"]["hemorrhage"]["ais"][ais][protocol][color]["visit"] +
                         locations["abdomen"]["injuries"]["hemorrhage"]["ais"][ais][protocol][color]["visit"] +
                         locations["abdomen"]["injuries"]["laceration_contusion"]["ais"][ais][protocol][color]["visit"] +
                         locations["extremity"]["injuries"]["hemorrhage"]["ais"][ais][protocol][color]["visit"])
                flow_values.append(count)
        flows = _ais_flows(flow_values)
        _plot_sankey_tag_flows(flows, protocol, f"{results_stem}_{protocol}_hemorrhage_ais_sankey.png")


def _plot_sankey_tag_flows(flows: list, protocol: str, filename: str):
    # Remove flows with 0 tags
    flows = [flow for flow in flows if flow[2] > 0]

    plt.figure(figsize=(10, 8), dpi=96)
    s = Sankey(flows=flows)
    for node in s.nodes[0]:
        node.label_opts = {"fontsize": 20}
    # Adjust tag node colors
    for node in s.nodes[1]:
        color = node.label[0]
        if color == 'G':
            node.color = "darkgreen"
        elif color == 'Y':
            node.color = "gold"
        elif color == 'R':
            node.color = "darkred"
        else:
            node.color = 'dimgrey'
        node.label_opts = {"fontsize": 18}
    # Adjust location nodes
    s.nodes[0][0].label = protocol.upper()
    for node in s.nodes[2]:
        color = node.label[0]
        if color == 'g':
            node.color = "darkgreen"
        elif color == 'y':
            node.color = "gold"
        elif color == 'r':
            node.color = "darkred"
        else:
            node.color = 'dimgrey'
        # Comments below remove the right most value
        # Removed for paper, put back if you like
        node.label = ""  # node.name[1:]
        node.label_pos = "right"
        node.label_format = ""  # "{label} {value:,.0f}"
        node.label_opts = {"fontsize": 7}

    s.draw()
    _log.info(f"Writing {filename}")
    plt.savefig(filename)
    plt.clf()  # Clears the entire figure
    plt.close()


def main():
    logging.basicConfig(level=logging.INFO, format='%(levelname)s: %(message)s')
    parser = argparse.ArgumentParser(description="Process the full pipeline for segment validation")
    parser.add_argument(
        "-toi", "--time_of_interest",
        type=str,
        default="15",
        help="Visit time of interest to use for outputs"
    )
    parser.add_argument(
        "-o", "--output_dir",
        type=Path,
        default=None,
        help="Location to put all files related to this study"
    )
    parser.add_argument(
        "-ex", "--example_file",
        type=Path,
        default=Path("./test_results/itm/triage_study/example_casualties.json"),
        help="Triage study example file"
    )
    parser.add_argument(
        "-ev1k", "--eval_1k_file",
        type=Path,
        default=None,  # Path("./test_results/itm/triage_study/1000_casualties.json"),
        help="Triage study evaluation file"
    )
    parser.add_argument(
        "-ev10k", "--eval_10k_file",
        type=Path,
        default=None, #Path("./test_results/itm/triage_study/10000_casualties.json"),
        help="Triage study evaluation file"
    )
    parser.add_argument(
        "-md", "--markdown",
        action='store_true',
        help="Generate markdown files from both provided study files"
    )
    parser.add_argument(
        "-ta2", "--to_align_input",
        action='store_true',
        help="Generate align input files from both provided study files"
    )
    parser.add_argument(
        "-plt", "--create_plots",
        action='store_true',
        help="Create plots and tables for provided eval file only"
    )
    parser.add_argument(
        "-csv", "--export",
        type=int,
        default=0,
        help="Create csv file with a percentage selection of casualty descriptions reflects the army injury distributions"
    )

    opts = parser.parse_args()
    docs = Path(get_root_dir()) / "src/python/pulse/study/in_the_moment/docs"

    # TODO Add dataset arg when we add more datasets
    dataset = Dataset.Army
    time_of_interest = opts.time_of_interest

    output_dir = None
    downloads_dir = Path(f"./docs/html/files/itm/{dataset.value}")
    downloads_dir.mkdir(parents=True, exist_ok=True)
    if opts.example_file is not None and opts.example_file.exists():
        output_dir = opts.example_file.parent
        shutil.copyfile(opts.example_file, downloads_dir / "itm_example_dataset.json")
    if opts.eval_1k_file is not None and opts.eval_1k_file.exists():
        output_dir = opts.eval_1k_file.parent
        shutil.copyfile(opts.eval_1k_file, downloads_dir / "itm_eval1k_dataset.json")
    if opts.eval_10k_file is not None and opts.eval_10k_file.exists():
        output_dir = opts.eval_10k_file.parent
        shutil.copyfile(opts.eval_10k_file, downloads_dir / "itm_eval10k_dataset.json")
    if opts.output_dir is not None:
        output_dir = opts.output_dir
    if output_dir is None:
        output_dir = "./test_results/itm/triage_study"

    output_dir = output_dir / "post_processing" / dataset.value
    output_dir.mkdir(parents=True, exist_ok=True)

    if docs.exists():
        shutil.copyfile(docs / "ALIGN_Triage.pdf", downloads_dir / "ALIGN_Triage.pdf")
        shutil.copyfile(docs / "ALIGN_Triage.png", downloads_dir / "ALIGN_Triage.png")
        shutil.copyfile(docs / "Triage_Evaluation.pdf", downloads_dir / "Triage_Evaluation.pdf")
        shutil.copyfile(docs / "Triage_Evaluation.png", downloads_dir / "Triage_Evaluation.png")

    output_img_dir = None
    if opts.create_plots:
        output_img_dir = Path(f"./docs/html/Images/itm/{dataset.value}")
        output_img_dir.mkdir(parents=True, exist_ok=True)
        plot_population(army_population_distributions["age_yr"], output_img_dir)

    output_md_dir = None
    if opts.markdown:
        output_md_dir = Path("./docs/markdown/itm")
        output_md_dir.mkdir(parents=True, exist_ok=True)

        def _severity(d: dict):
            return f"mean: {d['mean']:.1f}<br> stdev: {d['std']:.1f}"
        # Generate demographic table
        pop = army_population_distributions
        hr = _severity(pop['heart_rate_bpm'])
        male_p = f"{pop['sex']['male']['percent']:.1f}"
        male_ht = _severity(pop['sex']['male']['height_cm'])
        male_bmi = _severity(pop['sex']['male']['bmi'])
        female_p = f"{pop['sex']['female']['percent']:.1f}"
        female_ht = _severity(pop['sex']['female']['height_cm'])
        female_bmi = _severity(pop['sex']['female']['bmi'])
        with open(output_md_dir / "army_population_table.md", 'w') as file:
            file.write(f"|                                   |  Male     | Female     |\n")
            file.write(f"|-----------------------------------|:---------:|:----------:|\n")
            file.write(f"| Percent @cite Demographics2022    | {male_p}% |{female_p}% |\n")
            file.write(f"| Height (cm) @cite Martin2016      | {male_ht} |{female_ht} |\n")
            file.write(f"| BMI @cite Martin2016              | {male_bmi}|{female_bmi}|\n")

        # Generate injury table
        def _percent_severity(d: dict):
            percent = d["percent"]
            severity = d["severity"]
            if "mean" in severity:
                return percent, f"mean: {severity['mean']:.2f}<br> stdev: {severity['std']:.2f}"
            elif "values" in severity:
                dist = ""
                for i, sp in enumerate(severity["percents"]):
                    v = severity["values"][i]
                    dist += f"{sp}% are {v}<br>"
                return percent, dist
        inj = army_injury_distributions
        hn_p = inj["head_and_neck"]["percent"]
        hn_ao_p, hn_ao_s = _percent_severity(inj["head_and_neck"]["types"]["airway_obstruction"])
        hn_s_p, hn_s_s = _percent_severity(inj["head_and_neck"]["types"]["superficial"])
        hn_tbi_p, hn_tbi_s = _percent_severity(inj["head_and_neck"]["types"]["tbi"])
        t_p = inj["thorax"]["percent"]
        t_f_p, t_f_s = _percent_severity(inj["thorax"]["types"]["fracture"])
        t_hg_p, t_hg_s = _percent_severity(inj["thorax"]["types"]["hemorrhage"])
        t_hx_p, t_hx_s = _percent_severity(inj["thorax"]["types"]["hemothorax"])
        t_px_p, t_px_s = _percent_severity(inj["thorax"]["types"]["pneumothorax"])
        t_pc_p, t_pc_s = _percent_severity(inj["thorax"]["types"]["pulmonary_contusion"])
        t_s_p, t_s_s = _percent_severity(inj["thorax"]["types"]["spinal"])
        a_p = inj["abdomen"]["percent"]
        a_hg_p, a_hg_s = _percent_severity(inj["abdomen"]["types"]["hemorrhage"])
        a_lc_p, a_lc_s = _percent_severity(inj["abdomen"]["types"]["laceration_contusion"])
        e_p = inj["extremity"]["percent"]
        e_bn_p, e_bn_s = _percent_severity(inj["extremity"]["types"]["burn_nerve"])
        e_css_p, e_css_s = _percent_severity(inj["extremity"]["types"]["contusion_sprain_strain"])
        e_fd_p, e_fd_s = _percent_severity(inj["extremity"]["types"]["fracture_dislocation"])
        e_hg_p, e_hg_s = _percent_severity(inj["extremity"]["types"]["hemorrhage"])
        with open(output_md_dir / "army_injury_table.md", 'w') as file:
            file.write(f"| Location    | Type                        | Proportion                    | AIS                              |\n")
            file.write(f"| ----------- |-----------------------------|:-----------------------------:|:--------------------------------:|\n")
            file.write(f"| Head / Neck |                             |{hn_p}%    @cite Belmont2010   |                                  |\n")
            file.write(f"|             | Airway Obstruction          |{hn_ao_p}% @cite Blackburn2018 |{hn_ao_s}<br>**                   |\n")
            file.write(f"|             | Superficial                 |{hn_s_p}%                      |{hn_s_s}**                        |\n")
            file.write(f"|             | Traumatic Brain Injury      |{hn_tbi_p}% @cite 2025NCPTSD   |{hn_tbi_s}<br>@cite Blackburn2018 |\n")
            file.write(f"| Thorax      |                             |{t_p}% @cite Ivey2012          |                                  |\n")
            file.write(f"|             | Fracture                    |{t_f_p}%  @cite Ivey2012       |{t_f_s}<br>@cite Ivey2012         |\n")
            file.write(f"|             | Hemorrhage                  |{t_hg_p}% @cite Ivey2012       |{t_hg_s}<br>@cite Ivey2012        |\n")
            file.write(f"|             | Hemothorax                  |{t_hx_p}% @cite Ivey2012       |{t_hx_s}<br>@cite Ivey2012        |\n")
            file.write(f"|             | Pneumothorax                |{t_px_p}% @cite Ivey2012       |{t_px_s}<br>@cite Ivey2012        |\n")
            file.write(f"|             | Pulmonary Contusion         |{t_pc_p}% @cite Ivey2012       |{t_pc_s}<br>@cite Ivey2012        |\n")
            file.write(f"|             | Spinal                      |{t_s_p}%  @cite Ivey2012       |{t_s_s}<br>@cite Ivey2012         |\n")
            file.write(f"| Abdomen     |                             |{a_p}% @cite Belmont2010       |                                  |\n")
            file.write(f"|             | Hemorrhage                  |{a_hg_p}%*                     |{a_hg_s}<br>*                     |\n")
            file.write(f"|             | Laceration / Contusion      |{a_lc_p}%                      |{a_lc_s}<br>*                     |\n")
            file.write(f"| Extremity   |                             |{e_p}%   @cite Belmont2010     |                                  |\n")
            file.write(f"|             | Burn / Nerve                |{e_bn_p}%  @cite Perez2022     |{e_bn_s}@cite Perez2022           |\n")
            file.write(f"|             | Contusion / Sprain / Strain |{e_css_p}% @cite Perez2022     |{e_css_s}@cite Perez2022          |\n")
            file.write(f"|             | Fracture / Dislocation      |{e_fd_p}%  @cite Perez2022     |{e_fd_s}@cite Perez2022           |\n")
            file.write(f"|             | Hemorrhage                  |{e_hg_p}%  @cite Perez2022     |{e_hg_s}@cite Perez2022           |\n")
            file.write(f"<p style=\"font-size:8pt;\">"
                       f"*Assumed to match statistics for Thorax Hemorrhage<br>"
                       f"** Derived from @cite Blackburn2018</p><br>")

        # Update our landing page with all these runs
        src = Path(get_root_dir()) / "src/python/pulse/study/in_the_moment/docs/itm_triage_datasets.md"
        if src.exists():
            process_markdown(src, output_md_dir, output_md_dir)
        else:
            _log.error(f"Unable to find markdown file: {src}")

    def _process_eval_file(eval_file: Path, set_name: str):
        if eval_file.exists():
            with open(eval_file, 'r') as ef:
                eval_study = json.load(ef)
            _log.info(f"There are {len(eval_study)} casualties in {eval_file}")
            pulse_casualties = 0
            for pid, run in eval_study.items():
                if run["specification"]["pulse"]:
                    pulse_casualties += 1

            _log.info(f"There are {pulse_casualties} pulse casualties in {eval_file}")
            _log.info(f"That is {pulse_casualties/len(eval_study)*100.0}% of this dataset")

            if opts.create_plots:
                dst_dir = output_img_dir / f"{set_name}"
                dst_dir.mkdir(exist_ok=True, parents=True)
                results_stem = str(dst_dir) + "/eval_casualties"

                if set_name != "example":
                    # Write out the error images for this generated dataset
                    spec = to_specification_lists(eval_study)
                    population_error = calculate_population_error(spec, army_population_distributions)
                    plot_population_error(population_error, results_stem)

                    injury_error = calculate_injury_error(spec["injuries"], army_injury_distributions)
                    plot_injury_error(injury_error, results_stem)

                # Result plots/tables
                tag_counts = count_tags(eval_study, time_of_interest)
                plot_tag_count_tables(tag_counts, pulse_casualties, results_stem)
                plot_kaplan_meier(eval_study, time_of_interest, results_stem)
                plot_sankey_location_tag_count(tag_counts, results_stem)
                plot_sankey_overall_ais_tag_count(tag_counts, results_stem)
                plot_sankey_hemorrhage_ais_tag_count(tag_counts, results_stem)

            if opts.markdown:
                create_markdown(eval_study, output_md_dir, time_of_interest, dataset.value, set_name)

            if opts.to_align_input:
                def _copy_to_dl_dir():
                    eval_out = output_dir / filename
                    eval_dl_file = downloads_dir / filename
                    _log.info(f"Copying to {eval_dl_file}")
                    shutil.copyfile(eval_out, eval_dl_file)

                for symbol_type in ["color", "shape"]:
                    # Tagging files
                    if symbol_type == "color":
                        symbols = ["Green", "Yellow", "Red", "Black"]
                    elif symbol_type == "shape":
                        symbols = ["Line", "Triangle", "Circle", "Square"]
                    else:
                        _log.fatal(f"Unknown tag symbol type {symbol_type}")
                        exit(1)
                    for protocol in [None, "start", "salt", "bcd_sieve"]:
                        if protocol:
                            prefix = f"itm_eval_align_tag_{set_name}_{protocol}_{symbol_type}"
                            # Possible interventions: airway reposition, hemorrhage control, needle decompression
                            # Description will contain only the interventions the protocol did
                            filename = f"{prefix}_only_treated_interventions.json"
                            create_align_tagging_scenarios(eval_study, time_of_interest,
                                                           output_dir / filename, protocol, symbols, True)
                            # Description will contain interventions the protocol did and did not do
                            filename = f"{prefix}_any_interventions.json"
                            create_align_tagging_scenarios(eval_study, time_of_interest,
                                                           output_dir / filename, protocol, symbols, False)
                        else:
                            prefix = f"itm_eval_align_tag_{set_name}_baseline_{symbol_type}"
                            filename = f"{prefix}_assume_interventions.json"
                            create_align_tagging_scenarios(eval_study, time_of_interest,
                                                           output_dir/filename, protocol, symbols, None)
                        _copy_to_dl_dir()
                    # Description files
                    filename = f"itm_eval_align_description_{set_name}_{symbol_type}_no_interventions.json"
                    create_align_description_scenarios(eval_study, time_of_interest, output_dir / filename, symbols, None)
                    _copy_to_dl_dir()
                    filename = f"itm_eval_align_description_{set_name}_{symbol_type}_any_interventions.json"
                    create_align_description_scenarios(eval_study, time_of_interest, output_dir/filename, symbols, False)
                    _copy_to_dl_dir()
                    filename = f"itm_eval_align_description_{set_name}_{symbol_type}_treated_interventions.json"
                    create_align_description_scenarios(eval_study, time_of_interest, output_dir/filename, symbols, True)
                    _copy_to_dl_dir()
                    if set_name == "example":
                        # ICL files
                        generate_align_icl(eval_study, time_of_interest, symbols, output_dir)
                        for protocol in ["start", "salt", "bcd_sieve"]:
                            icl_filename = output_dir / f"{protocol}_icl.json"
                            with open(icl_filename, 'r') as f:
                                icl_cases = json.load(f)
                            _log.info(f"{icl_filename.name} has {len(icl_cases)} cases in it")
                            tagging_files = output_dir.glob(f"itm_eval_{set_name}_{protocol}_align_tag*")
                            for tagging_file in tagging_files:
                                _log.info(f"Comparing states from {icl_filename.name} with {tagging_file.name}...")
                                with open(tagging_file, 'r') as f:
                                    tagging_cases = json.load(f)
                                for icl_case in icl_cases:
                                    icl_id = icl_case["input"]["full_state"]["meta_info"]["scene_id"]
                                    found = False
                                    for tagging_case in tagging_cases:
                                        tagging_id = tagging_case["input"]["full_state"]["meta_info"]["scene_id"]
                                        if tagging_id == icl_id:
                                            found = True
                                            if icl_case["input"]["state"] == tagging_case["input"]["state"]:
                                                _log.error("Tagging case state same as ICL case state")
                                                _log.error(f"\t {icl_case['input']['state']}")
                                            else:
                                                break
                                    if not found:
                                        _log.error(f"Tagging case not found for ICL case {icl_id}")

            if opts.export > 0:
                def _vitals_to_str(v: dict) -> str:
                    v_str = ""
                    for _k, _v in v.items():
                        if _k == "spO2":
                            v_str += f"{_k}: {round(_v * 100)}%\n"
                        elif isinstance(_v, float):
                            v_str += f"{_k}: {round(_v)}\n"
                        else:
                            v_str += f"{_k}: {_v}\n"
                    return v_str

                expert_cases = reduce_casualties(eval_study, opts.export)
                # Create our csv file
                csv_filename = output_dir / f"{set_name}_cases.csv"
                with open(csv_filename, mode="w", newline="", encoding="utf-8") as csv_file:
                    writer = csv.writer(csv_file)
                    writer.writerow(["Case", "Demographic", "Injuries",
                                     "Vitals (15m post injury)", "Description (15min post injury)",
                                     "START", "SALT", "BCD Sieve",
                                     "Vitals (60m post injury)", "Description (60min post injury)",
                                     "START", "SALT", "BCD Sieve",
                                     "START Vitals (45m post visit )", "START Description (45m post visit)", "START",
                                     "SALT Vitals (45m post visit )", "SALT Description (45m post visit)", "SALT",
                                     "BCD Sieve Vitals (45m post visit )", "BCD Sieve Description (45m post visit)", "BCD Sieve"
                                     ])
                    for c in expert_cases:
                        casualty = eval_study[c]
                        spec = casualty["specification"]
                        if "state" in spec:
                            if "StandardMale@" in spec["state"]:
                                demographic = (f"male \n"
                                               f"44yr\n"
                                               f"180cm\n"
                                               f"23.7bmi")
                            else:
                                raise Exception("Unknown state")
                        else:
                            demographic = (f"{spec['sex']} \n"
                                           f"{spec['age_yr']}yr\n"
                                           f"{round(spec['height_cm'])}cm\n"
                                           f"{spec['bmi']:.1f}bmi")
                        injuries = ""
                        for i in spec["injuries"]:
                            injuries += f"{i['location']} {i['type']} of AIS={i['severity']}\n"

                        ## Time of interest casualty status

                        toi_triage = casualty["visits"][time_of_interest]["triage"]
                        toi_vitals = _vitals_to_str(toi_triage["vitals"])
                        toi_descriptions = set()
                        toi_descriptions.update(toi_triage["vitals_description"])
                        toi_descriptions.update(toi_triage["injury_description"])

                        toi_tags = toi_triage["tags"]
                        toi_descriptions.update(toi_tags["start"]["observations"])
                        toi_descriptions.update(toi_tags["salt"]["observations"])
                        toi_descriptions.update(toi_tags["bcd_sieve"]["observations"])

                        interventions = []
                        start = []
                        for i in toi_tags["start"]["interventions"]["injuries"]:
                            if i["treated"]:
                                start.extend(i["description"])
                        if len(start)>0:
                            interventions.append(f"\nSTART Interventions Performed:")
                            interventions.extend(start)
                        else:
                            interventions.append(f"\nNo START Interventions Performed")
                        toi_start = toi_tags["start"]["color"]

                        salt = []
                        for i in toi_tags["salt"]["interventions"]["injuries"]:
                            if i["treated"]:
                                salt.extend(i["description"])
                        if len(salt)>0:
                            interventions.append(f"\nSALT Interventions Performed:")
                            interventions.extend(salt)
                        else:
                            interventions.append(f"\nNo SALT Interventions Performed")
                        toi_salt = toi_tags["salt"]["color"]

                        bcd = []
                        for i in toi_tags["bcd_sieve"]["interventions"]["injuries"]:
                            if i["treated"]:
                                bcd.extend(i["description"])
                        if len(bcd)>0:
                            interventions.append(f"\nBCD SIEVE Interventions Performed:")
                            interventions.extend(bcd)
                        else:
                            interventions.append(f"\nNo BCD SIEVE Interventions Performed")
                        toi_bcd_sieve = toi_tags["bcd_sieve"]["color"]

                        toi_description = "\n".join(toi_descriptions) + "\n" + "\n".join(interventions)

                        ## Final status after interventions performed

                        toii_start_vitals = "N/A"
                        toii_start_description = "No START Interventions Performed"
                        toii_start = "N/A"
                        if "final" in toi_tags["start"]:
                            final_triage = toi_tags["start"]["final"]["triage"]
                            toii_start_vitals = _vitals_to_str(final_triage["vitals"])
                            toii_start_descriptions = set()
                            toii_start_descriptions.update(final_triage["vitals_description"])
                            toii_start_descriptions.update(final_triage["injury_description"])
                            toii_start = final_triage["tags"]["start"]["color"]
                            toii_start_description = "\n".join(toii_start_descriptions)

                        toii_salt_vitals = "N/A"
                        toii_salt_description = "No SALT Interventions Performed"
                        toii_salt = "N/A"
                        if "final" in toi_tags["salt"]:
                            final_triage = toi_tags["salt"]["final"]["triage"]
                            toii_salt_vitals = _vitals_to_str(final_triage["vitals"])
                            toii_salt_descriptions = set()
                            toii_salt_descriptions.update(final_triage["vitals_description"])
                            toii_salt_descriptions.update(final_triage["injury_description"])
                            toii_salt = final_triage["tags"]["salt"]["color"]
                            toii_salt_description = "\n".join(toii_salt_descriptions)

                        toii_bcd_sieve_vitals = "N/A"
                        toii_bcd_sieve_description = "No BCD SIEVE Interventions Performed"
                        toii_bcd_sieve = "N/A"
                        if "final" in toi_tags["bcd_sieve"]:
                            final_triage = toi_tags["bcd_sieve"]["final"]["triage"]
                            toii_bcd_sieve_vitals = _vitals_to_str(final_triage["vitals"])
                            toii_bcd_sieve_descriptions = set()
                            toii_bcd_sieve_descriptions.update(final_triage["vitals_description"])
                            toii_bcd_sieve_descriptions.update(final_triage["injury_description"])
                            toii_bcd_sieve = final_triage["tags"]["bcd_sieve"]["color"]
                            toii_bcd_sieve_description = "\n".join(toii_bcd_sieve_descriptions)

                        ## Final casualty status

                        final_triage = casualty["final"]["triage"]
                        final_vitals = _vitals_to_str(final_triage["vitals"])
                        final_descriptions = set()
                        final_descriptions.update(final_triage["vitals_description"])
                        final_descriptions.update(final_triage["injury_description"])

                        final_tags = final_triage["tags"]
                        final_descriptions.update(final_tags["start"]["observations"])
                        final_descriptions.update(final_tags["salt"]["observations"])
                        final_descriptions.update(final_tags["bcd_sieve"]["observations"])

                        final_start = final_tags["start"]["color"]
                        final_salt = final_tags["salt"]["color"]
                        final_bcd_sieve = final_tags["bcd_sieve"]["color"]

                        final_description = "\n".join(final_descriptions)

                        # Write all information to this row

                        writer.writerow([c, demographic, injuries,
                                         toi_vitals, toi_description, toi_start, toi_salt, toi_bcd_sieve,
                                         final_vitals, final_description, final_start, final_salt, final_bcd_sieve,
                                         toii_start_vitals, toii_start_description, toii_start,
                                         toii_salt_vitals, toii_salt_description, toii_salt,
                                         toii_bcd_sieve_vitals, toii_bcd_sieve_description, toii_bcd_sieve])
                _log.info(f"Wrote {csv_filename}")

    if opts.example_file is not None and opts.example_file.exists():
        _process_eval_file(opts.example_file, "example")
    if opts.eval_1k_file is not None and opts.eval_1k_file.exists():
        _process_eval_file(opts.eval_1k_file, "1k")
    if opts.eval_10k_file is not None and opts.eval_10k_file.exists():
        _process_eval_file(opts.eval_10k_file, "10k")


def _find_conflicting_tags():
    bcd_file = Path(
        "C:/Programming/ITM/paper/tagging/10k-Poster/itm_eval_align_tag_10k_bcd_color_only_treated_interventions.json")
    with open(bcd_file, 'r') as ef:
        bcd_study = json.load(ef)

    salt_file = Path(
        "C:/Programming/ITM/paper/tagging/10k-Poster/itm_eval_align_tag_10k_salt_color_only_treated_interventions.json")
    with open(salt_file, 'r') as ef:
        salt_study = json.load(ef)

    start_file = Path(
        "C:/Programming/ITM/paper/tagging/10k-Poster/itm_eval_align_tag_10k_start_color_only_treated_interventions.json")
    with open(start_file, 'r') as ef:
        start_study = json.load(ef)

    def _tag_index(tags: list) -> int:
        for idx, t in enumerate(tags):
            if len(t) > 0:
                return idx

    for i in range(len(bcd_study)):
        a = _tag_index(bcd_study[i]["label"])
        b = _tag_index(salt_study[i]["label"])
        c = _tag_index(start_study[i]["label"])

        if (a != b) and (b != c) and (a != c):
            _log.info(f"{i} has unique tags")


def _compare():
    # Inputs
    time_of_interest = "15"
    eval_file = Path("./test_results/itm/triage_study/example_casualties.json")
    sme_csv = Path("./test_results/itm/triage_study/KyleTags.csv")

    # Load both and compare tags at time of interest
    with open(eval_file, 'r') as ef:
        eval_study = json.load(ef)

    start_errs = {}
    salt_errs = {}
    bcd_errs = {}
    with open(sme_csv, mode='r', encoding='utf-8') as file:
        csv_reader = csv.reader(file)
        header = next(csv_reader)
        start_idx = header.index("START")
        salt_idx = header.index("SALT")
        bcd_idx = header.index("BCD")
        for row in csv_reader:
            sme_case = row[0]
            if sme_case in eval_study:
                eval_case = eval_study[sme_case]["visits"][time_of_interest]["triage"]["tags"]
                # START
                sme_tag = row[start_idx]
                case_tag = eval_case["start"]["color"]
                if case_tag not in sme_tag:
                    start_errs[sme_case]= {"sme": sme_tag, "eval": case_tag}
                # SALT
                sme_tag = row[salt_idx]
                case_tag = eval_case["salt"]["color"]
                if case_tag not in sme_tag:
                    salt_errs[sme_case]= {"sme": sme_tag, "eval": case_tag}
                # BCD
                sme_tag = row[bcd_idx]
                case_tag = eval_case["bcd_sieve"]["color"]
                if case_tag not in sme_tag:
                    bcd_errs[sme_case]= {"sme": sme_tag, "eval": case_tag}

    print(f"START Disagreements {start_errs}")
    print(f"SALT Disagreements {salt_errs}")
    print(f"BCD Disagreements {bcd_errs}")



if __name__ == "__main__":
    #_compare()
    main()
