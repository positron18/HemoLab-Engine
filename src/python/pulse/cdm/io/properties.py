# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

from typing import List

from pulse.cdm.properties import SEFunction, SEHistogram, SEHistogramFractionVsLength
from pulse.cdm.bind.Properties_pb2 import DoubleArrayData, FunctionData, HistogramData, HistogramFractionVsLengthData


def serialize_double_array_to_bind(src: List[float], dst: DoubleArrayData):
    for v in src:
        dst.Value.append(v)


def serialize_double_array_from_bind(src: DoubleArrayData, dst: List[float]):
    for val in src.Value:
        dst.append(val)


def serialize_function_to_bind(src: SEFunction, dst: FunctionData):
    serialize_double_array_to_bind(src.get_dependent(), dst.Dependent)
    serialize_double_array_to_bind(src.get_independent(), dst.Independent)
    dst.DependentUnit = src.get_dependent_unit()
    dst.IndependentUnit = src.get_independent_unit()


def serialize_function_from_bind(src: FunctionData, dst: SEFunction):
    dst.clear()
    serialize_double_array_from_bind(src.Dependent, dst.get_dependent())
    serialize_double_array_from_bind(src.Independent, dst.get_independent())
    dst.set_dependent_unit(src.DependentUnit)
    dst.set_independent_unit(src.IndependentUnit)


def serialize_histogram_to_bind(src: SEHistogram, dst: HistogramData):
    serialize_function_to_bind(src, dst.Histogram)


def serialize_histogram_from_bind(src: HistogramData, dst: SEHistogram):
    serialize_function_from_bind(src.Histogram, dst)


def serialize_histogram_fraction_vs_length_to_bind(src: SEHistogramFractionVsLength, dst: HistogramFractionVsLengthData):
    serialize_histogram_to_bind(src, dst.HistogramFractionVsLength)


def serialize_histogram_fraction_vs_length_from_bind(src: HistogramFractionVsLengthData, dst: SEHistogramFractionVsLength):
    serialize_histogram_from_bind(src.HistogramFractionVsLength, dst)
