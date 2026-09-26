# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import sys
import logging
import argparse
from pathlib import Path
from typing import List, Optional, Union

from pulse.cdm.utils.markdown import table
from pulse.cdm.utils.math_utils import format_float, format_percent
from pulse.cdm.enums import eEngineInitializationState
from pulse.cdm.scenario import eScenarioExecutionState, SEScenarioExecStatus
from pulse.cdm.validation import SEPatientTimeSeriesValidation, eValidationGrade, SETimeSeriesValidationTarget
from pulse.pipelines.dataset.timeseries_dataset_reader import gen_patient_targets, EngineConfig
from pulse.pipelines.validation.timeseries_validation import (
    validate, generate_validation_tables,
    gen_expected_str, gen_engine_val_str)
from pulse.cdm.io.scenario import serialize_scenario_exec_status_list_from_file
from pulse.cdm.io.validation import (
    serialize_patient_time_series_validation_to_file,
    serialize_patient_time_series_validation_list_to_file, serialize_patient_time_series_validation_from_file)


_pulse_logger = logging.getLogger('pulse')


def timeseries_validation_pipeline(
        log_file: Path,
        csv_file: Path,
        table_dir: Optional[Path] = None,
        out_file: Optional[Path] = None,
        assessment_files: Optional[list] = None
) -> SEPatientTimeSeriesValidation | None:
    """
    Processes given log and csv file through the timeseries validation
    pipeline.

    :param log_file: Path to log file.
    :param csv_file: Path to csv results file.
    :param table_dir: (Optional) Path to table output directory.
    :param out_file: (Optional) Generated targets will be serialized here.

    :return: Evaluated targets
    """

    config = EngineConfig.Standard
    if EngineConfig.ExpandedLungs.name in str(log_file):
        config = EngineConfig.ExpandedLungs

    patient_validation = gen_patient_targets(log_file=log_file, config=config)
    if patient_validation is None:
        _pulse_logger.error("Unable to generate patient targets")
        return None

    validate(patient_validation=patient_validation,
             csv_filename=csv_file,
             assessment_files=assessment_files,
             output_file=out_file)

    # Generate Tables (Optional)
    if table_dir is not None:
        generate_validation_tables(target_map=patient_validation, table_dir=table_dir, config=config)

    # Write the evaluated validation out (Optional)
    if out_file is not None:
        _pulse_logger.info(f"Writing {out_file}")
        out_file.parent.mkdir(parents=True, exist_ok=True)
        serialize_patient_time_series_validation_to_file(patient_validation, str(out_file))

    return patient_validation


def bulk_timeseries_validation_pipeline(
        filename_base_paths: Optional[List[Path]] = None,
        out_file: Path = None,
        table_dir: Optional[Union[Path, List[Optional[Path]]]] = None,
        serialize_per_file: bool = False
) -> list:
    """
    Processes bulk list of files through timeseries validation pipeline to
    one output file, optionally saving individual validation tables. If an
    exception is raised during execution, an attempt will be made to serialize
    the current list of targets.

    :param filename_base_paths: List of file base paths to process. ".log" and
        ".csv" will be appended to these paths to locate log and results files.
    :param out_file: Generated targets will be serialized to this file.
    :param table_dir: (Optional) Path or list of paths indicating where tables
        should be generated for the corresponding filename_base_path. If only
        one path is provided, all tables will be generated in that directory.
        If None is provided (single or as list item), tables will not be
        generated.
    :param serialize_per_file: If true, each individual file's validation targets
        will be serialized to its own json file, in addition to the bulk file.
    """
    all_tgts = list()

    if not filename_base_paths:
        _pulse_logger.warning("No files to process for timeseries validation.")
        return all_tgts

    cnt = 0
    num_files = len(filename_base_paths)
    # If only one table dir provided, use the same table dir for every input file
    if not isinstance(table_dir, List):
        table_dirs = [table_dir] * num_files
    else:
        table_dirs = table_dir

    try:
        # Run the pipeline on each input file
        for filename_base, t_dir in zip(filename_base_paths, table_dirs):
            cnt += 1

            # Find all data files to validate
            log_file = filename_base.parent / f"{filename_base.name}.log"
            csv_file = filename_base.parent / f"{filename_base.name}.csv"
            tgt_file = filename_base.parent / f"{filename_base.name}-Validation.json" if serialize_per_file else None
            # Look for any assessment json files
            json_files = filename_base.parent.glob('*.json')
            assessment_files = [f for f in json_files if "@" in f.name and filename_base.name in f.name]
            # Check if the csv file should have *Results
            if not csv_file.exists():
                csv_file = filename_base.parent / f"{filename_base.name}Results.csv"
                if not csv_file.exists():
                    _pulse_logger.error(f'[{cnt}/{num_files}] CSV file does not exist for {filename_base}')
                    continue

            _pulse_logger.info(f"[{cnt}/{num_files}] Validating : {csv_file}")
            tgts = timeseries_validation_pipeline(
                log_file=log_file,
                csv_file=csv_file,
                table_dir=t_dir,
                out_file=tgt_file,
                assessment_files=assessment_files
            )
            all_tgts.append(tgts)
    except:
        raise
    finally:
        # Save current target map, even if something goes wrong
        if out_file is not None:
            out_file.parent.mkdir(parents=True, exist_ok=True)
            _pulse_logger.info(f"Writing {out_file}")
            serialize_patient_time_series_validation_list_to_file(all_tgts, str(out_file))
    return all_tgts


def _get_baseline_target(tgt: SETimeSeriesValidationTarget, baseline_tgts: list) -> SETimeSeriesValidationTarget | None:
    for baseline_tgt in baseline_tgts:
        if baseline_tgt.get_header() == tgt.get_header() and \
           baseline_tgt.get_evaluation_type() == tgt.get_evaluation_type():
            return baseline_tgt
    return None


def _get_target_color(tgt: SETimeSeriesValidationTarget) -> str:
    color = "\"white\""  # white
    if tgt is None:
        return color
    if tgt.get_grade() == eValidationGrade.Good:
        color = "\"lime\""  # green
    elif tgt.get_grade() == eValidationGrade.Fair:
        color = "\"yellow\""  # yellow
    elif tgt.get_grade() == eValidationGrade.Bad:
        color = "\"red\""  # red
    return color


def main():
    logging.basicConfig(level=logging.INFO, format='%(levelname)s: %(message)s')
    logging.getLogger("formulas").setLevel(logging.WARNING)

    # Option to validate/generate tables for either the baseline/verification csv or the test_results
    parser = argparse.ArgumentParser(description="Process the full pipeline for timeseries validation")
    parser.add_argument(
        "-i", "--input",
        type=str,
        required=True,
        help="Perform patient validation on a results directory created by our development tools.\n"
             "  To do this, run from your install/bin and set this to either `verification` or `test_result`\n"
             "Perform patient validation on a specific csv/log file result using a filename base path.\n"
             "  E.g. path/to/file1 indicates path/to/file1.csv and path/to/file1.log should be processed."
             "  To do this, set this arg to the file name base path\n"
             "Perform patient validation on csv/log files provided in a ScenarioExecList json file\n"
             "  To do this, set this arg to the ScenarioExecList json file to be processed"
    )
    parser.add_argument(
        "-o", "--output-file",
        type=Path,
        default=None,
        help="Where generated targets should be serialized."
    )
    parser.add_argument(
        "-t", "--table-dir",
        type=Path,
        default=Path("./validation/tables/Patients"),
        help="If provided, generate tables and write them in this directory."
    )
    parser.add_argument(
        "-s", "--serialize-per-file",
        action='store_true',
        help="Serialize generated targets into individual files (in addition to bulk serialization)."
    )
    opts = parser.parse_args()

    filename_base_paths = []
    out_file = opts.output_file
    table_dir = opts.table_dir
    serialize_per_file = opts.serialize_per_file
    if 'verification' == opts.input or 'test_results' == opts.input:
        mode = opts.input
        search = Path(mode + "/scenarios/validation/")
        if mode == 'test_results':
            serialize_per_file = True
            if not opts.serialize_per_file:
                _pulse_logger.info("Enabling the writing of calculated validation target files.")

        files = search.glob('*.log')
        for file in files:
            filename_base_paths.append(Path(str(file.parent)+'/'+file.stem))
    elif '.json' in opts.input:
        statuses = list()
        serialize_scenario_exec_status_list_from_file(opts.input, statuses)
        for status in statuses:
            if (
                    status.get_initialization_state() != eEngineInitializationState.Initialized or
                    status.get_scenario_execution_state() != eScenarioExecutionState.Complete
            ):
                _pulse_logger.warning(
                    f"{status.get_scenario_filename()} results are incomplete. Skipping validation.")

            filename_base_paths.append(Path(status.get_csv_filename()).with_suffix(""))

        for category, value in SEScenarioExecStatus.summarize_exec_status_list(statuses).items():
            _pulse_logger.info(f"{category} Runs: {value}")
        if out_file is None:
            out_file = Path(opts.input).parent / f"{Path(opts.input).stem}-Validation.json"
    else:
        base_path = Path(opts.input)
        if len(base_path.parts) > 1 and base_path.parent.exists():
            filename_base_paths.append(base_path)
            if out_file is None:
                out_file = base_path.parent / f"{base_path.stem}-Validation.json"
        else:  # See if this is a patient
            base_path = f"./test_results/scenarios/validation/Patient-Validation-{opts.input}"
            if Path(base_path+".log").exists():
                serialize_per_file = True
                if not opts.serialize_per_file:
                    _pulse_logger.info("Enabling the writing of calculated validation target files.")
                filename_base_paths.append(Path(base_path))

    all_validation = bulk_timeseries_validation_pipeline(
        filename_base_paths=filename_base_paths,
        out_file=out_file,
        table_dir=table_dir,
        serialize_per_file=serialize_per_file
    )

    # Gather totals for each patient and create a Markdown table of validation statistics
    fields = [0, 1, 2, 3, 4, 5]
    headings = ["Category", "Good", "Fair", "Bad", "Not Validated", "Total"]
    align = []
    for i in range(len(fields)):
        align.append(('^', '^'))
    for validation in all_validation:
        data = []
        validation_red = 0
        validation_yellow = 0
        validation_green = 0
        validation_none = 0
        for category, targets in validation.get_targets().items():
            green = 0
            yellow = 0
            red = 0
            # A target with no grade was never evaluated (missing data, no target, unsupported
            # type). Count it separately - lumping it into Bad overstated the failure count and
            # disagreed with the markdown tables, which omit it, and the HTML, which paints it white.
            ungraded = 0
            for target in targets:
                grade = target.get_grade()
                if grade == eValidationGrade.Good:
                    green += 1
                elif grade == eValidationGrade.Fair:
                    yellow += 1
                elif grade == eValidationGrade.Bad:
                    red += 1
                else:
                    ungraded += 1
            validation_red += red
            validation_yellow += yellow
            validation_green += green
            validation_none += ungraded
            total = green + yellow + red + ungraded
            data.append((f"{category}",
                         f'<span class="success">{green}</span>',
                         f'<span class="warning">{yellow}</span>',
                         f'<span class="danger">{red}</span>',
                         f'{ungraded}',
                         f'{total}'))
        validation_total = validation_red + validation_yellow + validation_green + validation_none
        data.append(("<b>Totals</b>",
                     f'<span class="success"><b>{validation_green}</b></span>',
                     f'<span class="warning"><b>{validation_yellow}</b></span>',
                     f'<span class="danger"><b>{validation_red}</b></span>',
                     f'<b>{validation_none}</b>',
                     f'<b>{validation_total}</b>'))
        f = open(table_dir / f"{validation.get_patient().get_name()}ValidationSummaryTable.md", "w")
        table(f, data, fields, headings, align)

    # Only write a html file for test results
    if opts.input != "verification" and ".json" not in opts.input:
        if "test_results" == opts.input:
            names = [tgt.get_patient().get_name() for tgt in all_validation]
            # Push Standard patients to the front
            standards = ["ExpandedLungs-StandardFemale", "StandardFemale",
                         "ExpandedLungs-StandardMale", "StandardMale"]
            for standard in standards:
                if standard in names:
                    all_validation.insert(0, all_validation.pop(
                        [idx for idx, tgt in enumerate(all_validation) if tgt.get_patient().get_name() == standard][0]))
        html_file = "./test_results/PatientValidation.html"
        html_dir = Path("./validation/html/Patients")
        baseline_dir = Path("./verification/scenarios/validation")
        html_dir.mkdir(exist_ok=True, parents=True)
        _pulse_logger.info(f"Writing {html_file}")
        f = open(html_file, "w")
        f.write("<html>\n")
        f.write("<body>\n")
        f.write("<details>\n")
        f.write("<summary><font size=\"5\"><b>Patient Validation</b></font></summary>\n")
        for validation in all_validation:
            patient_name = validation.get_patient().get_name()
            f.write("<details>\n")
            f.write(f"<summary>{validation.get_patient().get_name()}</summary><p>\n")
            f.write("<br>\n")
            # Try to find the baseline associated with this patient
            # Baselines are named scenario-first (Patient-Validation-ExpandedLungs-<patient>),
            # but the patient displays as <patient>-ExpandedLungs, so the suffix has to move.
            expanded_suffix = f"-{EngineConfig.ExpandedLungs.name}"
            if patient_name.endswith(expanded_suffix):
                baseline_stem = f"Patient-Validation-{EngineConfig.ExpandedLungs.name}-" \
                                f"{patient_name[:-len(expanded_suffix)]}"
            else:
                baseline_stem = f"Patient-Validation-{patient_name}"
            baseline_validation_file = baseline_dir / f"{baseline_stem}-Validation.json"
            if baseline_validation_file.exists():
                baseline = SEPatientTimeSeriesValidation()
                serialize_patient_time_series_validation_from_file(str(baseline_validation_file), baseline)
            else:
                baseline = None
                _pulse_logger.error(f"Could not find baseline file {baseline_validation_file}")
            html_table = ""
            for t, tgts in validation.get_targets().items():
                html_table += "<table border=\"1\">\n"
                html_table += "<tr>"
                html_table += "<th> " + patient_name + " " + t + " Validation </th>"
                html_table += "<th> Expected Value </th>"
                html_table += "<th> Engine Value </th>"
                html_table += "<th> Percent Error </th>"
                html_table += "<th> Notes </th>"
                html_table += "<th> Baseline<br>Engine Value </th>"
                html_table += "<th> Baseline<br>Percent Error </th>"
                html_table += "</tr>\n"
                for tgt in tgts:
                    color = _get_target_color(tgt)
                    html_table += f"<tr bgcolor={color}>"
                    html_table += f"<td>" + tgt.get_header() + "</td>"
                    if not tgt.is_evaluated():
                        # Never evaluated (missing data, no target). gen_expected_str raises for a
                        # NotValidating target and format_float(None) renders a bare "%", so say so
                        # explicitly. The row stays white via the ungraded path in _get_target_color.
                        html_table += "<td> not validated </td>"
                        html_table += f"<td>" + gen_engine_val_str(tgt) + "</td>"
                        html_table += "<td> not validated </td>"
                    else:
                        html_table += f"<td>" + gen_expected_str(tgt) + "</td>"
                        html_table += f"<td>" + gen_engine_val_str(tgt) + "</td>"
                        html_table += f"<td>{format_percent(tgt.get_error_value())}%</td>"
                    html_table += f"<td>" + tgt.get_notes() + "</td>"
                    # baseline is None when no baseline file exists for this patient; fall through
                    # to the "Missing" cells below rather than dereferencing it.
                    baseline_tgt = None
                    if baseline is not None:
                        baseline_tgt = _get_baseline_target(tgt, baseline.get_targets().get(t, []))
                    if baseline_tgt is None:
                        html_table += f"<td bgcolor=\"white\"> Missing </td>"
                        html_table += f"<td bgcolor=\"white\"> Is this new? </td>"
                    else:
                        color = _get_target_color(baseline_tgt)
                        html_table += f"<td bgcolor={color}> {gen_engine_val_str(baseline_tgt)} </td>"
                        html_table += f"<td bgcolor={color}> {format_percent(baseline_tgt.get_error_value())}% </td>"
                    html_table += f"</tr>\n"
                html_table += "</table><br>\n"
            f.write(f"{html_table}</p></details>\n")  # End patient details
            patient_html = html_dir / f"{patient_name}.html"
            with open(patient_html, 'w') as h:
                h.write(f"<html><body>\n{html_table}</body></html>\n")
            _pulse_logger.info(f"Writing {patient_html}")
        f.write("</p></details>\n")  # End header details
        f.write("</body>\n")
        f.write("</html>\n")
        f.close()


if __name__ == "__main__":
    main()
