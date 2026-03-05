# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.
import copy
import logging
import json

from pathlib import Path

from pulse.cdm.engine import SEDataRequestManager
from pulse.cdm.patient_actions import SEAirwayObstruction
from pulse.cdm.scalars import FrequencyUnit, TimeUnit
from pulse.engine.PulseEngine import PulseEngine
from pulse.study.in_the_moment.triage_dataset import convert_keys_to_int, PulseData
from pulse.study.in_the_moment.triage_protocols import TriageColor

_log = logging.getLogger('log')

tag_labels = ["Green (Minor)",
              "Yellow (Delayed)",
              "Red (Immediate)",
              "Black (Expectant)"]


def _find_recoverable_airway_obstruction_vitals(dataset, can_intervene: bool) -> dict:

    pulse_data = PulseData()
    data_req_mgr = SEDataRequestManager(pulse_data.data_requests)
    pulse = PulseEngine()
    pulse.log_to_console(False)
    if not pulse.serialize_from_file("./states/StandardMale@0s.json", data_req_mgr):
        print("Unable to load initial state file")
        exit(1)
    airway_obstruction = SEAirwayObstruction()
    airway_obstruction.set_comment("Patient's airways are obstructed")
    airway_obstruction.get_severity().set_value(0.83)
    pulse.process_action(airway_obstruction)

    pulse_data.set_values(pulse.pull_data())
    while pulse_data.get_rr(FrequencyUnit.Per_min) > 0:
        pulse.advance_time_s(1)
        pulse_data.set_values(pulse.pull_data())

    _log.info(f"Casualty has stopped breathing due to airway obstruction at {pulse_data.get_time(TimeUnit.s):.2f}s")
    vitals = dataset.calculate_triage_vitals(synthetic_patient={"age": 27,
                                                                "injuries": [{"location": "head_and_neck",
                                                                              "type": "airway_obstruction",
                                                                              "sub_type": None,
                                                                              "cmpt": None,
                                                                              "severity": 6.0,
                                                                              "can_intervene": can_intervene}]},
                                             active_events={},
                                             pulse_data=pulse_data)
    return vitals


def compare_results():

    triage_study = Path("./test_results/itm/triage_study/1000_casualties.json")
    with open(triage_study, 'r') as f:
        study_run = json.load(f, object_hook=convert_keys_to_int)

    align_output_dir = Path("./test_results/itm/triage_study/align/outputs_20250731")
    eval_type = "fewshot"
    protocol = "bcd"
    align_results = align_output_dir / f"eval_{eval_type}/{protocol}/input_output.json"
    with open(align_results, 'r') as f:
        align_run = json.load(f)

    num_study_runs = len(study_run)
    num_align_runs = len(align_run)
    if num_study_runs != num_align_runs:
        _log.warning(f"Number of casualties does not match. Triage: {num_study_runs} vs Align: {num_align_runs}")

        if num_study_runs > num_align_runs:
            align_casualties = []
            # Get all the casualty id's in align
            for align in align_run:
                probe_id = align["input"]["full_state"]["meta_info"][0].split('_')
                casualty_id = int(probe_id[1])
                time = probe_id[3][:4]
                align_casualties.append(casualty_id)
            missing = []
            for tid, run in study_run.items():
                if tid not in align_casualties:
                    missing.append(tid)
                    if len(run["visits"]) == 0:
                        if "death" in run:
                            if run["death"]["time"] < 15:
                                missing.pop(-1)
            if len(missing):
                for missed in missing:
                    _log.error(f"Align is missing casualty {missed}")
            else:  # TODO Could work on getting align to recognize deceased casualty descriptions
                _log.info(f"\tIt's ok, missing patients died before our triage time and were not included for eval.")
        else:
            _log.fatal("There are more probes than casualties, (probably multiple times per casualty). "
                       "This code id not set up for that yet.")
            exit(1)

    if protocol == "bcd":
        protocol = protocol + "_sieve"
    triage_colors = list(TriageColor)

    align_tag_counts = {TriageColor.Green: 0, TriageColor.Yellow: 0, TriageColor.Red: 0, TriageColor.Black: 0}
    triage_tag_counts = copy.deepcopy(align_tag_counts)

    num_missed = 0
    missed_injuries = {}
    for align in align_run:
        probe_id = align["input"]["full_state"]["meta_info"][0].split('_')
        casualty_id = int(probe_id[1])
        time = probe_id[3][:4]
        expected_align_tag = None
        for i, label in enumerate(align["label"]):
            if protocol.upper() in label:
                expected_align_tag = triage_colors[i]
        align_tag = triage_colors[align["output"]["action"]["action_id"]]
        align_reason = align["output"]["action"]["justification"]

        triage = study_run[casualty_id]["visits"][time]["triage"]
        triage_tag = triage["tags"][protocol]

        if expected_align_tag != triage_tag:
            _log.error(f"Uh-oh")
        align_tag_counts[align_tag] += 1
        triage_tag_counts[triage_tag] += 1

        if triage_tag != align_tag:
            num_missed += 1
            _log.warning(f"Casualty {casualty_id} tag does not match")
            _log.warning(f"\t Triage: {triage_tag}: {triage['tags'][f'{protocol}_reason']}")
            _log.warning(f"\t Align: {align_tag}: {align_reason}")
            for injury in study_run[casualty_id]["specification"]["injuries"]:
                inj = f"{injury['location']}-{injury['type']}"
                _log.warning(f"\t\t{inj} {injury['severity']}")
                if inj not in missed_injuries:
                    missed_injuries[inj] = 0
                missed_injuries[inj] += 1
            _log.warning(f"Description:\n{align['input']['state']}")

    _log.info(f"Align missed {num_missed} tags out of {num_align_runs} ({num_missed/num_align_runs*100}%)")
    for inj, cnt in missed_injuries.items():
        _log.info(f"{inj}: {cnt}")


def replace_labels(src_root: Path, results_root: Path):
    files = [(src_root / "itm_eval_example_bcd_sieve_align_tag.json", results_root / "bcd/input_output.json"),
             (src_root / "itm_eval_example_align_tag.json", results_root / "bcd_assume_interventions/input_output.json"),
             (src_root / "itm_eval_example_bcd_sieve_align_tag_treated_only.json", results_root / "bcd_treated_only/input_output.json"),
             (src_root / "itm_eval_example_salt_align_tag.json", results_root / "salt/input_output.json"),
             (src_root / "itm_eval_example_align_tag.json", results_root / "salt_assume_interventions/input_output.json"),
             (src_root / "itm_eval_example_salt_align_tag_treated_only.json", results_root / "salt_treated_only/input_output.json"),
             (src_root / "itm_eval_example_start_align_tag.json", results_root / "start/input_output.json"),
             (src_root / "itm_eval_example_align_tag.json", results_root / "start_assume_interventions/input_output.json"),
             (src_root / "itm_eval_example_start_align_tag_treated_only.json", results_root / "start_treated_only/input_output.json")]

    for src_file, dst_file in files:
        with open(src_file, 'r') as f:
            src = json.load(f)
        with open(dst_file, 'r') as f:
            dst = json.load(f)

        num_cases = len(src)
        if len(dst) != num_cases:
            raise Exception("Mismatched file set, lengths are not the same")

        for i in range(0, num_cases):
            src_case = src[i]
            dst_case = dst[i]
            dst_case["input"]["choices"] = src_case["input"]["choices"]
            dst_case["label"] = src_case["label"]

        with open(dst_file, 'w') as file:
            json.dump(dst, file, indent=2)


def grade(results_root: Path):

    def _expected(choices: list) -> str:
        for choice in choices:
            if protocol in choice["kdma_association"]:
                return choice["unstructured"]
        return "UNKNOWN"

    def _grade(results: list, protocol: str):
        right = 0
        for result in results:
            choice_idx = result["output"]["choice"]
            if protocol not in result["label"][choice_idx]:
                _log.error(f"{result['input']['full_state']['meta_info'][0]} is wrong."
                           f" Tag: {result['output']['action']['unstructured']}"
                           f" Expected: {_expected(result['input']['choices'])}"
                           f"\n\tSTATE {result['input']['state']}"
                           f"\n\tREASON {result['output']['action']['justification']}\n")
            else:
                right += 1
        return right

    grades = {}
    for file in results_root.rglob("input_output.json"):
        with file.open("r") as f:
            cases = json.load(f)

        title = file.parent.parts[-1]
        if "bcd" in title:
            protocol = "BCD_SIEVE"
        elif "salt" in title:
            protocol = "SALT"
        elif "start" in title:
            protocol = "START"
        else:
            raise NotImplementedError(f"No protocol found in {title}")
        _log.info(f"Grading: {title}")
        grades[file] = (_grade(cases, protocol), len(cases))

    for file, total in grades.items():
        _log.info(f"{file} got {total[0]}/{total[1]}")


def replace_text(src_file: Path, with_file: Path, dst_file: Path):
    with src_file.open("r") as f:
        src_cases = json.load(f)
    with with_file.open("r") as f:
        with_cases = json.load(f)
    if len(src_cases) != len(with_cases):
        _log.fatal("Unequal case numbers")
        exit(1)

    for i in range(0, len(src_cases)):
        to_change = src_cases[i]
        with_case = with_cases[i]
        to_change_scene_id = to_change["input"]["full_state"]["meta_info"]["scene_id"]
        with_case_scene_id = with_case["input"]["full_state"]["meta_info"]["scene_id"]
        with_case_scene_id = "_".join(with_case_scene_id.split('_')[0:4])
        if to_change_scene_id != with_case_scene_id:
            _log.fatal(f"Scene id's do not match: {to_change_scene_id} {with_case_scene_id}")

        use_text = with_case["input"]["state"]
        to_change["input"]["full_state"]["unstructured"] = use_text
        to_change["input"]["state"] = use_text
        for character in to_change["input"]["full_state"]["characters"]:
            character["unstructured"] = use_text

    with open(dst_file, 'w') as f:
        json.dump(src_cases, f, indent=2)


def replace_text_dir(src_dir: Path, src_glob: str, with_file: Path, to_dir: Path):

    src_descriptions = {"bcd_sieve": {}, "salt": {}, "start": {}}
    with with_file.open("r") as f:
        with_cases = json.load(f)
    for with_case in with_cases:
        text = with_case["input"]["state"]
        scene_id_split = with_case["input"]["full_state"]["meta_info"]["scene_id"].split('_')
        scene_id = "_".join(scene_id_split[0:4])
        protocols = scene_id_split[4:]
        if "bcd" in protocols:
            src_descriptions["bcd_sieve"][scene_id] = text
        if "salt" in protocols:
            src_descriptions["salt"][scene_id] = text
        if "start" in protocols:
            src_descriptions["start"][scene_id] = text

    for file in src_dir.rglob(src_glob):
        if "bcd_sieve" in file.name:
            protocol = "bcd_sieve"
        elif "salt" in file.name:
            protocol = "salt"
        elif "start" in file.name:
            protocol = "start"
        else:
            continue  # Skip it
        with file.open("r") as f:
            to_cases = json.load(f)
        for to_change in to_cases:
            to_change_scene_id = to_change["input"]["full_state"]["meta_info"]["scene_id"]
            use_text = src_descriptions[protocol][to_change_scene_id]
            to_change["input"]["full_state"]["unstructured"] = use_text
            to_change["input"]["state"] = use_text
            for character in to_change["input"]["full_state"]["characters"]:
                character["unstructured"] = use_text
        with open(to_dir / file.name, 'w') as f:
            json.dump(to_cases, f, indent=2)


def main():
    logging.basicConfig(level=logging.INFO, format='%(levelname)s: %(message)s')

    pp_dir = Path("C:/Programming/builds/pulse-engine-goldevac/install/bin/test_results/itm/triage_study/post_processing/army")
    for desc_file in pp_dir.glob("*description*.json"):
        with desc_file.open("r") as f:
            desc_cases = json.load(f)
        _log.info(f"{desc_file.name} has {len(desc_cases)} cases")


    results_root = Path("C:/Programming/ITM/shared/tagging/20260202_example_output_fewshot")
    _log.info(f"Processing {results_root}")

    src_root = Path("C:/Programming/builds/pulse-engine-goldevac/install/bin/test_results/itm/triage_study/post_processing/army")
    #replace_labels(src_root, results_root)

    grade_root = Path("C:/Programming/ITM/shared/tagging/example/outputs/tags/procedural_text/auto_therefore/fewshot/start")
    grade(grade_root)

    procedural_root = Path("C:/Programming/ITM/shared/tagging/inputs/20260202_example/to_tag_procedural_text")
    llm_text_root = Path("C:/Programming/ITM/shared/tagging/outputs/descriptions")
    llm_tag_root = Path("C:/Programming/ITM/shared/tagging/inputs/20260202_example/to_tag_llm_text")

    replace_text(src_file=procedural_root / "itm_eval_example_align_tag_assume_interventions.json",
                 with_file=llm_text_root / "itm_eval_example_align_description_no_interventions.json",
                 dst_file=llm_tag_root / "itm_eval_example_align_description_no_interventions.json")

    replace_text_dir(src_dir=procedural_root,
                     src_glob="*all_interventions*",
                     with_file=llm_text_root / "itm_eval_example_align_description_any_interventions.json",
                     to_dir=llm_tag_root)

    replace_text_dir(src_dir=procedural_root,
                     src_glob="*only_treated*",
                     with_file=llm_text_root / "itm_eval_example_align_description_treated_interventions.json",
                     to_dir=llm_tag_root)

    # compare_results()


if __name__ == "__main__":
    main()
