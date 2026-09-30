# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

from pulse.cdm.validation import SEValidationTarget, \
    SESegmentValidationPipelineConfig, SESegmentValidationSegmentTable, \
    SESegmentValidationTarget, SESegmentValidationSegment, \
    SETimeSeriesValidationTarget, SEPatientTimeSeriesValidation, SESegmentValidationTargetEvaluation, eValidationGrade
from pulse.cdm.io.patient import serialize_patient_from_bind, serialize_patient_to_bind
from pulse.cdm.bind.Validation_pb2 import ValidationTargetData, \
                                      SegmentValidationTargetEvaluationData, \
                                      SegmentValidationTargetData, SegmentValidationSegmentData, \
                                      SegmentValidationSegmentTableData, SegmentValidationSegmentTableListData, \
                                      SegmentValidationSegmentListData, SegmentValidationPipelineConfigurationData, \
                                      TimeSeriesValidationTargetData, TimeSeriesValidationTargetListData, \
                                      PatientTimeSeriesValidationData, PatientTimeSeriesValidationListData
from pulse.cdm.io.plots import *


def serialize_validation_target_to_bind(src: SEValidationTarget, dst: ValidationTargetData):
    dst.Header = src.get_header()
    dst.Reference = src.get_reference()
    dst.Notes = src.get_notes()
    if src.has_table_formatting():
        dst.TableFormatting = src.get_table_formatting()
    if src.has_computed_value():
        value = src.get_computed_value()
        if isinstance(value, float):
            dst.Value = src.get_computed_value()
        elif isinstance(value, str):
            dst.Enum = src.get_computed_value()
        elif isinstance(value, bool):
            dst.Bool = src.get_computed_value()
    if src.has_good_percent_error():
        dst.GoodPercentError = src.get_good_percent_error()
    if src.has_fair_percent_error():
        dst.FairPercentError = src.get_fair_percent_error()
    if src.has_grade():
        dst.Grade = src.get_grade().value


def serialize_validation_target_from_bind(src: ValidationTargetData, dst: SEValidationTarget):
    dst.clear()
    dst.set_header(src.Header)
    dst.set_reference(src.Reference)
    dst.set_notes(src.Notes)
    dst.set_table_formatting(src.TableFormatting)

    if src.HasField("Value"):
        dst.set_computed_value(src.Value)
    elif src.HasField("Enum"):
        dst.set_computed_value(src.Enum)
    elif src.HasField("Bool"):
        dst.set_computed_value(src.Bool)
    if src.GoodPercentError > 0:
        dst.set_good_percent_error(src.GoodPercentError)
    if src.FairPercentError > 0:
        dst.set_fair_percent_error(src.FairPercentError)
    if src.HasField("Grade"):
        dst.set_grade(eValidationGrade(src.Grade))


def serialize_segment_validation_target_evaluation_to_bind(src: SESegmentValidationTargetEvaluation,
                                                           dst: SegmentValidationTargetEvaluationData):
    # grade is None for targets that could not be evaluated (unsupported type, missing data);
    if src.grade is not None:
        dst.Grade = src.grade.value
    if src.change is not None:
        dst.Change = src.change
    elif src.error is not None:
        dst.Error = src.error


def serialize_segment_validation_target_evaluation_from_bind(src: SegmentValidationTargetEvaluationData,
                                                             dst: SESegmentValidationTargetEvaluation):
    dst.grade = eValidationGrade(src.Grade)
    if src.HasField("Change"):
        dst.change = src.Change
    elif src.HasField("Error"):
        dst.error = src.Error


def serialize_segment_validation_target_to_bind(src: SESegmentValidationTarget, dst: SegmentValidationTargetData):
    serialize_validation_target_to_bind(src, dst.ValidationTarget)
    if src.has_comparison_formula():
        dst.ComparisonFormula = src.get_comparison_formula()
    if src.has_expression_join():
        dst.ExpressionJoin = src.get_expression_join()

    for expression, evaluation in src._evaluated_expressions.items():
        serialize_segment_validation_target_evaluation_to_bind(evaluation, dst.Expression[expression])


def serialize_segment_validation_target_from_bind(src: SegmentValidationTargetData, dst: SESegmentValidationTarget):
    dst.clear()
    serialize_validation_target_from_bind(src.ValidationTarget, dst)
    if src.ComparisonFormula:
        dst.set_comparison_formula(src.ComparisonFormula)
    if src.ExpressionJoin:
        dst.set_expression_join(src.ExpressionJoin)

    for exp, evaData in src.Expression.items():
        eva = SESegmentValidationTargetEvaluation()
        serialize_segment_validation_target_evaluation_from_bind(evaData, eva)
        dst.add_evaluated_expressions(exp, eva)


def serialize_segment_validation_segment_to_bind(src: SESegmentValidationSegment, dst: SegmentValidationSegmentData):
    dst.Segment = src.get_segment_id()
    dst.Notes = src.get_notes()
    for tgt in src.get_validation_targets():
        serialize_segment_validation_target_to_bind(tgt, dst.SegmentValidationTarget.add())


def serialize_segment_validation_segment_from_bind(src: SegmentValidationSegmentData):
    dst = SESegmentValidationSegment()

    dst.set_notes(src.Notes)
    dst.set_segment_id(src.Segment)

    tgts = []
    for tgtData in src.SegmentValidationTarget:
        tgt = SESegmentValidationTarget()
        serialize_segment_validation_target_from_bind(tgtData, tgt)
        tgts.append(tgt)
    dst.set_validation_targets(tgts)

    return dst


def serialize_segment_validation_segment_table_to_bind(
    src: SESegmentValidationSegmentTable,
    dst: SegmentValidationSegmentTableData
) -> None:
    if src.has_table_name():
        dst.TableName = src.get_table_name()
    if src.has_scenario_name():
        dst.ScenarioName = src.get_scenario_name()
    if src.has_segment():
        dst.Segment = src.get_segment()
    dst.Header.extend(src.get_headers())
    dst.DataRequestFile.extend(src.get_data_request_files())


def serialize_segment_validation_segment_table_from_bind(
    src: SegmentValidationSegmentTableData,
    dst: SESegmentValidationSegmentTable
) -> None:
    dst.set_table_name(src.TableName)
    dst.set_scenario_name(src.ScenarioName)
    dst.set_segment(src.Segment)
    headers = dst.get_headers()
    for h in src.Header:
        headers.append(h)
    dr_files = dst.get_data_request_files()
    for f in src.DataRequestFile:
        dr_files.append(f)


def serialize_segment_validation_segment_table_to_string(
    src: SESegmentValidationSegmentTable,
    fmt: eSerializationFormat
) -> str:
    dst = SegmentValidationSegmentTableData()
    serialize_segment_validation_segment_table_to_bind(src, dst)
    return json_format.MessageToJson(dst, True, True)


def serialize_segment_validation_segment_table_from_string(
    string: str,
    dst: SESegmentValidationSegmentTable,
    fmt: eSerializationFormat
) -> None:
    src = SegmentValidationSegmentTableData()
    json_format.Parse(string, src)
    serialize_segment_validation_segment_table_from_bind(src, dst)


def serialize_segment_validation_segment_table_to_file(src: SESegmentValidationSegmentTable, filename: str) -> None:
    string = serialize_segment_validation_segment_table_to_string(src, eSerializationFormat.JSON)
    with open(filename, "w") as file:
        file.write(string)


def serialize_segment_validation_segment_table_from_file(
    filename: str,
    dst: SESegmentValidationSegmentTable
) -> None:
    with open(filename) as f:
        string = f.read()
    serialize_segment_validation_segment_table_from_string(string, dst, eSerializationFormat.JSON)


def serialize_segment_validation_segment_list_to_bind(src: List[SESegmentValidationSegment],
                                                      dst: SegmentValidationSegmentListData):
    for segment in src:
        serialize_segment_validation_segment_to_bind(segment, dst.SegmentValidationSegment.add())


def serialize_segment_validation_segment_list_from_bind(src: SegmentValidationSegmentListData):
    dst = []
    for segmentData in src.SegmentValidationSegment:
        dst.append(serialize_segment_validation_segment_from_bind(segmentData))

    return dst


def serialize_segment_validation_segment_list_to_string(src: List[SESegmentValidationSegment],
                                                        fmt: eSerializationFormat):
    dst = SegmentValidationSegmentListData()
    serialize_segment_validation_segment_list_to_bind(src, dst)
    return json_format.MessageToJson(dst, True, True)


def serialize_segment_validation_segment_list_to_file(src: List[SESegmentValidationSegment], filename: str):
    string = serialize_segment_validation_segment_list_to_string(src, eSerializationFormat.JSON)
    file = open(filename, "w")
    n = file.write(string)
    file.close()


def serialize_segment_validation_segment_list_from_string(string: str, fmt: eSerializationFormat):
    src = SegmentValidationSegmentListData()
    json_format.Parse(string, src)
    return serialize_segment_validation_segment_list_from_bind(src)


def serialize_segment_validation_segment_list_from_file(filename: str):
    with open(filename) as f:
        string = f.read()
    return serialize_segment_validation_segment_list_from_string(string, eSerializationFormat.JSON)


def serialize_segment_validation_segment_table_list_to_bind(
    src: List[SESegmentValidationSegmentTable],
    dst: SegmentValidationSegmentTableListData
) -> None:
    for table in src:
        serialize_segment_validation_segment_table_to_bind(table, dst.Table.add())


def serialize_segment_validation_segment_table_list_from_bind(
    src: SegmentValidationSegmentTableData,
    dst: List[SESegmentValidationSegmentTable]
) -> None:
    for tableData in src.Table:
        table = SESegmentValidationSegmentTable()
        serialize_segment_validation_segment_table_from_bind(tableData, table)
        dst.append(table)


def serialize_segment_validation_segment_table_list_to_string(
    src: List[SESegmentValidationSegmentTable],
    fmt: eSerializationFormat
) -> str:
    dst = SegmentValidationSegmentTableListData()
    serialize_segment_validation_segment_table_list_to_bind(src, dst)
    return json_format.MessageToJson(dst, True, True)


def serialize_segment_validation_segment_table_list_to_file(src: List[SESegmentValidationSegmentTable], filename: str) -> None:
    string = serialize_segment_validation_segment_table_list_to_string(src, eSerializationFormat.JSON)
    with open(filename, "w") as file:
        file.write(string)


def serialize_segment_validation_segment_table_list_from_string(
    string: str,
    dst: List[SESegmentValidationSegmentTable],
    fmt: eSerializationFormat
) -> None:
    src = SegmentValidationSegmentTableListData()
    json_format.Parse(string, src)
    serialize_segment_validation_segment_table_list_from_bind(src, dst)


def serialize_segment_validation_segment_table_list_from_file(
    filename: str,
    dst: List[SESegmentValidationSegmentTable]
) -> None:
    with open(filename) as f:
        string = f.read()
    serialize_segment_validation_segment_table_list_from_string(string, dst, eSerializationFormat.JSON)


def serialize_segment_validation_pipeline_config_from_file(filename: str, dst: SESegmentValidationPipelineConfig):
    with open(filename) as f:
        string = f.read()
    serialize_segment_validation_pipeline_config_from_string(string, dst, eSerializationFormat.JSON)


def serialize_segment_validation_pipeline_config_from_string(string: str, dst: SESegmentValidationPipelineConfig, fmt: eSerializationFormat):
    src = SegmentValidationPipelineConfigurationData()
    json_format.Parse(string, src)
    serialize_segment_validation_pipeline_config_from_bind(src, dst)


def serialize_segment_validation_pipeline_config_from_bind(src: SegmentValidationPipelineConfigurationData, dst: SESegmentValidationPipelineConfig):
    dst.clear()

    serialize_plotter_list_from_bind(src.Plots, dst.get_plotters())
    serialize_segment_validation_segment_table_list_from_bind(src.Tables, dst.get_tables())


def serialize_time_series_validation_target_to_bind(
    src: SETimeSeriesValidationTarget,
    dst: TimeSeriesValidationTargetData
) -> None:
    serialize_validation_target_to_bind(src, dst.ValidationTarget)
    if src.has_assessment():
        dst.Assessment = src.get_assessment()
    if src.has_patient_specific_setting():
        dst.PatientSpecific = src.is_patient_specific()
    dst.EvaluationType = src.get_evaluation_type().value

    if src.get_comparison_type() == SETimeSeriesValidationTarget.eComparisonType.EqualToValue:
        dst.TargetValue = src.get_target()
    elif src.get_comparison_type() == SETimeSeriesValidationTarget.eComparisonType.Range:
        dst.TargetRange.Minimum = src.get_target_minimum()
        dst.TargetRange.Maximum = src.get_target_maximum()
    elif src.get_comparison_type() == SETimeSeriesValidationTarget.eComparisonType.EqualToEnum:
        dst.TargetEnum = src.get_target()
    elif src.get_comparison_type() == SETimeSeriesValidationTarget.eComparisonType.NotValidating:
        pass
    else:
        raise ValueError(f"Unknown comparison type: {src.get_comparison_type()}")

    if src.has_error_value():
        dst.Error = src.get_error_value()


def serialize_time_series_validation_target_from_bind(
    src: TimeSeriesValidationTargetData,
    dst: SETimeSeriesValidationTarget
) -> None:
    dst.clear()
    serialize_validation_target_from_bind(src.ValidationTarget, dst)
    dst.set_patient_specific_setting(src.PatientSpecific)
    dst.set_assessment(src.Assessment)

    if src.HasField("TargetValue"):
        dst.set_target_value(src.TargetValue, SETimeSeriesValidationTarget.eEvaluationType(src.EvaluationType))
    elif src.HasField("TargetRange"):
        dst.set_target_range(src.TargetRange.Minimum, src.TargetRange.Maximum, SETimeSeriesValidationTarget.eEvaluationType(src.EvaluationType))
    elif src.HasField("TargetEnum"):
        dst.set_target_enum(src.TargetEnum)
    elif src.WhichOneof('Expected') is None:  # Not validating
        pass
    else:
        raise ValueError(f"Unknown expected field: {src.WhichOneOf('Expected')}")

    if src.ValidationTarget.HasField("Grade"):
        dst.set_error_value(src.Error)  # Note this will set the grade


def serialize_time_series_validation_target_list_to_bind(
    src: List[SETimeSeriesValidationTarget],
    dst: TimeSeriesValidationTargetListData
) -> None:
    for tgt in src:
        serialize_time_series_validation_target_to_bind(tgt, dst.TimeSeriesValidationTarget.add())


def serialize_time_series_validation_target_list_from_bind(
    src: TimeSeriesValidationTargetListData,
    dst: List[SETimeSeriesValidationTarget]
) -> None:
    for tgtData in src.TimeSeriesValidationTarget:
        tgt = SETimeSeriesValidationTarget()
        serialize_time_series_validation_target_from_bind(tgtData, tgt)
        dst.append(tgt)


def serialize_time_series_validation_target_list_to_string(
    src: List[SETimeSeriesValidationTarget],
    fmt: eSerializationFormat
) -> str:
    dst = TimeSeriesValidationTargetListData()
    serialize_time_series_validation_target_list_to_bind(src, dst)
    return json_format.MessageToJson(dst, True, True)


def serialize_time_series_validation_target_list_to_file(
    src: List[SETimeSeriesValidationTarget],
    filename: str
) -> None:
    string = serialize_time_series_validation_target_list_to_string(src, eSerializationFormat.JSON)
    with open(filename, "w") as f:
        f.write(string)


def serialize_time_series_validation_target_list_from_string(
    string: str,
    dst: List[SETimeSeriesValidationTarget],
    fmt: eSerializationFormat
) -> None:
    src = TimeSeriesValidationTargetListData()
    json_format.Parse(string, src)
    serialize_time_series_validation_target_list_from_bind(src, dst)


def serialize_time_series_validation_target_list_from_file(filename: str, dst: List[SETimeSeriesValidationTarget]) -> None:
    with open(filename) as f:
        string = f.read()
    serialize_time_series_validation_target_list_from_string(string, dst, eSerializationFormat.JSON)


def serialize_patient_time_series_validation_to_bind(
    src: SEPatientTimeSeriesValidation,
    dst: PatientTimeSeriesValidationData
) -> None:
    if src.has_patient():
        serialize_patient_to_bind(src.get_patient(), dst.Patient)
    for tgt_dest, tgts in src.get_targets().items():
        serialize_time_series_validation_target_list_to_bind(tgts, dst.TimeSeriesValidationTargetMap[tgt_dest])


def serialize_patient_time_series_validation_to_string(
    src: SEPatientTimeSeriesValidation,
    fmt: eSerializationFormat
) -> str:
    dst = PatientTimeSeriesValidationData()
    serialize_patient_time_series_validation_to_bind(src, dst)
    return json_format.MessageToJson(dst, True, True)


def serialize_patient_time_series_validation_to_file(
    src: SEPatientTimeSeriesValidation,
    filename: str
) -> None:
    string = serialize_patient_time_series_validation_to_string(src, eSerializationFormat.JSON)
    with open(filename, "w") as f:
        f.write(string)


def serialize_patient_time_series_validation_from_bind(
    src: PatientTimeSeriesValidationData,
    dst: SEPatientTimeSeriesValidation
) -> None:
    dst.clear()
    serialize_patient_from_bind(src.Patient, dst.get_patient())
    tgt_map = dst.get_targets()
    for tgt_dest, tgts in src.TimeSeriesValidationTargetMap.items():
        tgt_map[tgt_dest] = list()
        serialize_time_series_validation_target_list_from_bind(tgts, tgt_map[tgt_dest])


def serialize_patient_time_series_validation_from_string(
    string: str,
    dst: SEPatientTimeSeriesValidation,
    fmt: eSerializationFormat
) -> None:
    src = PatientTimeSeriesValidationData()
    json_format.Parse(string, src)
    serialize_patient_time_series_validation_from_bind(src, dst)


def serialize_patient_time_series_validation_from_file(filename: str, dst: SEPatientTimeSeriesValidation) -> None:
    with open(filename) as f:
        string = f.read()
    serialize_patient_time_series_validation_from_string(string, dst, eSerializationFormat.JSON)


def serialize_patient_time_series_validation_list_to_bind(
    src: List[SEPatientTimeSeriesValidation],
    dst: PatientTimeSeriesValidationListData
) -> None:
    for tgt_map in src:
        serialize_patient_time_series_validation_to_bind(tgt_map, dst.PatientTimeSeriesValidation.add())


def serialize_patient_time_series_validation_list_from_bind(
    src: PatientTimeSeriesValidationListData,
    dst: List[SEPatientTimeSeriesValidation]
) -> None:
    for tgtMapData in src.PatientTimeSeriesValidation:
        tgtMap = SEPatientTimeSeriesValidation()
        serialize_patient_time_series_validation_from_bind(tgtMapData, tgtMap)
        dst.append(tgtMap)


def serialize_patient_time_series_validation_list_to_string(
    src: List[SEPatientTimeSeriesValidation],
    fmt: eSerializationFormat
) -> str:
    dst = PatientTimeSeriesValidationListData()
    serialize_patient_time_series_validation_list_to_bind(src, dst)
    return json_format.MessageToJson(dst, True, True)


def serialize_patient_time_series_validation_list_to_file(
    src: List[SEPatientTimeSeriesValidation],
    filename: str
) -> None:
    string = serialize_patient_time_series_validation_list_to_string(src, eSerializationFormat.JSON)
    with open(filename, "w") as f:
        f.write(string)


def serialize_patient_time_series_validation_list_from_string(
    string: str,
    dst: List[SEPatientTimeSeriesValidation],
    fmt: eSerializationFormat
) -> None:
    src = PatientTimeSeriesValidationListData()
    json_format.Parse(string, src)
    serialize_patient_time_series_validation_list_from_bind(src, dst)


def serialize_patient_time_series_validation_list_from_file(
    filename: str,
    dst: List[SEPatientTimeSeriesValidation]
) -> None:
    with open(filename) as f:
        string = f.read()
    serialize_patient_time_series_validation_list_from_string(string, dst, eSerializationFormat.JSON)
