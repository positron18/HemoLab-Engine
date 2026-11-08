# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import json
import numpy as np
import re
import sys
import logging

from enum import Enum
from pathlib import Path
from typing import List

import PyPulse

from pulse.cdm.engine import SEDataRequested, eEvent
from pulse.cdm.validation import SESegmentValidationTarget, cite_references, generate_percentage_span, format_float, \
    eValidationGrade, grade_percentage, SESegmentValidationTargetEvaluation, format_value,     generate_grade_span, grade_miss
from pulse.cdm.utils.markdown import table
from pulse.cdm.utils.math_utils import percent_change, percent_tolerance, format_percent
from pulse.cdm.io.engine import serialize_data_requested_result_from_file
from pulse.cdm.io.validation import serialize_segment_validation_segment_list_from_file, \
    serialize_segment_validation_segment_list_to_file
from pulse.engine.PulseEngineResults import PulseLog

_pulse_logger = logging.getLogger('pulse')

class eTestOpt(Enum):
    Off = 0
    NoTables = 1
    GenTables = 2

_center = "align=\"center\""


def _color(grade: eValidationGrade | None) -> str:
    if grade is None:
        c = "white"
    elif grade == eValidationGrade.Good:
        c = "lime"
    elif grade == eValidationGrade.Fair:
        c = "yellow"
    elif grade == eValidationGrade.Bad:
        c = "red"
    else:
        c = "white"
    return f"bgcolor=\"{c}\""


def _format_percent(p: float | None, tgt: SESegmentValidationTarget):
    if p is None:
        return "&nbsp;"
    cv = tgt.get_computed_value()
    if type(cv) is int or type(cv) is float:
        return format_percent(p)
    if p == 0:
        return "Pass"
    return "Fail"


def _is_number(v) -> bool:
    return isinstance(v, (int, float, np.number)) and not isinstance(v, (bool, np.bool_))


# A segment reference in a formula: {3}, {-1}, {Mild:1}
_REFERENCE = re.compile(r"\{(?:[A-Za-z]+:)?-?[0-9]+\}")


def _segment_label(reference: str) -> str:
    """
    Label a segment reference for the Validation column:
    {0} -> "Baseline", {-1} -> "Healthy", {3} -> "Segment3", {Mild:1} -> "Mild Segment1"
    """
    sheet, _, segment = reference.strip("{}").rpartition(':')
    n = int(segment)
    if n == -1:
        label = "Healthy"
    elif n == 0:
        label = "Baseline"
    else:
        label = f"Segment{n}"
    return f"{sheet} {label}" if sheet else label


# The Validation column used words before it used symbols; both map to the same canonical form
_EXPRESSION_WORDS = [("GreaterThanEqualTo", "&ge;"), ("LessThanEqualTo", "&le;"),
                     ("GreaterThan", "&gt;"), ("LessThan", "&lt;"), ("EqualTo", "=")]


def _canonical_expression(s: str) -> str:
    """
    Reduce a Validation column expression to a form that ignores its computed values and its
    notation, so a target can be matched with its baseline evaluation:
      "LessThan Segment1 (75.2)" and "v &lt; Segment1 (75.4)"       -> "v&lt;Segment1"
      "[100,200]" and "100 &le; v &le; 200"                          -> "100&le;v&le;200"
    """
    s = re.sub(r"\s*\([^()]*\)", "", s)  # computed values, e.g. "(75.2)"
    for word, symbol in _EXPRESSION_WORDS:
        if s.startswith(word):
            s = f"v {symbol}{s[len(word):]}"
    range_match = re.fullmatch(r"\[(.*),(.*)\]", s.strip())
    if range_match:
        s = f"{range_match.group(1)}&le;v&le;{range_match.group(2)}"
    return re.sub(r"\s+", "", s)


def validate(name: str, scenario_dir: Path, results_dir: Path, sheet_name: str = "", test_opt = eTestOpt.Off) -> None:
    target_files = sorted([item.name for item in scenario_dir.glob("*")
                          if not item.is_dir() and "-ValidationTargets.json" in item.name])

    def find_results_files() -> (Path, Path, list[Path]):
        segments_filename = Path(results_dir / f"{target_name}Results-Segments.json")
        if not segments_filename.exists():
            _pulse_logger.error(f"Unable to locate segments for {segments_filename}")
            return None, None, []

        log_filename = Path(results_dir / f"{target_name}Results.log")
        if not log_filename.exists():
            _pulse_logger.warning(f"Unable to locate log file {log_filename}")
            log_filename = None

        # Are there any assessment files?
        assessment_files = [item for item in results_dir.glob(f"{target_name}*@*.json")]

        return segments_filename, log_filename, assessment_files

    # Create a directory to put our html
    if test_opt != eTestOpt.Off:
        html_dir = Path(f"./validation/html/test_results")
    else:
        html_dir = Path(f"./validation/html/baseline")
    html_dir.mkdir(parents=True, exist_ok=True)
    html_tables = []
    for target_file in target_files:
        if sheet_name and not target_file.startswith(sheet_name):
            continue
        target_name = target_file[:target_file.find('-')]
        # Create a directory to put our tables
        table_dir = Path(f"./validation/tables/{name}/{target_name}")
        table_dir.mkdir(parents=True, exist_ok=True)

        targets_filename = str(Path(scenario_dir / target_file))
        baseline_filename = f"./verification/scenarios/{name}/{target_name}Results-Validation.json"
        results_files = find_results_files()
        # idx 0 = segments file
        # idx 1 = log file
        # idx 2 = list of assessment files
        if results_files[0] is None:
            _pulse_logger.error(f"NOT Validating {targets_filename}")
            continue  # Must, at least, have a segments file

        # Get all validation targets and segment results from files
        _pulse_logger.info(f"Validating {results_files[0]} against {targets_filename}")
        targets = serialize_segment_validation_segment_list_from_file(targets_filename)
        if Path(baseline_filename).exists():
            baseline_targets = serialize_segment_validation_segment_list_from_file(baseline_filename)
        else:
            baseline_targets = None
            _pulse_logger.warning(f"{baseline_filename} does not exist, not comparing to baseline.")
        # Load the results for this test case
        results = serialize_data_requested_result_from_file(str(results_files[0]))

        # Look through the targets and find all the sheets this test case references
        referenced_results = {}
        for target in targets:
            for property_target in target.get_validation_targets():
                if property_target.has_comparison_formula():
                    #  Does this formula reference another workbook/sheet?
                    formula = property_target.get_comparison_formula()
                    # TODO Create global Healthy segments per patient and connect to them here
                    if "{Healthy}" in formula:
                        formula = formula.replace("{Healthy}", "{Healthy:0}")
                        property_target.set_comparison_formula(formula)
                    #  Note: If we want to also allow referencing other workbook books, maybe add another [a-zA-Z]+:
                    sheet_references = re.findall(r"\{[a-zA-Z]+:[0-9]+\}", formula, re.DOTALL)
                    for sheet_reference in sheet_references:
                        ref_sheet_name = re.findall(r"[a-zA-Z]+", sheet_reference, re.DOTALL)[0]
                        if ref_sheet_name not in referenced_results:
                            referenced_segments_filename = Path(str(results_files[0]).replace(target_name, ref_sheet_name))
                            if not referenced_segments_filename.exists():
                                _pulse_logger.error(f"Cannot find referenced sheet: {referenced_segments_filename}")
                            else:
                                referenced_results[ref_sheet_name] = (
                                    serialize_data_requested_result_from_file(str(referenced_segments_filename)))
                                #  TODO Not supporting referencing event/assessment values from another workbook/sheet
                                #  Would need to call find_results_files for the referenced sheet, and pass them along

        headers = ["Property Name", "Validation", "Engine Value", "Percent Error", "Percent Change", "Notes"]
        fields = list(range(len(headers)))
        align = [('<', '<')] * len(headers)

        for t, target in enumerate(targets):
            if not target.has_validation_targets():
                continue
            # This assumes the baseline has the same segments as the latest spreadsheet
            # If not... I am not sure how we can match up the new segment to the baseline segment
            baseline_target = None
            if baseline_targets:
                baseline_target = baseline_targets[t]
            # Get the result associated with this target
            seg_id = target.get_segment_id()
            _pulse_logger.info(f"Processing segment {seg_id}")

            # Evaluate targets and create Markdown tables for each segment
            table_data = []
            segment_durations = None
            for tgt in target.get_validation_targets():
                supplemental_results = None
                if "Event" in tgt.get_header():
                    header = tgt.get_header().split('-')
                    if results_files[1] is None:
                        _pulse_logger.error(f"No log file, cannot Validate {tgt.get_header()}")
                        continue
                    seg_start_time = results.get_segment(seg_id - 1).time_s
                    seg_end_time = results.get_segment(seg_id).time_s
                    log = PulseLog(log_files=[results_files[1]])
                    if not segment_durations:
                        segment_durations = log.get_active_events_in_window(seg_start_time, seg_end_time)
                    event = eEvent[header[1]]
                    if event not in segment_durations:
                        supplemental_results = segment_durations[None]
                    else:
                        supplemental_results = segment_durations[event]
                elif "Assessment" in tgt.get_header():
                    if len(results_files[2]) == 0:
                        _pulse_logger.error(f"No assessment files found, cannot Validate {tgt.get_header()}")
                        continue
                    header = tgt.get_header().split('-')
                    seg_end_time = results.get_segment(seg_id).time_s
                    if seg_end_time - int(seg_end_time) == 0:
                        seg_end_time = int(seg_end_time)
                    for assessment_file in results_files[2]:
                        if header[1] in assessment_file.name and f"@{seg_end_time}s.json" in assessment_file.name:
                            with open(assessment_file, 'r') as file:
                                supplemental_results = json.load(file)
                            break
                    if supplemental_results is None:
                        _pulse_logger.error(f"Could not get assessment value, cannot Validate {tgt.get_header()}")
                        continue

                # If the target result is event or assessment, we need to pull it and insert it into the results
                table_data.append(evaluate(seg_id, tgt, results, supplemental_results, referenced_results))

            table_name = table_dir.as_posix()
            table_name = table_name[table_name.rindex('/') + 1:]
            # Write our table for docs (but not for test results)
            if "baseline" in str(html_dir) or test_opt == eTestOpt.GenTables:
                md_filename = table_dir / f"Segment{seg_id}ValidationTable.md"
                with open(md_filename, "w") as md_file:
                    _pulse_logger.info(f"Writing {md_filename}")
                    lines = list()
                    if target.has_notes():
                        lines.append(target.get_notes().rstrip())
                        lines.append("\n\n")
                    lines.append(f"<center>\n<i>@tabledef {{{table_name}Segment{seg_id}}}. "
                                 f"Data request validation results for Segment {seg_id}.</i>\n</center>\n\n")
                    md_file.writelines(lines)
                    table(md_file, table_data, fields, headers, align)

            # Write a html table
            html_table = []
            html_table.append(f"<header><h1>{name} {table_name} Segment {seg_id}</h1></header>")
            html_table.append("<table border=\"1\">\n")
            html_table.append("<tr align=\"center\">")
            html_table.append("<th>Property Name</th>")
            html_table.append("<th>Engine Value</th>")
            html_table.append("<th>Baseline<br>Value</th>")
            html_table.append("<th colspan=\"2\">Expression</th>")
            html_table.append("<th>Error </th>")
            html_table.append("<th>Baseline<br>Error</th>")
            html_table.append("<th>Change </th>")
            html_table.append("<th>Baseline<br>Change</th>")
            html_table.append("<th>Notes</th>")
            html_table.append("</tr>\n")
            for tgt in target.get_validation_targets():
                b_tgt = None
                if baseline_target:
                    for bt in baseline_target.get_validation_targets():
                        if (bt.get_header() == tgt.get_header() and
                                bt.get_comparison_formula() == tgt.get_comparison_formula()):
                            b_tgt = bt
                            break
                if b_tgt is None:
                    _pulse_logger.warning(f"No baseline found for {tgt.get_header()}")
                first = True
                tgt_color = _color(tgt.get_grade())
                if not b_tgt:
                    b_tgt_color = _color(None)
                else:
                    b_tgt_color = _color(b_tgt.get_grade())
                logic_operator = None
                logic_span = ""
                if tgt.has_expression_join():
                    logic_operator = tgt.get_expression_join()
                else:
                    logic_span = f"colspan=\"2\""
                row_span = f"rowspan=\"{len(tgt._evaluated_expressions)}\""
                for exp, eva in tgt._evaluated_expressions.items():
                    html_table.append(f"<tr>")
                    if first:
                        html_table.append(f"<td {row_span} {tgt_color}> {tgt.get_header()} </td>")
                        html_table.append(f"<td {row_span} {tgt_color} {_center}>"
                                          f"{format_value(tgt.get_computed_value(), tgt)} </td>")
                        if not b_tgt:
                            html_table.append(f"<td {row_span} {b_tgt_color} {_center}>n/a</td>")
                        else:
                            html_table.append(f"<td {row_span} {b_tgt_color} {_center}>"
                                              f"{format_value(b_tgt.get_computed_value(), b_tgt)} </td>")
                    color = _color(eva.grade)
                    if not b_tgt:
                        b_eva = None
                        b_color = _color(None)
                    else:
                        # Compare without the computed values, and across the old ("GreaterThan 65")
                        # and current ("v &gt; 65") notation, so older baselines still match
                        raw_exp = _canonical_expression(exp)

                        b_eva = None
                        for b_exp, b in b_tgt._evaluated_expressions.items():
                            raw_b_exp = _canonical_expression(b_exp)
                            if raw_exp == raw_b_exp:
                                b_eva = b
                                b_color = _color(b_eva.grade)
                        if b_eva is None:
                            b_color = _color(None)
                            _pulse_logger.error(f"{exp} not found in baseline")
                    html_table.append(f"<td {logic_span} {color}> {exp} </td>")
                    if not logic_span and first:
                        html_table.append(f"<td {_center} {row_span} {tgt_color}>{logic_operator}</td>")
                    html_table.append(f"<td {color} {_center}>{_format_percent(eva.error, tgt)}</td>")
                    if not b_eva:
                        html_table.append(f"<td {b_color} {_center}>n/a</td>")
                    else:
                        html_table.append(f"<td {b_color} {_center}>{_format_percent(b_eva.error, b_tgt)}</td>")
                    html_table.append(f"<td {color} {_center}> {_format_percent(eva.change, tgt)}</td>")
                    if not b_eva:
                        html_table.append(f"<td {b_color} {_center}>n/a</td>")
                    else:
                        html_table.append(f"<td {b_color} {_center}>{_format_percent(b_eva.change, b_tgt)}</td>")
                    if first:
                        first = False
                        html_table.append(f"<td {row_span} {tgt_color}>" + tgt.get_notes() + "</td>")
                    html_table.append(f"</tr>\n")
            html_table.append("</table><br><br>\n")
            html_tables.append(html_table)

            # Write the segments out with evaluations
            if test_opt != eTestOpt.Off:
                validated_targets_filename = str(results_dir / f"{target_name}Results-Validation.json")
                serialize_segment_validation_segment_list_to_file(targets, validated_targets_filename)

    # Write the html tables out
    html_filename = html_dir / f"{name}ValidationTables.html"
    with open(html_filename, "w") as html_file:
        _pulse_logger.info(f"Writing {html_filename}")
        html_file.write("<html><body>\n")
        for html_table in html_tables:
            html_file.writelines(html_table)
        html_file.write("</html></body>\n")


def evaluate(seg_id: int,
             tgt: SESegmentValidationTarget,
             results: SEDataRequested,
             supplemental_results: dict,
             referenced_results: dict) -> List[str]:
    header = tgt.get_header()
    _pulse_logger.info(f"Evaluating {header}")

    epsilon = 1E-9

    result = results.get_segment(seg_id)
    if result is None:
        _pulse_logger.error(f"Could not find result for segment {seg_id}")
        return []
    if "Event" in header:
        header = header.replace("Event-", "")
        engine_val = supplemental_results[header.split('-')[1]]
    elif "Assessment" in header:
        header = header.replace("Assessment-", "")
        engine_val = supplemental_results[header.split('-')[1]]
    else:
        header_idx = results.get_header_index(header)
        if header_idx is None:
            _pulse_logger.error(f"Could not find results for {header} in segment {seg_id}")
            return []
        engine_val = result.values[header_idx]

    def _convert_unit(_header: str, _val: float):
        paren_idx = _header.find("(")
        if paren_idx != -1:
            requested_unit = _header[paren_idx+1:-1].replace("_", " ")
            engine_full_header = results.get_headers()[results.get_header_index(_header)]
            engine_paren_idx = engine_full_header.find("(")
            if engine_paren_idx == -1:
                raise ValueError(f"Cannot convert between {requested_unit} and unitless for {_header}")
            curr_unit = engine_full_header[engine_paren_idx+1:-1].replace("_", " ")
            if curr_unit != requested_unit:
                _val = PyPulse.convert(_val, curr_unit, requested_unit)

        return _val

    # Convert to validation unit if needed
    engine_val = _convert_unit(header, engine_val)  # If engine val is not a float, returns the value
    tgt.set_computed_value(engine_val)
    # Check for multiple expressions
    # Not currently supporting a mix of 'and' and 'or', or parens at this point
    # The problem is splitting out the %diff and %change for each expression and getting them into the table
    # It's probably not that bad, we can revisit if needed
    logical_join = None
    formula = tgt.get_comparison_formula()
    replace = tgt.get_comparison_formula().lower()
    s = replace.find("baseline")
    if s >= 0:
        formula = f"{formula[:s]}-1{formula[s + 8:]}"
    # "and"/"or" only join expressions as whole words, so a string target such as "NormalSinus"
    # or a sheet reference such as {Standard:1} is not split apart
    has_and = re.search(r"\band\b", formula) is not None
    has_or = re.search(r"\bor\b", formula) is not None
    if (has_and and has_or) or '(' in formula:
        _pulse_logger.error(f"We currently don't support this complex of a formula: {formula}")
        return []
    # Split out multiple expressions
    if has_and:
        logical_join = " and "
        expressions = re.split(r"\band\b", formula)
    elif has_or:
        logical_join = " or "
        expressions = re.split(r"\bor\b", formula)
    else:
        expressions = [formula]
    fmt = tgt.get_table_formatting()
    # A missed inequality or range is yellow within this percent of its threshold/bound, else red
    good_percent = 10 if not tgt.has_good_percent_error() else tgt.get_good_percent_error()

    expected_parts = []
    error_parts = []
    change_parts = []
    evaluations = []
    for expression in expressions:
        expression_expected_str = ""
        expression_error_str = ""
        expression_change_str = ""
        # Grab the formula, so we can use it in the table, so we know how we got the expected value
        compare_type = expression.replace("{v}", "").strip()
        #   Find all local segment references
        local_references = set(re.findall(r"\{-?[0-9]+\}", expression, re.DOTALL))
        for local_reference in local_references:
            segment = int(local_reference.replace('{', '').replace('}', ''))
            tgt_result = results.get_segment(segment)
            if tgt_result is None:
                raise Exception("Could not find result for segment " + local_reference)
            segment_val = tgt_result.values[results.get_header_index(header)]
            segment_val = _convert_unit(header, segment_val)
            # Replace the reference with the value
            expression = expression.replace(local_reference, str(segment_val))
        #   Find all external segment references
        sheet_references = set(re.findall(r"\{[a-zA-Z]+:-?[0-9]+\}", expression, re.DOTALL))
        for sheet_reference in sheet_references:
            sheet_info = sheet_reference.replace('{', '').replace('}', '').split(':')
            tgt_result = referenced_results[sheet_info[0]].get_segment(int(sheet_info[1]))
            if tgt_result is None:
                raise Exception("Could not find result for segment " + sheet_reference)
            segment_val = tgt_result.values[referenced_results[sheet_info[0]].get_header_index(header)]
            segment_val = _convert_unit(header, segment_val)
            # Replace the reference with the value
            expression = expression.replace(sheet_reference, str(segment_val))

        referenced_segments = list(local_references) + list(sheet_references)
        if len(referenced_segments) > 1 and '[' not in expression:  # Each range bound is labeled
            _pulse_logger.warning(f"Multiple segments referenced in an expression...not sure table will make sense")

        expected_val_expression = (expression.replace('=', '')
                                   .replace('>', '')
                                   .replace('<', '')
                                   .replace("{v}", '')).strip()
        try:
            if "nan" in expected_val_expression:
                expected_val = np.nan
                _pulse_logger.error(f"Expected value is NaN, is this intentional?")
            else:
                expected_val = eval(expected_val_expression)
        except NameError:
            _pulse_logger.error(f"Unable to evaluate expression {expected_val_expression}")
            return []

        evaluation = SESegmentValidationTargetEvaluation()

        def _evaluate_equal_to() -> (str, str):
            # Grade engine_val against expected_val as an equality comparison.
            # Mutates evaluation.error/grade and returns (error_str, expected_str).
            if isinstance(expected_val, float) and np.isnan(expected_val):
                # No target was supplied. percent_tolerance returns 0.0 when expected AND
                # calculated are both NaN, which would publish a missing target against a
                # missing engine value as a green 0.00% pass. Leave it ungraded instead.
                evaluation.error = None
                evaluation.grade = None
                return "not validated", "not validated"
            if type(engine_val) is float or type(engine_val) is int:
                # percent_tolerance (not percent_difference) so the error is signed relative to the
                # expected value - negative when the engine is below it - matching the patient
                # validation tables and the already-signed percent_change used just above.
                evaluation.error = percent_tolerance(expected_val, engine_val, epsilon)
                # Close enough
                if abs(evaluation.error) < epsilon:
                    evaluation.error = 0.
                success = 10 if not tgt.has_good_percent_error() else tgt.get_good_percent_error()
                warning = 30 if not tgt.has_fair_percent_error() else tgt.get_fair_percent_error()
                evaluation.grade = grade_percentage(evaluation.error, success, warning)
                return (generate_percentage_span(evaluation.error, success, warning),
                        f"{format_float(expected_val, fmt)}")
            elif type(engine_val) is bool:
                if engine_val != expected_val:
                    evaluation.error = 100.
                    evaluation.grade = eValidationGrade.Bad
                    return "<span class=\"danger\">Fail</span>", f"{expected_val}"
                evaluation.error = 0.
                evaluation.grade = eValidationGrade.Good
                return "<span class=\"success\">Pass</span>", f"{expected_val}"
            elif type(engine_val) is str:
                expected = expected_val.replace('"', '').replace("'", '')
                if engine_val != expected:
                    evaluation.error = 100.
                    evaluation.grade = eValidationGrade.Bad
                    return "<span class=\"danger\">Fail</span>", f"{expected}"
                evaluation.error = 0.
                evaluation.grade = eValidationGrade.Good
                return "<span class=\"success\">Pass</span>", f"{expected}"
            else:
                # Nothing we can compare - leave it ungraded ("not validated", white) rather than
                # emitting a blank cell that reads as a silently passing row.
                evaluation.error = None
                evaluation.grade = None
                _pulse_logger.error(f"Unsupported data type for property {header}")
                return "not validated", "not validated"

        if '>' in expression or '<' in expression:
            if '>' in expression:
                if '=' in expression:
                    compare_type = "v " + compare_type.replace(">=", "&ge;")
                    op = lambda a, b: a >= b
                else:
                    compare_type = "v " + compare_type.replace(">", "&gt;")
                    op = lambda a, b: a > b
            else:
                if '=' in expression:
                    compare_type = "v " + compare_type.replace("<=", "&le;")
                    op = lambda a, b: a <= b
                else:
                    compare_type = "v " + compare_type.replace("<", "&lt;")
                    op = lambda a, b: a < b
            expression_expected_str = f"{format_float(expected_val, fmt)}"

            if not _is_number(engine_val) or (isinstance(expected_val, float) and np.isnan(expected_val)):
                # Nothing to compare against (missing target/reference) or a non-numeric engine
                # value - leave it ungraded ("not validated", white), as the equality path does.
                if not _is_number(engine_val):
                    _pulse_logger.error(f"Unsupported data type for inequality on {header}")
                evaluation.error = None
                evaluation.grade = None
                expression_error_str = "not validated"
            else:
                evaluation.change = percent_change(expected_val, engine_val, epsilon)
                # Decide pass/fail on the raw values, not on the sign of percent_change, which is
                # always +inf when the threshold is 0 (e.g. "{v} > 0" would pass for a negative value).
                if op(engine_val, expected_val):
                    evaluation.grade = eValidationGrade.Good
                    expression_change_str = generate_grade_span(evaluation.change, evaluation.grade)
                else:
                    # A missed inequality is never green, however close it is: yellow when the engine
                    # value is within the row's good percent (10% by default) of the threshold, red
                    # beyond that. The error is signed relative to the threshold, like EqualTo.
                    # A NaN engine value gives a NaN error, which goes red.
                    evaluation.error = percent_tolerance(expected_val, engine_val, epsilon)
                    if abs(evaluation.error) < epsilon:
                        evaluation.error = 0.
                    evaluation.grade = grade_miss(evaluation.error, good_percent)
                    expression_error_str = generate_grade_span(evaluation.error, evaluation.grade)

        elif '=' in expression:
            compare_type = "v " + compare_type
            expression_error_str, expression_expected_str = _evaluate_equal_to()

        elif '[' in expression and ']' in expression:
            # Same rule as the inequalities: inside the range (bounds included) is green, outside
            # is never green - yellow within the row's good percent (10% by default) of the nearest
            # bound, red beyond. The error is signed: negative below the range, positive above.
            # Each bound may be a number or an expression with segment references, e.g.
            # [{1} + 1, {1} + 5] or [0.90*{1}, {Mild:1}].
            bound_texts = compare_type.replace('[', '').replace(']', '').split(',')
            bound_exprs = expression.replace('[', '').replace(']', '').split(',')
            compare_type = None  # The range builds its own Validation text below
            if len(bound_texts) != 2 or len(bound_exprs) != 2:
                _pulse_logger.error(f"A range needs exactly two bounds: {tgt.get_comparison_formula()}")
                return []
            try:
                tgt_min, tgt_max = (float(eval(b, {"__builtins__": {}}, {"nan": np.nan, "inf": np.inf}))
                                    for b in bound_exprs)
            except (NameError, SyntaxError, TypeError, ValueError):
                _pulse_logger.error(f"Unable to evaluate range {tgt.get_comparison_formula()}")
                return []
            # A bound with references reads "Segment1 + 1 (5.75)"; a plain number reads "5.75"
            labels = []
            for text, value in zip(bound_texts, (tgt_min, tgt_max)):
                text = text.strip()
                if _REFERENCE.search(text):
                    labels.append(f"{_REFERENCE.sub(lambda m: _segment_label(m.group(0)), text)} "
                                  f"({format_float(value, fmt)})")
                else:
                    labels.append(format_float(value, fmt))
            # Written as "min <= v <= max" (with HTML entities), like the "v > 65" inequalities
            expression_expected_str = f"{labels[0]} &le; v &le; {labels[1]}"

            if not _is_number(engine_val) or np.isnan(tgt_min) or np.isnan(tgt_max):
                if not _is_number(engine_val):
                    _pulse_logger.error(f"Unsupported data type for range on {header}")
                evaluation.error = None
                evaluation.grade = None
                expression_error_str = "not validated"
            elif tgt_min > tgt_max:
                # Possible when the bounds come from segment values; no value can be inside an
                # empty range, so it cannot pass. Graded red with no error value ("n/a").
                _pulse_logger.error(f"Range minimum {tgt_min} is above its maximum {tgt_max} for {header}")
                evaluation.error = np.nan
                evaluation.grade = eValidationGrade.Bad
                expression_error_str = generate_grade_span(evaluation.error, evaluation.grade)
            else:
                if tgt_min <= engine_val <= tgt_max:
                    evaluation.error = 0.
                    evaluation.grade = eValidationGrade.Good
                else:
                    if np.isnan(engine_val):
                        evaluation.error = np.nan
                    elif engine_val > tgt_max:
                        evaluation.error = percent_tolerance(tgt_max, engine_val, epsilon)
                    else:
                        evaluation.error = percent_tolerance(tgt_min, engine_val, epsilon)
                    # A miss by less than epsilon is still a miss (never green), shown as 0.00%
                    if abs(evaluation.error) < epsilon:
                        evaluation.error = 0.
                    evaluation.grade = grade_miss(evaluation.error, good_percent)
                expression_error_str = generate_grade_span(evaluation.error, evaluation.grade)

        else:
            # TODO empty formula means we are not validating this row
            # TODO Trends to/from a value
            _pulse_logger.error(f"Not sure how to handle expression: {expression}")
            continue

        # Add comparison type to beginning of expected string (ranges already built theirs)
        if compare_type is not None:
            if len(referenced_segments) > 0:
                # TODO Not supporting multiple segment references in 1 expression
                compare_type = compare_type.replace(referenced_segments[0], _segment_label(referenced_segments[0]))
                expression_expected_str = f"{compare_type} ({expression_expected_str})"
            elif compare_type:
                expression_expected_str = compare_type

        tgt.add_evaluated_expressions(expression_expected_str, evaluation)
        evaluations.append(evaluation)
        expected_parts.append(expression_expected_str)
        error_parts.append(expression_error_str)
        change_parts.append(expression_change_str)

    # Build the cells. A joined row lists one entry per expression, in formula order, in both the
    # Error and Change columns ("&mdash;" where that expression has no value for the column), so
    # each number lines up with its part of the Validation column. A column with no values at all
    # is left empty.
    def _join_cell(parts: List[str]) -> str:
        if not any(parts):
            return ""
        if not logical_join:
            return parts[0]
        return logical_join.join(p if p else "&mdash;" for p in parts)

    formula_expected_str = logical_join.join(expected_parts) if logical_join else \
        (expected_parts[0] if expected_parts else "")
    formula_error_str = _join_cell(error_parts)
    formula_change_str = _join_cell(change_parts)

    if tgt.get_reference():
        formula_expected_str += cite_references(tgt.get_reference())

    # Grade the target from the per-expression grades, not by searching the span text (grading the
    # Error and Change cells' text separately once let a passing part overwrite a failing one).
    #   and / single expression: the worst expression grade
    #   or: the best expression grade
    graded = [e.grade for e in evaluations if e.grade is not None]
    is_or = logical_join is not None and "or" in logical_join
    if not graded:
        tgt.set_grade(None)
    elif is_or:
        tgt.set_grade(min(graded, key=lambda g: g.value))
    else:
        tgt.set_grade(max(graded, key=lambda g: g.value))

    if logical_join:
        # Each part keeps its own color: a passing part's margin (e.g. 43% under an upper limit)
        # is green, and only a part that missed is yellow/red. Recoloring every part with the
        # row's grade made a passing margin look like an error. The target grade (above) carries
        # the row's overall result.
        tgt.set_expression_join("or" if is_or else "and")

    return [
        header,
        formula_expected_str if formula_expected_str else "&nbsp;",
        format_value(engine_val, tgt),
        formula_error_str if formula_error_str else "&nbsp;",
        formula_change_str if formula_change_str else "&nbsp;",
        tgt.get_notes() if tgt.get_notes() else "&nbsp;"
        ]


def main():
    logging.basicConfig(level=logging.DEBUG, format='%(levelname)s: %(message)s')

    if len(sys.argv) < 3:
        _pulse_logger.error("Expected inputs : <validation targets directory> <results directory> [markdown directory]")
        sys.exit(1)

    targets_dir = Path(sys.argv[1])
    results_dir = Path(sys.argv[2])
    markdown_dir = None

    if not targets_dir.is_dir():
        _pulse_logger.error("Please provide a valid validation targets directory")
        sys.exit(1)

    if not results_dir.is_dir():
        _pulse_logger.error("Please provide a valid results directory")
        sys.exit(1)

    if len(sys.argv) > 3:
        markdown_dir = Path(sys.argv[3])
        if not markdown_dir.is_dir():
            _pulse_logger.error("Please provide a valid markdown directory")
            sys.exit(1)

    validate(targets_dir, results_dir, markdown_dir)


if __name__ == "__main__":
    main()
