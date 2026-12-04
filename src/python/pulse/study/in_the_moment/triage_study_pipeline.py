# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import argparse
import copy
import json
import logging
import shutil

from datetime import datetime
from enum import Enum
from pathlib import Path
from timeit import default_timer as timer
from typing import List, NamedTuple, Dict

from pulse.study.in_the_moment.army_dataset import ArmyDataset

from pulse.cdm.engine import SEAdvanceTime, SESerializeState, SEEventChange, eEvent
from pulse.cdm.enums import eSwitch, eSerializationFormat
from pulse.cdm.patient import eSex, SEPatient
from pulse.cdm.physiology import eHeartRhythm
from pulse.cdm.scenario import SEScenario, SEScenarioExecStatus, eScenarioExecutionState
from pulse.cdm.scalars import FrequencyUnit, LengthUnit, TimeUnit
from pulse.cdm.io.scenario import serialize_scenario_to_file, \
    serialize_scenario_exec_status_list_to_file, \
    serialize_scenario_exec_status_list_from_file, \
    serialize_scenario_exec_status_to_string, serialize_scenario_from_file
from pulse.engine.PulseEngine import PulseEngine
from pulse.engine.PulseEngineResults import PulseEngineReprocessor, PulseResultsProcessor, PulseLogAction
from pulse.engine.PulseScenarioExec import PulseScenarioExec
from pulse.study.in_the_moment.casualty_generation import InjurySeverityOpts
from pulse.study.in_the_moment.triage_dataset import PulseData, convert_keys_to_int
from pulse.study.in_the_moment.triage_protocols import AVPU, StartProtocol, SaltProtocol, BCDSieveProtocol, \
    TriageProtocol
from pulse.study.in_the_moment.triage_scores import calculate_triss_score, calculate_news_score

_log = logging.getLogger("pulse")

_regen_scenarios = False # Assumes we have an exec status file already, and we only want to regenerate scenarios
# This is intended to be used with reset_cases, could be expanded to support more functionality


class Dataset(str, Enum):
    Army = "army"
    Navy = "navy"


def _exec_status_to_dict(status: SEScenarioExecStatus):
    return json.loads(serialize_scenario_exec_status_to_string(status, eSerializationFormat.JSON))


class DeathCheckModule(PulseResultsProcessor):
    __slots__ = ["_cause_of_death", "_time_of_death_s",
                 "_no_rr", "_start_no_rr",
                 "_brain_O2_deficit", "_start_brain_O2_deficit_s",
                 "_myocardium_O2_deficit", "_start_myocardium_O2_deficit_s",
                 "_spO2_deficit", "_start_spO2_deficit_s",
                 "_at_max_hr", "_max_hr_bpm", "_start_max_hr_s",
                 "include_O2_deficits"
                 ]

    def __init__(self, max_hr_bpm):
        super().__init__()
        self._time_of_death_s = None
        self._cause_of_death = ""
        self._no_rr = False
        self._start_no_rr = 0.
        self._brain_O2_deficit = False
        self._start_brain_O2_deficit_s = 0.
        self._myocardium_O2_deficit = False
        self._start_myocardium_O2_deficit_s = 0.
        self._spO2_deficit = False
        self._start_spO2_deficit_s = 0.

        self._spO2_deficit = False
        self._start_spO2_deficit_s = 0.
        self._max_hr_bpm = max_hr_bpm
        self._at_max_hr = False
        self._start_max_hr_s = 0.
        self.include_O2_deficits = True

    @property
    def cause_of_death(self): return self._cause_of_death

    @property
    def time_of_death_s(self): return self._time_of_death_s

    def process_time_step(self,
                          data_slice: list,
                          header_idx: Dict[str, int],
                          event_changes: List[SEEventChange],
                          action_changes: List[PulseLogAction]) -> None:
        # Time is always index 0 of the data_slice
        curr_time_s = data_slice[0]

        # Generally, you should process event/action changes every time step
        for event_change in event_changes:
            if event_change.event == eEvent.IrreversibleState and event_change.active:
                self._time_of_death_s = curr_time_s
                self._cause_of_death = f"Death from irreversible state."
                raise StopIteration(self._cause_of_death)

            if event_change.event == eEvent.CardiovascularCollapse and event_change.active:
                self._time_of_death_s = curr_time_s
                self._cause_of_death = f"Death from cardiovascular collapse."
                raise StopIteration(self._cause_of_death)

            # Enable detailed death check or not
            if self.include_O2_deficits:
                if event_change.event == eEvent.BrainOxygenDeficit:
                    if event_change.active:
                        if not self._brain_O2_deficit:
                            self._brain_O2_deficit = True
                            self._start_brain_O2_deficit_s = curr_time_s
                    else:
                        self._brain_O2_deficit = False
                        self._start_brain_O2_deficit_s = 0

                if event_change.event == eEvent.MyocardiumOxygenDeficit:
                    if event_change.active:
                        if not self._myocardium_O2_deficit:
                            self._myocardium_O2_deficit = True
                            self._start_myocardium_O2_deficit_s = curr_time_s
                    else:
                        self._myocardium_O2_deficit = False
                        self._start_myocardium_O2_deficit_s = 0

        if self._brain_O2_deficit and (curr_time_s - self._start_brain_O2_deficit_s) > 180:
            self._time_of_death_s = curr_time_s
            self._cause_of_death = f"Death from a brain O2 deficit lasting 180s."
            raise StopIteration(self._cause_of_death)

        if self._myocardium_O2_deficit and (curr_time_s - self._start_myocardium_O2_deficit_s) > 180:
            self._time_of_death_s = curr_time_s
            self._cause_of_death = f"Death from a myocardium O2 deficit lasting 180s."
            raise StopIteration(self._cause_of_death)

        rr = data_slice[11]
        sp_o2 = data_slice[13]
        if rr < 1 and sp_o2 <= 0.55:
            if not self._no_rr:
                self._no_rr = True
                self._start_no_rr = curr_time_s
            elif (curr_time_s - self._start_no_rr) > 180:
                self._time_of_death_s = curr_time_s
                self._cause_of_death = f"Death from no respirations for 3 min."
                raise StopIteration(self._cause_of_death)
        else:
            self._no_rr = False
            self._start_no_rr = 0.

        """
        hr_bpm = data_slice[1]
        if hr_bpm >= (self._max_hr_bpm-0.1):
            if not self._at_max_hr:
                self._at_max_hr = True
                self._start_max_hr_s = curr_time_s
            if (curr_time_s - self._start_max_hr_s) > 180:
                self._time_of_death_s = curr_time_s
                self._cause_of_death = f"Death from reaching max hr of {self._max_hr_bpm}."
                raise StopIteration(self._cause_of_death)
        else:
            self._at_max_hr = False
            self._start_max_hr_s = 0
        ""
        
        if sp_o2 < 0.85:
            if not self._spO2_deficit:
                self._spO2_deficit = True
                self._start_spO2_deficit_s = curr_time_s
            elif (curr_time_s - self._start_spO2_deficit_s) > 140:
                self._time_of_death_s = curr_time_s
                self._cause_of_death = f"Death from SpO2 < 85 for 140s."
                raise StopIteration(self._cause_of_death)
        else:
            self._spO2_deficit = False
        """

    @staticmethod
    def vitals(vitals: dict | None) -> dict:
        if not vitals:
            dead_vitals = {}
        else:
            dead_vitals = copy.deepcopy(vitals)

        dead_vitals["avpu"] = AVPU.Unresponsive
        dead_vitals["ambulatory"] = False
        dead_vitals["brain_o2_pp_mmHg"] = 0.0
        dead_vitals["breathing"] = False
        dead_vitals["breathing_distressed"] = None
        dead_vitals["central_pulse"] = False
        dead_vitals["healthy_capillary_refill_time"] = False
        dead_vitals["heart_rate_bpm"] = 0.0
        dead_vitals["heart_rhythm"] = eHeartRhythm.Asystole.name
        dead_vitals["peripheral_pulse"] = False
        dead_vitals["respiratory_rate_bpm"] = 0.0
        dead_vitals["spO2"] = 0.0
        dead_vitals["systolic_pressure_mmHg"] = 0
        dead_vitals["diastolic_pressure_mmHg"] = 0

        return dead_vitals


class TriageStudy:
    __slots__ = ["_output_dir", "_triage_study", "_dataset", "_protocols", "_pulse_data", "_tgt_id",
                 "_injury_scenarios_dir", "_injury_states_dir", "_injury_outputs_dir", "_injury_exec_status_filename",
                 "_intervention_scenarios_dir", "_intervention_outputs_dir", "_intervention_exec_status_filename",
                 "_total_interventions", "_num_pulse_casualties",
                 "injury_opts", "keep_triage"
                 ]

    def __init__(self, dataset: Dataset, protocols: list, output_dir: Path):
        self._triage_study = {}
        self._output_dir = output_dir
        self._pulse_data = PulseData()
        self._protocols = protocols
        self._tgt_id = None
        self._total_interventions = 0
        if dataset == Dataset.Army:
            self._dataset = ArmyDataset()
        else:
            raise NotImplementedError()

        self._injury_scenarios_dir = None
        self._injury_states_dir = None
        self._injury_outputs_dir = None
        self._injury_exec_status_filename = None
        self._intervention_scenarios_dir = None
        self._intervention_outputs_dir = None
        self._intervention_exec_status_filename = None
        self.injury_opts = InjurySeverityOpts()
        self.keep_triage = False
        self._num_pulse_casualties = 0

    def _set_artifact_folder_name(self, folder: str):
        # Directories and files associated with simulating injuries using Pulse
        self._injury_scenarios_dir = self._output_dir / f"{folder}/injuries/scenarios"
        self._injury_states_dir = self._output_dir / f"{folder}/injuries/states"
        self._injury_outputs_dir = self._output_dir / f"{folder}/injuries/outputs"
        self._injury_scenarios_dir.mkdir(parents=True, exist_ok=True)
        self._injury_states_dir.mkdir(parents=True, exist_ok=True)
        self._injury_outputs_dir.mkdir(parents=True, exist_ok=True)
        # This tracks the status of the execution of these scenarios
        self._injury_exec_status_filename = self._output_dir / f"{folder}/injuries/exec_status.json"
        # Directories and files associated with simulating interventions using Pulse
        self._intervention_scenarios_dir = self._output_dir / f"{folder}/interventions/scenarios"
        self._intervention_outputs_dir = self._output_dir / f"{folder}/interventions/outputs"
        self._intervention_scenarios_dir.mkdir(parents=True, exist_ok=True)
        self._intervention_outputs_dir.mkdir(parents=True, exist_ok=True)
        # This tracks the status of the execution of these scenarios
        self._intervention_exec_status_filename = self._output_dir / f"{folder}/interventions/exec_status.json"

    @property
    def total_interventions(self): return self._total_interventions

    @staticmethod
    def _clear_casualty(casualty: dict):
        keys_to_remove = []
        for key, item in casualty.items():
            if key == "specification":
                continue
            keys_to_remove.append(key)
        for key in keys_to_remove:
            casualty.pop(key)

    def triage(self, num_casualties: int, intervention_visit_times_min: List[float],
               final_injury_state_min: float, intervention_duration_min: float,
               tgt_id: int = None, skip_visited: bool = False, enforce_patient_bounds: bool = True):
        """
        :param num_casualties: Number of casualties to generate.
        :param intervention_visit_times_min: Times to visit a casualty and apply any protocol treatments
            This will result in a new simulation to see how casualty fairs from the intervention.
        :param final_injury_state_min: The to simulate the initial injury to
            Vitals will be recorded at this time
        :param intervention_duration_min: The duration to simulate the intervention of the injury
            Vitals will be recorded at this time
        :param tgt_id: A specific casualty number to triage, no other casualties will be triaged
        :param skip_visited: To triage a casualty if it already has triage information or not
        :param enforce_patient_bounds: Enforce methodology testing patient parameters limits (i.e. Don't run Obese)
        """
        start_time = timer()
        if num_casualties == 0:
            file = self._output_dir / f"example_casualties.json"
        else:
            file = self._output_dir / f"{num_casualties}_casualties.json"
        if file.exists():
            _log.info(f"Loading an existing file ({file}) for this number of casualties.")
            try:
                with open(file, 'r') as f:
                    self._triage_study = json.load(f, object_hook=convert_keys_to_int)
                if not self.keep_triage:
                    # Only keep patient specifications, everything else will be regenerated
                    for i, casualty in self._triage_study.items():
                        if self._tgt_id:
                            if i != self._tgt_id:
                                continue
                        self._clear_casualty(casualty)
                self._num_pulse_casualties = 0
                for i, casualty in self._triage_study.items():
                    spec = casualty["specification"]
                    if spec["pulse"]:
                        self._num_pulse_casualties += 1
            except Exception as e:
                _log.error(f"Unable to load file {file}: {e}")
        else:
            self._triage_study = self._dataset.generate_dataset(num_casualties, injury_opts=self.injury_opts)

            # Check Pulse can simulate patients
            p = SEPatient()
            pulse = PulseEngine()
            pulse.log_to_console(False)
            self._num_pulse_casualties = 0
            for i, casualty in self._triage_study.items():
                spec = casualty["specification"]
                if "state" in spec:
                    spec["pulse"] = True
                    self._num_pulse_casualties += 1
                    continue

                p.clear()
                if spec["sex"] == "female":
                    p.set_sex(eSex.Female)
                p.get_age().set_value(spec["age_yr"], TimeUnit.yr)
                p.get_height().set_value(spec["height_cm"], LengthUnit.cm)
                p.get_body_mass_index().set_value(spec["bmi"])
                # HR range is too wide, not using it for now
                # p.get_heart_rate_baseline().set_value(spec["heart_rate_bpm"], FrequencyUnit.Per_min)
                if enforce_patient_bounds and not pulse.is_valid_patient(p):
                    spec["pulse"] = False
                    _log.warning(f"Pulse cannot simulate casualty {i}\n{spec}")
                else:
                    spec["pulse"] = True
                    self._num_pulse_casualties += 1

            with open(file, 'w') as f:
                json.dump(self._triage_study, f, indent=2)
        _log.info(f"Study has {self._num_pulse_casualties}/{len(self._triage_study)} Pulse compatible casualties")
        self._triage(out_file=file,
                     intervention_visit_times_min=intervention_visit_times_min,
                     final_injury_state_min=final_injury_state_min,
                     intervention_duration_min=intervention_duration_min,
                     tgt_id=tgt_id, skip_visited=skip_visited, enforce_patient_bounds=enforce_patient_bounds)
        elapsed_time = timer() - start_time
        _log.info(f"Execution took {elapsed_time/60:.1f} min")

    def _triage(self, out_file: Path,
                intervention_visit_times_min: List[float],
                final_injury_state_min: float,
                intervention_duration_min: float,
                tgt_id: int | None = None, skip_visited: bool = False, enforce_patient_bounds: bool = True):
        """
        :param out_file: File to write all casualty information to.
        :param intervention_visit_times_min: Times to visit a casualty and apply any protocol treatments
            This will result in a new simulation to see how casualty fairs from the intervention.
        :param final_injury_state_min: The time to simulate the initial injury to
            Vitals will be recorded at this time
        :param intervention_duration_min: The duration to simulate the intervention
            Vitals will be recorded at this time
        :param tgt_id: A specific casualty number to triage, no other casualties will be triaged
        :param skip_visited: To triage a casualty if it already has triage information or not
        """
        self._tgt_id = tgt_id

        # Add a subdir to the output dir for this population size
        self._set_artifact_folder_name(out_file.stem)

        # Simulate the injuries and create states
        start_time_s = timer()
        self._generate_initial_injury_states(intervention_visit_times_min=intervention_visit_times_min,
                                             final_injury_state_min=final_injury_state_min,
                                             enforce_patient_bounds=enforce_patient_bounds)
        elapsed_time_s = timer() - start_time_s
        _log.info(f"It took {elapsed_time_s / 60:.1f} min to simulate injuries")

        # Triage all the injury states
        start_time_s = timer()
        self._triage_injured_states(intervention_visit_times_min=intervention_visit_times_min,
                                    final_injury_state_min=final_injury_state_min)
        elapsed_time_s = timer() - start_time_s
        _log.info(f"It took {elapsed_time_s / 60:.1f} min to triage injuries")

        # Save out the study file to preserve our triage data
        with open(out_file, 'w') as f:
            json.dump(self._triage_study, f, indent=2)

        if final_injury_state_min > 0:
            # Simulate intervened casualties
            start_time_s = timer()
            self._simulate_interventions(duration_min=intervention_duration_min)
            elapsed_time_s = timer() - start_time_s
            _log.info(f"It took {elapsed_time_s / 60:.1f} min to simulate interventions")

            # Assess final casualty state after each visit
            start_time_s = timer()
            self._assess_interventions()
            elapsed_time_s = timer() - start_time_s
            _log.info(f"It took {elapsed_time_s / 60:.1f} min to assess interventions")

            # Write out all the data we collected
            with open(out_file, 'w') as f:
                json.dump(self._triage_study, f, indent=2)

    def _generate_initial_injury_states(self,
                                        intervention_visit_times_min: List[float],
                                        final_injury_state_min: float,
                                        enforce_patient_bounds: bool = True):
        """
        :param intervention_visit_times_min: Times to visit a casualty and apply any protocol treatments
            This will result in a new simulation to see how casualty fairs from the intervention.
        :param final_injury_state_min: Duration to simulate the initial injury
            Final vitals will be recorded at this time
        """
        # Let's make sure the final time is greater than visit times
        if 0 < final_injury_state_min < max(intervention_visit_times_min):
            raise ValueError(f"Conflicting data provided to _generate_initial_injury_states. \n"
                             f"final_injury_state_min ({final_injury_state_min}) is less than the maximum time "
                             f"provided in intervention_visit_times_min ({intervention_visit_times_min})")

        executor = PulseScenarioExec()
        injury_scenarios: List[SEScenarioExecStatus] = []

        # Let's create a set of scenarios that create initial casualty states
        # Scenarios will not be rerun if they are marked as complete in this json file
        # You will need to delete the exec_status.json file if you want to rerun scenarios already run
        # You could also edit exec_status to rerun particular scenarios
        if not self._injury_exec_status_filename.exists() or _regen_scenarios:
            _log.info("Creating Pulse scenarios\n")
            for i, data in self._triage_study.items():
                spec = data["specification"]
                if not spec["pulse"]:
                    continue

                s = SEScenario()
                s.set_name(f"Casualty_{i}")
                s.set_description("")
                if "state" in spec:
                    s.set_engine_state(spec["state"])
                    _log.info(f"Creating casualty {i}: {spec['state']}")
                else:
                    p = s.get_patient_configuration().get_patient()
                    p.set_sex(eSex.Male if spec["sex"] == "male" else eSex.Female)
                    p.set_name(f"Casualty_{i}")
                    p.get_age().set_value(spec["age_yr"], TimeUnit.yr)
                    p.get_height().set_value(spec["height_cm"], LengthUnit.cm)
                    p.get_body_mass_index().set_value(spec["bmi"])
                    # HR demographic range causing invalid patients
                    # p.get_heart_rate_baseline().set_value(sp["heart_rate_bpm"], FrequencyUnit.Per_min)
                    if not enforce_patient_bounds:
                        s.get_patient_configuration().disable_bounds(True)
                    _log.info(f"Creating casualty {i}: "
                              f"{spec['sex']}-"
                              f"{spec['age_yr']}yr-"
                              f"{spec['height_cm']}cm-"
                              f"{spec['bmi']}bmi-"
                              f"{spec['heart_rate_bpm']}bpm")

                s.get_data_request_manager().set_samples_per_second(1.0)
                s.get_data_request_manager().set_data_requests(self._pulse_data.data_requests)
                s.get_data_request_manager().set_results_filename(f"{self._injury_outputs_dir}/"
                                                                  f"casualty_{i}/initial_injury.csv")

                injury_duration_min = 0.0
                # Add injuries
                _log.info(f"Translating injuries to Pulse: {spec['injuries']}")
                for action in self._dataset.injury_actions(spec["injuries"]):
                    s.get_actions().append(action)
                    _log.info(f"\t{action}")

                # Advance the simulation
                times_of_interest_min = set()
                for time_min in intervention_visit_times_min:
                    times_of_interest_min.add(time_min)
                if final_injury_state_min > 0:
                    times_of_interest_min.add(final_injury_state_min)
                times_of_interest_min = sorted(times_of_interest_min)
                # Now turn these into durations
                last_time_min = 0.0
                advance_times_min = []
                for idx, time_min in enumerate(times_of_interest_min):
                    if idx == 0:
                        advance_times_min.append(time_min)
                    else:
                        advance_times_min.append(time_min - last_time_min)
                    last_time_min = time_min

                sim_time_min = 0
                for time_min in advance_times_min:
                    adv = SEAdvanceTime()
                    adv.get_time().set_value(time_min, TimeUnit.min)
                    s.get_actions().append(adv)
                    injury_duration_min += adv.get_time().get_value(TimeUnit.min)

                    sim_time_min += time_min
                    state = SESerializeState()
                    state.set_comment(f"Save injury state: {injury_duration_min} min")
                    state.set_filename(str(self._injury_states_dir/f"casualty_{i}/injury@{sim_time_min}min.json"))
                    s.get_actions().append(state)

                # Write the scenario to disk
                sce_path = Path(f"{self._injury_scenarios_dir}/casualty_{i}")
                sce_path.mkdir(parents=True, exist_ok=True)
                f = f"{sce_path}/initial_injury.json"
                serialize_scenario_to_file(s, f)
                # Add this scenario to our exec status
                e = SEScenarioExecStatus()
                e.set_scenario_filename(f)
                injury_scenarios.append(e)
                _log.info("")

            # Write out the exec status so we can run it
            if not _regen_scenarios:
                serialize_scenario_exec_status_list_to_file(injury_scenarios,
                                                            str(self._injury_exec_status_filename))
        # Now run those scenarios (this will be quick if its already been run)
        # executor.set_thread_count(1)
        executor.set_log_to_console(eSwitch.Off)  # Output can get pretty busy...
        executor.set_output_root_directory(str(self._injury_outputs_dir))
        executor.set_scenario_exec_list_filename(str(self._injury_exec_status_filename))
        _log.info("Executing injury scenarios")
        if not executor.execute_scenario():
            # You can view the casualty_states_exec to see what happened
            _log.fatal(f"Problem running {self._injury_exec_status_filename}")
            exit(1)
        # Read in the exec status and return it
        casualty_states_exec_status: List[SEScenarioExecStatus] = []
        serialize_scenario_exec_status_list_from_file(str(self._injury_exec_status_filename),
                                                      casualty_states_exec_status)

        if len(casualty_states_exec_status) != self._num_pulse_casualties:
            _log.fatal(f"Number of scenarios executed ({len(casualty_states_exec_status)}) "
                       f"does not equal the number of triage study casualties ({self._num_pulse_casualties})")
            exit(1)
        for status in casualty_states_exec_status:
            sce = Path(status.get_scenario_filename()).parts[-2]
            i = int(sce[sce.find('_')+1:])
            self._triage_study[i]["injury_exec_status"] = _exec_status_to_dict(status)
            # TODO Check if runs were successful or not

    def _triage_injured_states(self, intervention_visit_times_min: List[float], final_injury_state_min: float):
        _log.info("Triaging injured casualties")
        for i, casualty in self._triage_study.items():
            spec = casualty["specification"]
            if not spec["pulse"]:
                continue

            #if i == 61:
            #    print("here")
            if self._tgt_id:
                if i != self._tgt_id:
                    continue

            if self.keep_triage:
                if ("injury_exec_status" in casualty and
                        "pulse_injuries" in casualty and
                        "visits" in casualty and ("final" in casualty)):
                    # Check to see if there is triage data already for this run
                    continue

            _log.info(f"Triaging casualty {i} - {casualty['specification']['injuries']}")
            injuries = spec["injuries"]
            exec_status = casualty["injury_exec_status"]
            # Pull the results from our exec status
            try:
                r = PulseEngineReprocessor(csv_files=[Path(exec_status["InitializationStatus"]["CSVFilename"])],
                                           log_files=[Path(exec_status["InitializationStatus"]["LogFilename"])])
            except ValueError:
                _log.error(f"Unable to find results for casualty {i}")
                continue

            states = {}
            pulse_injuries = []
            # Get which casualty this is
            casualty_name = Path(exec_status["ScenarioFilename"]).parts[-2]
            with open(exec_status["ScenarioFilename"], 'r') as f:
                sce = json.load(f)

            # Get actions provided to the scenario, they are the Pulse injury actions
            for action in sce["AnyAction"]:
                if "AdvanceTime" in action:
                    continue
                if "SerializeState" in action:
                    # Our scenarios will have serialization actions with a comment containing injury duration
                    comment = action["SerializeState"]["Action"]["Comment"]
                    duration_min = float(comment[comment.find(':')+1:comment.find("min")].strip())
                    states[duration_min] = action["SerializeState"]["Filename"]
                else:
                    pulse_injuries.append(action)
            casualty["pulse_injuries"] = pulse_injuries

            # Check to see when/if the casualty died
            death_triage = None
            death_module = DeathCheckModule(r.patient.get_heart_rate_maximum().get_value(FrequencyUnit.Per_min))
            r.replay([death_module])
            if death_module.cause_of_death:
                _log.info(f"\t{casualty_name} cause of death: "
                          f"{death_module.cause_of_death} at {death_module.time_of_death_s/60}min")
                # Grab some vitals from the time of death
                self._pulse_data.set_values(r.get_values_at_time(r.end_time_s-1))
                active_events = r.get_active_events_in_window(r.start_time_s, r.end_time_s)
                dead_vitals = death_module.vitals(
                    self._dataset.calculate_triage_vitals(spec, active_events, self._pulse_data))
                death_triage = {
                                "state": None,
                                "vitals": dead_vitals,
                                "tags": {p.name: p.tag_dict(dead_vitals, injuries) for p in self._protocols},
                                "triss": 0.0,
                                "news": 0.0,
                                "injury_description": self._dataset.injury_description(injuries,
                                                                                       dead_vitals),
                                "vitals_description": self._dataset.vitals_description(dead_vitals)
                               }
                casualty["death"] = {"cause": death_module.cause_of_death, "time_s": death_module.time_of_death_s}

            def _triage_time(_time_min: float):
                if _time_min not in states:
                    _log.error(f"A state for intervention at time {_time_min}min was not in the scenario")
                    return None
                # We have results for this time, let's triage
                _time_s = _time_min * 60
                _injury_state = states[_time_min]
                if death_module.time_of_death_s and _time_s >= death_module.time_of_death_s:
                    return death_triage
                elif r.end_time_s >= _time_s:
                    if not Path(_injury_state).exists():
                        _log.warning(f"State {_injury_state} not found")
                    self._pulse_data.set_values(r.get_values_at_time(_time_s))
                    # Get active events from the last minute of this triage time
                    _active_events = r.get_active_events_in_window(_time_s - 60, _time_s)
                    _vitals = self._dataset.calculate_triage_vitals(spec, _active_events, self._pulse_data)
                    return {
                            "state": _injury_state,
                            "vitals": _vitals,
                            "tags": {p.name: p.tag_dict(_vitals, injuries) for p in self._protocols},
                            "triss": calculate_triss_score(_vitals, spec["injuries"]),
                            "news": calculate_news_score(_vitals),
                            "injury_description": self._dataset.injury_description(injuries,
                                                                                   _vitals),
                            "vitals_description": self._dataset.vitals_description(_vitals)
                            }
                else:
                    _log.error(f"Results end before time of interest {_time_min}min, but the casualty did not die?")
                    return None

            # Triage the casualty at all the intervention times
            casualty["visits"] = {}
            for time_min in intervention_visit_times_min:
                triage = _triage_time(time_min)
                if triage is None:
                    continue
                casualty["visits"][time_min] = {"triage": triage}
            if final_injury_state_min > 0:
                # Final state
                triage = _triage_time(final_injury_state_min)
                casualty["final"] = {"time_min": final_injury_state_min, "triage": triage}

    def _simulate_interventions(self, duration_min: float):

        executor = PulseScenarioExec()
        intervention_scenarios: List[SEScenarioExecStatus] = []

        # Add an intervention dict to casualties we can treat
        for i, casualty in self._triage_study.items():
            spec = casualty["specification"]
            if not spec["pulse"]:
                continue

            if self._tgt_id:
                if i != self._tgt_id:
                    continue

            final_time_min = 300 # TODO total study time should be a member variable
            if "final" in casualty:
                final_time_min = casualty["final"]["time_min"]
            death_time_min = final_time_min+1
            if "death" in casualty:
                death_time_min = casualty["death"]["time_s"]/60

            for time_min, visit in casualty["visits"].items():
                # Since there is no state generated from the initial injury we can't simulate an intervention
                # Assuming they are done... the casualty will still be dead, so just fill that out now
                for protocol, p_visit in visit["triage"]["tags"].items():
                    for injury in p_visit["interventions"]["injuries"]:
                        if injury["treated"]:
                            if time_min <= final_time_min and time_min < death_time_min:
                                if visit["triage"]["state"] is None:
                                    _log.info(f"No state provided for casualty {i}")
                                    exit(1)
                                p_visit["final"] = {}
                                _log.info(f"Can treate {i} with {protocol} protocol")
                            else:
                                p_visit["death"] = copy.deepcopy(casualty["death"])
                                dead_vitals = DeathCheckModule.vitals(None)
                                tag = None
                                for tp in self._protocols:
                                    if tp.name == protocol:
                                        tag = tp.tag_dict(dead_vitals, spec["injuries"])
                                        break
                                death_triage = {
                                    "state": None,
                                    "vitals": dead_vitals,
                                    "tags": {protocol: tag},
                                    "triss": 0.0,
                                    "news": 0.0,
                                    "injury_description": self._dataset.injury_description(spec["injuries"],
                                                                                           dead_vitals),
                                    "vitals_description": self._dataset.vitals_description(dead_vitals)
                                }
                                p_visit["final"] = {"time_min": time_min,
                                                    "triage": death_triage}
                        break

        # Let's create a set of scenarios that apply protocol interventions to injured casualties
        # Scenarios will not be rerun if they are marked as complete in this json file
        # You will need to delete the exec_status.json file if you want to rerun scenarios already run
        # You could also edit exec_status to rerun particular scenarios
        intervention_scenario_files = set()
        if not self._intervention_exec_status_filename.exists() or _regen_scenarios:
            if _regen_scenarios:
                # We need to possibly create and add new scenarios to be run
                serialize_scenario_exec_status_list_from_file(str(self._intervention_exec_status_filename),
                                                              intervention_scenarios)

                for status in intervention_scenarios:
                    intervention_scenario_files.add(status.get_scenario_filename())

            for i, casualty in self._triage_study.items():
                if self._tgt_id:
                    if i != self._tgt_id:
                        continue
                spec = casualty["specification"]
                if not spec["pulse"]:
                    continue

                for time_min, visit in casualty["visits"].items():
                    for protocol, p_visit in visit["triage"]["tags"].items():
                        # Only simulate the injuries we can perform interventions on
                        if "death" in p_visit or "final" not in p_visit:
                            continue

                        triage = visit["triage"]
                        _log.info(f"Performing {protocol} interventions on casualty {i}")

                        s_fn = (f"{protocol}-intervention" + triage["state"][triage["state"].rfind('@'):])
                        o_fn = s_fn.replace(".json", ".csv")

                        s = SEScenario()
                        s.set_name(f"Casualty {i} - {protocol}")
                        s.set_description(f"{protocol} interventions for casualty {i}")
                        s.set_engine_state(triage["state"])
                        s.get_data_request_manager().set_samples_per_second(1.0)
                        s.get_data_request_manager().set_data_requests(self._pulse_data.data_requests)
                        s.get_data_request_manager().set_results_filename(f"{self._intervention_outputs_dir}"
                                                                          f"/casualty_{i}/{o_fn}")
                        # Add interventions
                        for action in self._dataset.injury_interventions(p_visit["interventions"]["injuries"],
                                                                         casualty["pulse_injuries"]):
                            s.get_actions().append(action)
                            # TODO add action action to our data structure

                        # Simulate the treated casualty for an amount of time
                        adv = SEAdvanceTime()
                        adv.get_time().set_value(duration_min, TimeUnit.min)
                        s.get_actions().append(adv)
                        # Write out the scenario
                        sce_path = Path(f"{self._intervention_scenarios_dir}/casualty_{i}/")
                        sce_path.mkdir(parents=True, exist_ok=True)
                        f = f"{sce_path}/{s_fn}"
                        serialize_scenario_to_file(s, f)
                        # Currently we are only adding new scenarios to our exec list
                        # If we really want to, we can also remove scenarios from our exec list in future work
                        if f not in intervention_scenario_files:
                            # Add this scenario to our exec status if it does not have it
                            e = SEScenarioExecStatus()
                            e.set_scenario_filename(f)
                            intervention_scenarios.append(e)

            # Write out the exec status so we can run it
            serialize_scenario_exec_status_list_to_file(intervention_scenarios,
                                                        str(self._intervention_exec_status_filename))
        # Now run those scenarios (this will be quick if its already been run)
        # executor.set_thread_count(1)
        executor.set_log_to_console(eSwitch.Off)  # Output can get pretty busy...
        executor.set_output_root_directory(str(self._intervention_outputs_dir))
        executor.set_scenario_exec_list_filename(str(self._intervention_exec_status_filename))
        _log.info(f"Executing {len(intervention_scenarios)} intervention scenarios")
        if not executor.execute_scenario():
            # You can view the casualty_states_exec to see what happened
            _log.fatal(f"Problem running {self._intervention_exec_status_filename}")
            exit(1)
        # Read in the exec status and return it
        intervention_exec_status: List[SEScenarioExecStatus] = []
        serialize_scenario_exec_status_list_from_file(str(self._intervention_exec_status_filename),
                                                      intervention_exec_status)

        v = 0
        for i, casualty in self._triage_study.items():
            if self._tgt_id:
                if i != self._tgt_id:
                    v += 1
                    continue
            spec = casualty["specification"]
            if not spec["pulse"]:
                continue

            pnt = f"casualty_{i}"
            for time_min, visit in casualty["visits"].items():
                for protocol, p_visit in visit["triage"]["tags"].items():
                    # Only simulate the injuries we can perform interventions on
                    if "death" in p_visit or "final" not in p_visit:
                        continue

                    fn = f"{protocol}-intervention@{time_min}min.csv"
                    for status in intervention_exec_status:
                        csv = Path(status.get_csv_filename())
                        if pnt == csv.parts[-2] and fn == csv.name:
                            # TODO Check if runs were successful or not
                            p_visit["intervention_exec_status"] = _exec_status_to_dict(status)
                            v += 1
                            break
        if v != len(intervention_exec_status):
            _log.fatal(f"Could not find all intervention results, expected {len(intervention_exec_status)}, found {v}")
            exit(1)
        _log.info(f"Finished executing {v} intervention scenarios")
        self._total_interventions = v

    def _assess_interventions(self):
        p = 0
        for i, casualty in self._triage_study.items():
            spec = casualty["specification"]
            if not spec["pulse"]:
                continue

            if self._tgt_id:
                if i != self._tgt_id:
                    continue

            for time_min, visit in casualty["visits"].items():
                for protocol, p_visit in visit["triage"]["tags"].items():
                    # Casualties that died in the initial injury simulation that had intervenable injuries are already visited
                    if "death" in p_visit or "final" not in p_visit:
                        continue

                    # How they worked
                    p += 1
                    _log.info(f"[{p}/{self._total_interventions}]"
                              f"Assessing casualty {i} treated with {protocol} at time {time_min}")
                    _log.info(f"\t{casualty['specification']['injuries']}")

                    exec_status = p_visit["intervention_exec_status"]

                    # Pull the results from our exec status
                    r = PulseEngineReprocessor(csv_files=[Path(exec_status["InitializationStatus"]["CSVFilename"])],
                                               log_files=[Path(exec_status["InitializationStatus"]["LogFilename"])])

                    # Check to see when/if the casualty died
                    death_module = DeathCheckModule(r.patient.get_heart_rate_maximum().get_value(FrequencyUnit.Per_min))
                    r.replay([death_module])
                    if death_module.cause_of_death:
                        _log.info(f"Casualty {i} died, even with {protocol} intervention applied.")
                        _log.info(f"Cause of death: {death_module.cause_of_death} at {death_module.time_of_death_s/60} min")
                        # Grab some vitals from the time of death
                        self._pulse_data.set_values(r.get_values_at_time(r.end_time_s - 1))
                        active_events = r.get_active_events_in_window(r.start_time_s, r.end_time_s)
                        dead_vitals = death_module.vitals(
                            self._dataset.calculate_triage_vitals(spec, active_events, self._pulse_data))
                        tag = None
                        for tp in self._protocols:
                            if tp.name == protocol:
                                tag = tp.tag_dict(dead_vitals, spec["injuries"])
                                break
                        death_triage = {
                            "state": None,
                            "vitals": dead_vitals,
                            "tags": {protocol: tag},
                            "triss": 0.0,
                            "news": 0.0,
                            "injury_description": self._dataset.injury_description(spec["injuries"],
                                                                                   dead_vitals),
                            "vitals_description": self._dataset.vitals_description(dead_vitals)
                        }
                        p_visit["final"] = {"time_min": death_module.time_of_death_s/60,
                                            "triage": death_triage}
                        p_visit["death"] = {"cause": death_module.cause_of_death,
                                            "time_s": death_module.time_of_death_s}
                    else:
                        self._pulse_data.set_values(r.get_values_at_time(r.end_time_s))
                        # Get active events from the last minute of this simulation
                        active_events = r.get_active_events_in_window(r.end_time_s - 60, r.end_time_s)
                        vitals = self._dataset.calculate_triage_vitals(spec, active_events, self._pulse_data)
                        # TODO Ensure r.end_time_s/60 == time_min + duration_min
                        tag = None
                        for tp in self._protocols:
                            if tp.name == protocol:
                                tag = tp.tag_dict(vitals, spec["injuries"])
                                break
                        p_visit["final"] = {
                            "time_min": r.end_time_s/60,
                            "triage": {
                                "vitals": vitals,
                                "tags": {protocol: tag},
                                "triss": calculate_triss_score(vitals, spec["injuries"]),
                                "news": calculate_news_score(vitals),
                                "injury_description": self._dataset.injury_description(spec["injuries"],
                                                                                       vitals),
                                "vitals_description": self._dataset.vitals_description(vitals)
                            }
                        }


def main():
    logging.basicConfig(level=logging.INFO, format='%(asctime)s -  %(message)s', datefmt='%Y-%m-%d %H:%M:%S')
    parser = argparse.ArgumentParser(description="Execute ITM triage study")
    parser.add_argument(
        "-o", "--output_dir",
        type=Path,
        default="./test_results/itm/triage_study",
        help="Location to put all files related to this study"
    )
    # Example dataset related arguments
    dataset_group = parser.add_mutually_exclusive_group()
    dataset_group.add_argument(
        "-ex", "--example",
        action='store_true',
        help="Generate the example study file\n"
             "The population file will be written here: <output_dir>/populations/example_casualties.json\n"
             "The study file will be written here: <output_dir>/triage_study_example.json"
    )
    dataset_group.add_argument(
        "-num", "--num_casualties",
        type=int,
        default=None,
        help="Specify the number of casualties\n"
             "A new casualty file will be created using the convention, <output_dir>/casualties/<size>_casualties.\n"
             "If a file of this name already exists, it will be loaded and used.\n"
             "Delete or rename the casualty file if you would like to generate a new file"
    )
    parser.add_argument(
        "-s", "--skip_visited",
        type=bool,
        default=False,
        help="If True, casualties with triage data will be skipped.\n"
             "If False, all casualties will be triaged. Useful during development\n"
             "Useful for large populations, and this program stops in the middle of generating this triage file."
    )
    parser.add_argument(
        "-id", "--id",
        type=int,
        default=None,
        help="Specific casualty id to triage"
    )
    parser.add_argument(
        "-kt", "--keep_triage",
        type=bool,
        default=False,
        help="Keep the triage data preserved and only triage casualties who have not been visited.\n"
    )
    parser.add_argument(
        "-pb", "--patient_bounds",
        type=bool,
        default=False,
        help="Enforce patient bounds or not.\n"
    )

    # Special arguments
    parser.add_argument(
        "-min_pd", "--max_injury_severity_percent_difference",
        type=float,
        default=5,
        help="Accurate representative casualty sizes are dependent on well np.random.normal \n"
             "can generate injury severities that match the specified injury severity distribution mean.\n"
             "This program will halt if the mean of any generated injury severity list is more than provided value.\n"
             "This option is only used when -num is provided and a new file/dataset is created."
    )
    parser.add_argument(
        "-fp", "--force_injury_severity_distributions",
        action='store_true',
        help="Iterate np.random.normal to attempt to find passing injury severity distributions.\n"
             "This option is only used when -num is provided and a new file/dataset is created.\n"
             "Using this option can invalidate the representative accuracy of your dataset."
    )
    opts = parser.parse_args()
    output_dir = opts.output_dir
    output_dir.mkdir(parents=True, exist_ok=True)

    now = datetime.now().strftime("%Y_%m_%d-%H_%M")

    protocols = [StartProtocol(), SaltProtocol(), BCDSieveProtocol()]
    intervention_times_min = [15] # Only really tested with 1 value
    final_injury_state_min = 60
    intervention_duration_min = 45
    # This will get us 1 tag at 15min in and 2 tags at 60 min (with and without interventions)
    # If there is no intervention for the injury, only 1 tag at 60 min

    triage_study = TriageStudy(Dataset.Army, protocols, output_dir)
    if opts.example:
        file_handler = logging.FileHandler(output_dir / f"triage_study_pipeline_example-{now}.log", mode='w')
        file_handler.setFormatter(logging.Formatter('%(asctime)s - %(message)s'))
        file_handler.setLevel(logging.INFO)
        _log.addHandler(file_handler)

        triage_study.keep_triage = opts.keep_triage
        triage_study.injury_opts.force_valid_distributions = opts.force_injury_severity_distributions
        triage_study.injury_opts.max_percent_difference = opts.max_injury_severity_percent_difference
        triage_study.triage(num_casualties=0,   # Number of casualties to generate
                            intervention_visit_times_min=intervention_times_min,
                            final_injury_state_min=final_injury_state_min,
                            intervention_duration_min=intervention_duration_min,
                            tgt_id=opts.id, skip_visited=opts.skip_visited, enforce_patient_bounds=opts.patient_bounds)
    elif opts.num_casualties:
        file_handler = logging.FileHandler(output_dir/f"triage_study_pipeline_{opts.num_casualties}-{now}.log", mode='w')
        file_handler.setFormatter(logging.Formatter('%(asctime)s - %(message)s'))
        file_handler.setLevel(logging.INFO)
        _log.addHandler(file_handler)

        triage_study.keep_triage = opts.keep_triage
        triage_study.injury_opts.force_valid_distributions = opts.force_injury_severity_distributions
        triage_study.injury_opts.max_percent_difference = opts.max_injury_severity_percent_difference
        triage_study.triage(num_casualties=opts.num_casualties,
                            intervention_visit_times_min=intervention_times_min,
                            final_injury_state_min=final_injury_state_min,
                            intervention_duration_min=intervention_duration_min,
                            tgt_id=opts.id, skip_visited=opts.skip_visited, enforce_patient_bounds=opts.patient_bounds)

def _reset_cases():
    eval_name = "example_casualties"
    injury_type = "hemothorax"
    rerun_cases = []

    global _regen_scenarios
    _regen_scenarios = True
    eval_file = Path(f"./test_results/itm/triage_study/{eval_name}.json")
    # Load both and compare tags at time of interest
    with open(eval_file, 'r') as ef:
        eval_study = json.load(ef)
    for case, casualty in eval_study.items():
        if not casualty["specification"]["pulse"]:
            continue
        for injury in casualty["specification"]["injuries"]:
            if injury["type"] == injury_type:
                rerun_cases.append(case)
                break
    print(f"Rerunning {len(rerun_cases)} cases:\n{rerun_cases}")

    def _clear_cases(status_file: str):
        exec_status: List[SEScenarioExecStatus] = []
        serialize_scenario_exec_status_list_from_file(str(status_file), exec_status)
        for status in exec_status:
            #status.set_fatal_runtime_error(False)
            #status.set_scenario_execution_state(eScenarioExecutionState.Complete)
            sce_file = Path(status.get_scenario_filename())
            for rerun_case in rerun_cases:
                if sce_file.parent.name == f"casualty_{rerun_case}":
                    status.rerun()
                    break
        serialize_scenario_exec_status_list_to_file(exec_status, str(status_file))

    _clear_cases(f"./test_results/itm/triage_study/{eval_name}/injuries/exec_status.json")
    _clear_cases(f"./test_results/itm/triage_study/{eval_name}/interventions/exec_status.json")


if __name__ == "__main__":
    #_reset_cases()
    main()
