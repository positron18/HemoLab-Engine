# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

"""
Unit tests for how validation targets are graded (green/yellow/red) and how the numbers in the
validation tables are formatted.

Run from the install bin directory (PyPulse must be importable):
    python -m unittest discover -s ../python/pulse/tests -v
or through the run script:
    run pythontests

Grading rules under test:
  v = x           : GREEN <= good% (10), YELLOW <= fair% (30), RED beyond
  v > x, >=, <, <=: GREEN when the comparison holds. A miss is never green:
                    YELLOW within good% (10) of the threshold, RED beyond
  [min,max]       : (shown as "min <= v <= max") same as the inequalities - GREEN inside (bounds included),
                    YELLOW within good% (10) of the nearest bound, RED beyond
  and             : the worst part grades the row; each sub-value keeps its own color
  or              : the best part grades the row; sub-values keep their own color
  Joined rows list one entry per part, in formula order, in both the Error and Change cells.

Formatting rules under test:
  Values   : 3 significant figures, trailing zeros kept ("5.00"), fixed point from 1e-4 up to
             1e6 ("0.000123", "5600", "999000"), scientific outside that ("1.23e-05",
             "5.17e+06"), |v| < 1e-12 shown as 0, zero follows the row's TableFormatting
  Percents : two decimals with the "%" ("45.11%"), "&lt;0.01%" for a tiny non-zero value,
             "n/a" for NaN, "&infin;%" for infinity

Tests marked "REVIEW" pin down current behavior that we may still want to change; if you change
that behavior, update the test so the change is deliberate.
"""

import logging
import math
import unittest

import numpy as np

from pulse.cdm.utils.math_utils import format_float, format_percent, \
    percent_change, percent_difference, percent_tolerance
from pulse.cdm.validation import SESegmentValidationTarget, SEValidationTarget, \
    SETimeSeriesValidationTarget, eValidationGrade, format_value, generate_grade_span, \
    generate_percentage_span, grade_miss, grade_percentage, grade_range_error, span_class
from pulse.pipelines.validation.segment_validation import evaluate, _canonical_expression

nan = float("nan")
inf = float("inf")

GOOD = eValidationGrade.Good
FAIR = eValidationGrade.Fair
BAD = eValidationGrade.Bad

EMPTY = "&nbsp;"
DASH = "&mdash;"


def g(text: str) -> str:
    return f'<span class="success">{text}</span>'


def y(text: str) -> str:
    return f'<span class="warning">{text}</span>'


def r(text: str) -> str:
    return f'<span class="danger">{text}</span>'


# ---------------------------------------------------------------------------------------------
# Minimal stand-ins for the data request results that evaluate() reads
# ---------------------------------------------------------------------------------------------
class _Segment:
    def __init__(self, value):
        self.values = [value]


class _Results:
    """One header ("X", unitless, so no unit conversion) with a value per segment id."""
    def __init__(self, segments: dict):
        self._segments = segments

    def get_segment(self, seg_id: int):
        return _Segment(self._segments[seg_id]) if seg_id in self._segments else None

    def get_header_index(self, header: str):
        return 0

    def get_headers(self):
        return ["X"]


EVAL_SEGMENT = 99  # The segment being validated; formulas reference others as {0}, {1}, ...


class _Evaluated:
    """What a single evaluate() call produced, in the shape the tests check."""
    def __init__(self, tgt: SESegmentValidationTarget, row: list):
        self.tgt = tgt
        self.row = row
        self.grade = tgt.get_grade()
        if row:
            _, self.expected, self.engine, self.error, self.change, _ = row
        self.expressions = list(tgt._evaluated_expressions.values())


def run_target(formula: str, engine, refs: dict = None, good: float = None, fair: float = None,
               sheets: dict = None, header: str = "X", supplemental: dict = None,
               fmt: str = None) -> _Evaluated:
    tgt = SESegmentValidationTarget()
    tgt.set_header(header)
    tgt.set_comparison_formula(formula)
    if good is not None:
        tgt.set_good_percent_error(good)
    if fair is not None:
        tgt.set_fair_percent_error(fair)
    if fmt is not None:
        tgt.set_table_formatting(fmt)
    segments = dict(refs or {})
    segments[EVAL_SEGMENT] = engine
    referenced = {name: _Results(segs) for name, segs in (sheets or {}).items()}
    row = evaluate(EVAL_SEGMENT, tgt, _Results(segments), supplemental or {}, referenced)
    return _Evaluated(tgt, row)


class _QuietTestCase(unittest.TestCase):
    """evaluate() logs warnings/errors for the bad-input cases on purpose; keep test output clean."""
    @classmethod
    def setUpClass(cls):
        logging.disable(logging.CRITICAL)

    @classmethod
    def tearDownClass(cls):
        logging.disable(logging.NOTSET)

    def check(self, formula, engine, grade, error=EMPTY, change=EMPTY, expected=None, **kwargs):
        """Evaluate one target and check the grade and the Error/Change (and optionally Validation) cells."""
        with self.subTest(formula=formula, engine=engine, **{k: v for k, v in kwargs.items() if k != "sheets"}):
            e = run_target(formula, engine, **kwargs)
            self.assertEqual(grade, e.grade, "grade")
            self.assertEqual(error, e.error, "Percent Error cell")
            self.assertEqual(change, e.change, "Percent Change cell")
            if expected is not None:
                self.assertEqual(expected, e.expected, "Validation cell")
            return e


# =============================================================================================
# Number formatting
# =============================================================================================
class FormatFloatTests(unittest.TestCase):
    """format_float: the Engine Value / expected value text. Default is 3 significant figures."""

    def test_three_significant_figures_keep_trailing_zeros(self):
        cases = [
            (94.3, "94.3"),
            (94.34, "94.3"),
            (94.36, "94.4"),
            (5.0, "5.00"),
            (5.5, "5.50"),
            (0.14, "0.140"),
            (0.1404, "0.140"),
            (4.75, "4.75"),
            (-4.75, "-4.75"),
            (75.2, "75.2"),
            (86.9, "86.9"),
            (432.4, "432"),
            (431.6, "432"),
            (np.float64(96.94), "96.9"),
        ]
        for value, text in cases:
            with self.subTest(value=value):
                self.assertEqual(text, format_float(value))

    def test_whole_hundreds_drop_the_trailing_decimal_point(self):
        # "#.3g" renders 100 as "100." - the trailing "." is stripped
        self.assertEqual("100", format_float(100.0))
        self.assertEqual("430", format_float(430.0))
        self.assertEqual("-200", format_float(-200.0))

    def test_rounding_is_round_half_even_on_the_binary_value(self):
        # Python formatting rounds the binary value, so an exact half rounds to even and most
        # decimal "halves" are not exact. Standard behavior, kept as is.
        self.assertEqual("75.2", format_float(75.25))   # exact half -> even
        self.assertEqual("75.3", format_float(75.35))   # 75.35 is 75.3499999999999943...
        self.assertEqual("75.5", format_float(75.45))   # 75.45 is 75.4500000000000028...
        self.assertEqual("2.67", format_float(2.675))   # 2.675 is 2.67499999999999982...

    def test_large_values_are_fixed_point_below_one_million(self):
        cases = [
            (999.4, "999"),
            (999.5, "1000"),
            (1000.0, "1000"),
            (1234.0, "1230"),
            (1235.0, "1240"),
            (5600.0, "5600"),
            (5649.0, "5650"),
            (-1234.0, "-1230"),
            (23250.0, "23200"),        # glomerular filtration surface area (round half even)
            (50200.0, "50200"),        # extravascular fluid volume
            (123456.0, "123000"),
            (400000.0, "400000"),      # platelet count
            (999400.0, "999000"),      # largest fixed point value: 3 placeholder zeros at most
            (np.float64(5600.0), "5600"),
        ]
        for value, text in cases:
            with self.subTest(value=value):
                self.assertEqual(text, format_float(value))

    def test_very_large_values_use_scientific_notation(self):
        cases = [
            (999600.0, "1.00e+06"),    # rounds up to one million
            (1e6, "1.00e+06"),
            (5172000.0, "5.17e+06"),   # red blood cell count
            (-5172000.0, "-5.17e+06"),
            (1.5e9, "1.50e+09"),
        ]
        for value, text in cases:
            with self.subTest(value=value):
                self.assertEqual(text, format_float(value))

    def test_small_values(self):
        # Fixed point down to 1e-4, scientific below that
        self.assertEqual("0.00123", format_float(0.001234))
        self.assertEqual("0.000123", format_float(0.0001234))
        self.assertEqual("1.23e-05", format_float(0.00001234))
        self.assertEqual("1.00e-12", format_float(1e-12))

    def test_floating_point_noise_is_zero(self):
        # e.g. a leak fraction of 1.41e-14 in the MechanicalVentilator segment tables
        self.assertEqual("0.00", format_float(1.41e-14))
        self.assertEqual("0.00", format_float(-7.68e-14))
        self.assertEqual("0.00", format_float(9.9e-13))
        self.assertEqual("0", format_float(1.41e-14, ".0f"))

    def test_zero(self):
        self.assertEqual("0.00", format_float(0.0))
        self.assertEqual("0.00", format_float(-0.0))   # no negative zero
        self.assertEqual("0.00", format_float(0))

    def test_zero_follows_an_explicit_format(self):
        self.assertEqual("0", format_float(0.0, ".0f"))
        self.assertEqual("0.000", format_float(0.0, ".3f"))
        self.assertEqual("0.0", format_float(-0.0, ".1f"))

    def test_integers_get_three_significant_figures(self):
        # format_float is given an int only by callers that do not check the type first;
        # format_value (below) prints ints as-is instead.
        self.assertEqual("7.00", format_float(7))
        self.assertEqual("430", format_float(430))
        self.assertEqual("5600", format_float(5600))

    def test_non_finite(self):
        self.assertEqual("nan", format_float(nan))
        self.assertEqual("inf", format_float(inf))
        self.assertEqual("-inf", format_float(-inf))
        self.assertEqual("nan", format_float(np.float64("nan")))

    def test_none_is_empty(self):
        self.assertEqual("", format_float(None))

    def test_explicit_formats(self):
        cases = [
            (94.34, ".1f", "94.3"),
            (94.6, ".0f", "95"),
            (94.5, ".0f", "94"),           # round half even
            (5.0, "#.0f", "5"),            # "5." with the trailing point stripped
            (5600.0, ",.0f", "5,600"),
            (1234.5678, ".2f", "1234.57"),
            (0.000123, ".2e", "1.23e-04"),
            (5600.0, ".2e", "5.60e+03"),   # an explicit exponent format is honored
            (0.5, ".0%", "50%"),
            (94.34, "#.3g", "94.3"),
            (94.34, ".4g", "94.34"),
        ]
        for value, fmt, text in cases:
            with self.subTest(value=value, fmt=fmt):
                self.assertEqual(text, format_float(value, fmt))

    def test_empty_or_none_format_is_the_default(self):
        self.assertEqual("94.3", format_float(94.34, ""))
        self.assertEqual("94.3", format_float(94.34, None))


class FormatPercentTests(unittest.TestCase):
    """format_percent: Percent Error / Percent Change cells. Two decimals, including the "%"."""

    def test_two_decimal_places(self):
        cases = [
            (0.2, "0.20%"),
            (-3.12, "-3.12%"),
            (45.108, "45.11%"),
            (45.104, "45.10%"),
            (10.0, "10.00%"),
            (-10.0, "-10.00%"),
            (100.0, "100.00%"),
            (12345.678, "12345.68%"),     # never scientific
            (np.float64(8.3125), "8.31%"),
        ]
        for value, text in cases:
            with self.subTest(value=value):
                self.assertEqual(text, format_percent(value))

    def test_zero(self):
        self.assertEqual("0.00%", format_percent(0.0))
        self.assertEqual("0.00%", format_percent(-0.0))
        self.assertEqual("0.00%", format_percent(0))

    def test_tiny_non_zero_values_are_not_shown_as_zero(self):
        self.assertEqual("&lt;0.01%", format_percent(0.004))
        self.assertEqual("&lt;0.01%", format_percent(1e-6))
        self.assertEqual("&gt;-0.01%", format_percent(-0.004))
        self.assertEqual("&gt;-0.01%", format_percent(-3.02e-06))

    def test_half_cent_rounding(self):
        # 0.005 is stored as 0.005000000000000000104, so it rounds up
        self.assertEqual("0.01%", format_percent(0.005))
        self.assertEqual("-0.01%", format_percent(-0.005))

    def test_non_finite(self):
        self.assertEqual("n/a", format_percent(nan))
        self.assertEqual("&infin;%", format_percent(inf))
        self.assertEqual("-&infin;%", format_percent(-inf))

    def test_none_is_empty(self):
        self.assertEqual("", format_percent(None))


class FormatValueTests(unittest.TestCase):
    """format_value: the Engine Value column (honors the target's TableFormatting)."""

    def _tgt(self, fmt=None):
        t = SEValidationTarget()
        if fmt is not None:
            t.set_table_formatting(fmt)
        return t

    def test_floats_use_the_target_table_formatting(self):
        self.assertEqual("94.3", format_value(94.34, self._tgt()))
        self.assertEqual("94.34", format_value(94.34, self._tgt(".2f")))
        self.assertEqual("5,600", format_value(5600.0, self._tgt(",.0f")))
        self.assertEqual("5600", format_value(5600.0, self._tgt()))

    def test_ints_are_printed_as_is(self):
        self.assertEqual("7", format_value(7, self._tgt()))
        self.assertEqual("5600", format_value(5600, self._tgt()))
        self.assertEqual("5", format_value(np.int64(5), self._tgt()))

    def test_bools_strings_and_none(self):
        self.assertEqual("True", format_value(True, self._tgt()))
        self.assertEqual("False", format_value(False, self._tgt()))
        self.assertEqual("eHeartRhythm.NormalSinus", format_value("eHeartRhythm.NormalSinus", self._tgt()))
        self.assertEqual("", format_value(None, self._tgt()))


class GradeHelperTests(unittest.TestCase):
    """The grading helpers shared by segment and patient (time series) validation."""

    BANDS = [
        (0.0, GOOD), (9.99, GOOD), (10.0, GOOD), (-10.0, GOOD),
        (10.0001, FAIR), (-10.0001, FAIR), (30.0, FAIR), (-30.0, FAIR),
        (30.0001, BAD), (-30.0001, BAD), (1000.0, BAD),
        (nan, BAD), (inf, BAD), (-inf, BAD),
    ]

    def test_equal_to_bands_are_inclusive(self):
        for pct, grade in self.BANDS:
            with self.subTest(pct=pct):
                self.assertEqual(grade, grade_percentage(pct, 10, 30))
                expected_class = {GOOD: '"success"', FAIR: '"warning"', BAD: '"danger"'}[grade]
                self.assertEqual(expected_class, span_class(pct))

    def test_equal_to_custom_bands(self):
        self.assertEqual(GOOD, grade_percentage(2.0, 2, 5))
        self.assertEqual(FAIR, grade_percentage(2.1, 2, 5))
        self.assertEqual(BAD, grade_percentage(5.1, 2, 5))

    def test_a_miss_is_never_good(self):
        for pct, grade in [(0.0, FAIR), (-0.0, FAIR), (5.0, FAIR), (-10.0, FAIR), (10.0, FAIR),
                           (10.0001, BAD), (-50.0, BAD), (nan, BAD), (inf, BAD), (-inf, BAD)]:
            with self.subTest(pct=pct):
                self.assertEqual(grade, grade_miss(pct))
        self.assertEqual(BAD, grade_miss(3.0, 2))
        self.assertEqual(FAIR, grade_miss(15.0, 20))

    def test_range_error(self):
        for pct, grade in [(0.0, GOOD), (-0.0, GOOD), (0.001, FAIR), (-3.1, FAIR), (10.0, FAIR),
                           (-10.0001, BAD), (50.0, BAD), (nan, BAD), (-inf, BAD)]:
            with self.subTest(pct=pct):
                self.assertEqual(grade, grade_range_error(pct))
        self.assertEqual(BAD, grade_range_error(-3.0, 2))

    def test_span_text(self):
        self.assertEqual(g("-3.12%"), generate_percentage_span(-3.1234))
        self.assertEqual(y("15.00%"), generate_percentage_span(15))
        self.assertEqual(r("n/a"), generate_percentage_span(nan))
        self.assertEqual(y("-3.10%"), generate_grade_span(-3.1, FAIR))
        self.assertEqual(g("0.00%"), generate_grade_span(0.0, GOOD))
        self.assertEqual(r("&infin;%"), generate_grade_span(inf, BAD))


class PercentHelperTests(unittest.TestCase):
    """percent_tolerance (Error), percent_change (Change) and percent_difference."""

    def test_percent_tolerance_is_signed_relative_to_expected(self):
        self.assertAlmostEqual(5.0, percent_tolerance(100.0, 105.0, 1e-9))
        self.assertAlmostEqual(-5.0, percent_tolerance(100.0, 95.0, 1e-9))
        # Negative expected: the sign still says above (+) / below (-)
        self.assertAlmostEqual(-6.0, percent_tolerance(-5.0, -5.3, 1e-9))
        self.assertAlmostEqual(20.0, percent_tolerance(-5.0, -4.0, 1e-9))

    def test_percent_tolerance_zero_cases(self):
        self.assertEqual(0.0, percent_tolerance(0.0, 0.0, 1e-9))
        self.assertEqual(inf, percent_tolerance(0.0, 0.5, 1e-9))
        self.assertEqual(-inf, percent_tolerance(0.0, -0.5, 1e-9))
        self.assertEqual(-100.0, percent_tolerance(5.0, 0.0, 1e-9))
        self.assertEqual(100.0, percent_tolerance(-5.0, 0.0, 1e-9))

    def test_percent_tolerance_non_finite(self):
        self.assertTrue(math.isnan(percent_tolerance(100.0, nan, 1e-9, verbose=False)))
        self.assertTrue(math.isnan(percent_tolerance(nan, 100.0, 1e-9, verbose=False)))
        self.assertEqual(0.0, percent_tolerance(nan, nan, 1e-9, verbose=False))

    def test_percent_change_keeps_direction_at_zero(self):
        self.assertAlmostEqual(45.0, percent_change(100.0, 145.0, 1e-9))
        self.assertAlmostEqual(-15.0, percent_change(100.0, 85.0, 1e-9))
        self.assertEqual(inf, percent_change(0.0, 0.5, 1e-9))
        self.assertEqual(-inf, percent_change(0.0, -0.5, 1e-9))
        self.assertEqual(0.0, percent_change(0.0, 0.0, 1e-9))
        self.assertEqual(-100.0, percent_change(5.0, 0.0, 1e-9))

    def test_percent_difference_is_unsigned_and_symmetric(self):
        self.assertAlmostEqual(percent_difference(100.0, 110.0), percent_difference(110.0, 100.0))
        self.assertAlmostEqual(9.5238095, percent_difference(100.0, 110.0), places=5)
        self.assertEqual(200.0, percent_difference(0.0, 5.0))


# =============================================================================================
# Segment validation grading (segment_validation.evaluate)
# =============================================================================================
class GreaterThanTests(_QuietTestCase):

    def test_pass_is_green_and_reports_percent_change(self):
        self.check("{v} > 65", 94.3, GOOD, change=g("45.08%"), expected="v &gt; 65")
        self.check("{v} > 65", 65.1, GOOD, change=g("0.15%"))

    def test_equal_value_is_a_miss_on_strict_greater_than(self):
        self.check("{v} > 65", 65.0, FAIR, error=y("0.00%"))

    def test_miss_within_ten_percent_is_yellow(self):
        self.check("{v} > 65", 64.9, FAIR, error=y("-0.15%"))
        self.check("{v} > 65", 62.0, FAIR, error=y("-4.62%"))

    def test_ten_percent_boundary_is_yellow(self):
        self.check("{v} > 65", 58.5, FAIR, error=y("-10.00%"))

    def test_miss_beyond_ten_percent_is_red(self):
        self.check("{v} > 65", 58.4, BAD, error=r("-10.15%"))
        self.check("{v} > 65", 40.0, BAD, error=r("-38.46%"))
        self.check("{v} > 65", 0.0, BAD, error=r("-100.00%"))

    def test_greater_than_or_equal(self):
        self.check("{v} >= 100", 100.0, GOOD, change=g("0.00%"), expected="v &ge; 100")
        self.check("{v} >= 100", 99.9, FAIR, error=y("-0.10%"))
        self.check("{v} >= 100", 85.0, BAD, error=r("-15.00%"))


class LessThanTests(_QuietTestCase):

    def test_pass_is_green_and_reports_percent_change(self):
        self.check("{v} < {1}", 74.0, GOOD, change=g("-1.60%"), refs={1: 75.2},
                   expected="v &lt; Segment1 (75.2)")

    def test_peep_tab_stroke_volume_case(self):
        # PEEPHemodynamics segment 2 - this was green before the inequality fix
        self.check("{v} < {1}", 75.4, FAIR, error=y("0.27%"), refs={1: 75.2})

    def test_equal_value_is_a_miss_on_strict_less_than(self):
        self.check("{v} < 100", 100.0, FAIR, error=y("0.00%"), expected="v &lt; 100")

    def test_less_than_or_equal(self):
        self.check("{v} <= 100", 100.0, GOOD, change=g("0.00%"), expected="v &le; 100")
        self.check("{v} <= 100", 100.1, FAIR, error=y("0.10%"))

    def test_bands(self):
        self.check("{v} < 100", 110.0, FAIR, error=y("10.00%"))
        self.check("{v} < 100", 110.1, BAD, error=r("10.10%"))

    def test_scaled_reference(self):
        e = self.check("{v} < 1.10*{1}", 73.9, GOOD, change=g("-14.96%"), refs={1: 79.0})
        self.assertEqual("v &lt; 1.10*Segment1 (86.9)", e.expected)
        self.check("{v} < 1.10*{1}", 91.3, BAD, error=r("17.81%"), refs={1: 70.45})

    def test_offset_reference(self):
        e = self.check("{v} > {1} + 1", 6.0, GOOD, change=g("4.35%"), refs={1: 4.75})
        self.assertEqual("v &gt; Segment1 + 1 (5.75)", e.expected)


class InequalityToleranceTests(_QuietTestCase):
    """A row's good-percent value (default 10) is also the yellow band for a missed inequality."""

    def test_default_ten_percent(self):
        self.check("{v} < 100", 103.0, FAIR, error=y("3.00%"))

    def test_row_override_narrows_the_band(self):
        self.check("{v} < 100", 103.0, BAD, error=r("3.00%"), good=2)
        self.check("{v} < 100", 102.0, FAIR, error=y("2.00%"), good=2)

    def test_row_override_widens_the_band(self):
        self.check("{v} < 100", 115.0, FAIR, error=y("15.00%"), good=20)

    def test_fair_percent_does_not_affect_inequalities(self):
        self.check("{v} < 100", 115.0, BAD, error=r("15.00%"), fair=50)


class ThresholdEdgeCaseTests(_QuietTestCase):

    def test_zero_threshold_uses_the_value_not_the_percent_change(self):
        # Before the fix, "{v} > 0" passed for a negative value because the change was +inf
        self.check("{v} > 0", 0.5, GOOD, change=g("&infin;%"))
        self.check("{v} > 0", -0.5, BAD, error=r("-&infin;%"))
        self.check("{v} < 0", -0.5, GOOD, change=g("-&infin;%"))
        self.check("{v} < 0", 0.5, BAD, error=r("&infin;%"))

    def test_zero_threshold_has_no_yellow_band(self):
        # REVIEW: a percent tolerance cannot express "close to 0", so any miss of a 0 threshold
        # is red, however small. An absolute tolerance would be needed to grade these sensibly.
        # No validation row uses a 0 threshold today.
        self.check("{v} > 0", -1e-6, BAD, error=r("-&infin;%"))

    def test_negative_threshold(self):
        self.check("{v} > -5", -4.0, GOOD, change=g("20.00%"))
        self.check("{v} > -5", -5.3, FAIR, error=y("-6.00%"))
        self.check("{v} < -5", -4.0, BAD, error=r("20.00%"))

    def test_near_equal_error_snaps_to_zero(self):
        # A miss by less than the 1e-9 epsilon is shown as 0.00%, but is still a miss (yellow)
        self.check("{v} > 65", 65.0 - 1e-12, FAIR, error=y("0.00%"))

    def test_very_small_miss_is_not_shown_as_zero(self):
        self.check("{v} < 100", 100.001, FAIR, error=y("&lt;0.01%"))
        self.check("{v} > 100", 99.999, FAIR, error=y("&gt;-0.01%"))


class MissingValueTests(_QuietTestCase):

    def test_nan_engine_value_is_red(self):
        self.check("{v} > 65", nan, BAD, error=r("n/a"))
        self.check("{v} < 65", nan, BAD, error=r("n/a"))

    def test_nan_reference_is_not_validated(self):
        e = self.check("{v} > {1}", 70.0, None, error="not validated", refs={1: nan})
        self.assertIsNone(e.expressions[0].grade)

    def test_nan_reference_on_equal_to_is_not_validated(self):
        self.check("{v} = {1}", 70.0, None, error="not validated", refs={1: nan})

    def test_missing_reference_segment_raises(self):
        with self.assertRaises(Exception):
            run_target("{v} > {5}", 70.0, refs={1: 1.0})

    def test_unsupported_formulas_produce_no_row(self):
        self.assertEqual([], run_target("{v} > 1 and {v} < 5 or {v} > 9", 2.0).row)
        self.assertEqual([], run_target("({v} > 1)", 2.0).row)
        self.assertEqual([], run_target("{v} > undefined_name", 2.0).row)


class AndTests(_QuietTestCase):
    """The worst part grades the row; each sub-value keeps its own color, so a passing part's
    margin is green and only a missed part is yellow/red. Error and Change list one entry per
    part, in formula order (&mdash; where a part has none)."""

    def test_inside_the_band(self):
        e = self.check("{v} > 0.9*{1} and {v} < {1}", 91.9, GOOD,
                       change=f'{g("8.28%")} and {g("-2.55%")}', refs={1: 94.3})
        self.assertEqual("v &gt; 0.9*Segment1 (84.9) and v &lt; Segment1 (94.3)", e.expected)
        self.assertEqual("and", e.tgt.get_expression_join())

    def test_peep_tab_cvp_case(self):
        # PEEPHemodynamics segment 3 - this was green before the fix
        e = self.check("{v} > {1} + 1 and {v} < {1} + 5", 5.50, FAIR,
                       error=f'{y("-4.35%")} and {DASH}', change=f'{DASH} and {g("-43.59%")}',
                       refs={1: 4.75})
        # Each expression keeps its own grade for the per-expression HTML cells
        self.assertEqual([FAIR, GOOD], [x.grade for x in e.expressions])

    def test_just_above_the_band(self):
        self.check("{v} > 0.9*{1} and {v} < {1}", 95.0, FAIR,
                   error=f'{DASH} and {y("0.74%")}', change=f'{g("11.94%")} and {DASH}', refs={1: 94.3})

    def test_far_outside_the_band(self):
        self.check("{v} > 0.9*{1} and {v} < {1}", 70.0, BAD,
                   error=f'{r("-17.52%")} and {DASH}', change=f'{DASH} and {g("-25.77%")}', refs={1: 94.3})

    def test_both_parts_failing_takes_the_worst(self):
        # Impossible band (lower > upper) so both parts miss: one by 5%, one by 25%
        self.check("{v} > 105 and {v} < 80", 100.0, BAD,
                   error=f'{y("-4.76%")} and {r("25.00%")}')

    def test_three_parts(self):
        self.check("{v} > 1 and {v} < 10 and {v} = 5", 5.0, GOOD,
                   error=f'{DASH} and {DASH} and {g("0.00%")}',
                   change=f'{g("400.00%")} and {g("-50.00%")} and {DASH}')

    def test_equal_to_and_range_parts(self):
        self.check("{v} = 5 and [4,6]", 6.5, FAIR,
                   error=f'{y("30.00%")} and {y("8.33%")}')


class OrTests(_QuietTestCase):
    """The best part grades the row; sub-values keep their own color."""

    def test_one_branch_passes(self):
        e = self.check("{v} > 90 or {v} < 50", 95.0, GOOD,
                       error=f'{DASH} or {r("90.00%")}', change=f'{g("5.56%")} or {DASH}')
        self.assertEqual("or", e.tgt.get_expression_join())

    def test_both_branches_miss(self):
        self.check("{v} > 90 or {v} < 50", 85.0, FAIR, error=f'{y("-5.56%")} or {r("70.00%")}')
        self.check("{v} > 90 or {v} < 50", 70.0, BAD, error=f'{r("-22.22%")} or {r("40.00%")}')


class EqualToTests(_QuietTestCase):

    def test_bands(self):
        self.check("{v} = 430", 432.0, GOOD, error=g("0.47%"), expected="v = 430")
        self.check("{v} = 430", 473.0, GOOD, error=g("10.00%"))
        self.check("{v} = 430", 480.0, FAIR, error=y("11.63%"))
        self.check("{v} = 430", 559.0, FAIR, error=y("30.00%"))
        self.check("{v} = 430", 600.0, BAD, error=r("39.53%"))
        self.check("{v} = 430", 300.0, BAD, error=r("-30.23%"))

    def test_custom_bands(self):
        self.check("{v} = 100", 101.5, GOOD, error=g("1.50%"), good=2, fair=5)
        self.check("{v} = 100", 103.0, FAIR, error=y("3.00%"), good=2, fair=5)
        self.check("{v} = 100", 106.0, BAD, error=r("6.00%"), good=2, fair=5)

    def test_tiny_error_is_not_shown_as_zero(self):
        self.check("{v} = 100", 100.001, GOOD, error=g("&lt;0.01%"))

    def test_references(self):
        e = self.check("{v} = 0.9*{1}", 50.0, GOOD, error=g("-7.41%"), refs={1: 60.0})
        self.assertEqual("v = 0.9*Segment1 (54.0)", e.expected)
        e = self.check("{v} = {1} - 2", 3.0, GOOD, error=g("0.00%"), refs={1: 5.0})
        self.assertEqual("v = Segment1 - 2 (3.00)", e.expected)

    def test_large_values(self):
        e = self.check("{v} = 5600", 5650.0, GOOD, error=g("0.89%"), expected="v = 5600")
        self.assertEqual("5650", e.engine)

    def test_zero_target(self):
        self.check("{v} = 0", 0.0, GOOD, error=g("0.00%"))
        # REVIEW: any non-zero value against a 0 target is an infinite percent error (red)
        self.check("{v} = 0", 0.001, BAD, error=r("&infin;%"))

    def test_nan_engine_value(self):
        self.check("{v} = 430", nan, BAD, error=r("n/a"))

    def test_booleans(self):
        supplemental = {"Hypoxia": True}
        self.check("{v} = True", None, GOOD, error='<span class="success">Pass</span>',
                   header="Event-Patient-Hypoxia", supplemental=supplemental)
        self.check("{v} = False", None, BAD, error='<span class="danger">Fail</span>',
                   header="Event-Patient-Hypoxia", supplemental=supplemental)

    def test_strings(self):
        # As in the Dehydration urine color targets
        supplemental = {"UrineColor": "DarkYellow"}
        self.check('{v} = "DarkYellow"', None, GOOD, error='<span class="success">Pass</span>',
                   header="Assessment-Urinalysis-UrineColor", supplemental=supplemental)
        self.check("{v} = 'Yellow'", None, BAD, error='<span class="danger">Fail</span>',
                   header="Assessment-Urinalysis-UrineColor", supplemental=supplemental)

    def test_strings_containing_and_or_or(self):
        # "and"/"or" only join expressions as whole words, so these are not split apart
        self.check('{v} = "NormalSinus"', None, GOOD, error='<span class="success">Pass</span>',
                   header="Assessment-Patient-Rhythm", supplemental={"Rhythm": "NormalSinus"})
        self.check('{v} = "Bandage"', None, BAD, error='<span class="danger">Fail</span>',
                   header="Assessment-Patient-Dressing", supplemental={"Dressing": "Gauze"})


class RangeTests(_QuietTestCase):
    """Ranges follow the inequality rule: inside is green, outside is never green."""

    def test_inside_and_on_the_bounds(self):
        self.check("[100,200]", 150.0, GOOD, error=g("0.00%"), expected="100 &le; v &le; 200")
        self.check("[100,200]", 100.0, GOOD, error=g("0.00%"))
        self.check("[100,200]", 200.0, GOOD, error=g("0.00%"))
        self.check("[100, 200]", 150.0, GOOD, error=g("0.00%"), expected="100 &le; v &le; 200")

    def test_just_outside_is_yellow(self):
        # e.g. the PEEPHemodynamics Horowitz index of 96.9 against [100,200], green before this rule
        self.check("[100,200]", 96.9, FAIR, error=y("-3.10%"))
        self.check("[100,200]", 210.0, FAIR, error=y("5.00%"))
        self.check("[100,200]", 200.001, FAIR, error=y("&lt;0.01%"))

    def test_ten_percent_boundary_is_yellow(self):
        self.check("[100,200]", 90.0, FAIR, error=y("-10.00%"))
        self.check("[100,200]", 220.0, FAIR, error=y("10.00%"))

    def test_beyond_ten_percent_is_red(self):
        self.check("[100,200]", 89.9, BAD, error=r("-10.10%"))
        self.check("[100,200]", 85.0, BAD, error=r("-15.00%"))
        self.check("[100,200]", 300.0, BAD, error=r("50.00%"))

    def test_row_good_percent_sets_the_yellow_band(self):
        self.check("[100,200]", 97.0, BAD, error=r("-3.00%"), good=2)
        self.check("[100,200]", 97.0, FAIR, error=y("-3.00%"), good=5)
        self.check("[100,200]", 85.0, BAD, error=r("-15.00%"), fair=50)  # fair% is not used

    def test_negative_range(self):
        self.check("[-10,-5]", -7.0, GOOD, error=g("0.00%"))
        self.check("[-10,-5]", -4.8, FAIR, error=y("4.00%"))
        self.check("[-10,-5]", -12.0, BAD, error=r("-20.00%"))

    def test_zero_bound(self):
        self.check("[0,5]", 0.0, GOOD, error=g("0.00%"))
        # REVIEW: like a 0 threshold, any value below a 0 bound is an infinite percent (red)
        self.check("[0,5]", -0.1, BAD, error=r("-&infin;%"))

    def test_missing_values(self):
        self.check("[100,200]", nan, BAD, error=r("n/a"))
        self.check("[nan,200]", 150.0, None, error="not validated")

    def test_bound_formatting(self):
        self.assertEqual("0.500 &le; v &le; 1000", run_target("[0.5, 1000]", 2.0).expected)
        self.assertEqual("0.5 &le; v &le; 1000.0", run_target("[0.5, 1000]", 2.0, fmt=".1f").expected)

    def test_malformed_ranges_produce_no_row(self):
        self.assertEqual([], run_target("[1,2,3]", 2.0).row)
        self.assertEqual([], run_target("[foo, 2]", 2.0).row)


class RangeReferenceTests(_QuietTestCase):
    """Range bounds can be expressions with segment references, e.g. [{1} + 1, {1} + 5]."""

    def test_offset_bounds(self):
        # The PEEPHemodynamics segment 3 CVP target, written as a range
        self.check("[{1} + 1, {1} + 5]", 5.50, FAIR, error=y("-4.35%"), refs={1: 4.75},
                   expected="Segment1 + 1 (5.75) &le; v &le; Segment1 + 5 (9.75)")
        self.check("[{1} + 1, {1} + 5]", 7.00, GOOD, error=g("0.00%"), refs={1: 4.75})

    def test_scaled_bounds(self):
        self.check("[0.90*{1}, 1.00*{1}]", 91.9, GOOD, error=g("0.00%"), refs={1: 94.3},
                   expected="0.90*Segment1 (84.9) &le; v &le; 1.00*Segment1 (94.3)")
        self.check("[0.90*{1}, 1.00*{1}]", 95.0, FAIR, error=y("0.74%"), refs={1: 94.3})
        self.check("[0.90*{1}, 1.00*{1}]", 70.0, BAD, error=r("-17.52%"), refs={1: 94.3})

    def test_bounds_from_different_segments(self):
        self.check("[{2}, {1}]", 7.0, GOOD, error=g("0.00%"), refs={1: 10.0, 2: 5.0},
                   expected="Segment2 (5.00) &le; v &le; Segment1 (10.0)")
        self.check("[{0}, 100]", 90.0, GOOD, error=g("0.00%"), refs={0: 80.0},
                   expected="Baseline (80.0) &le; v &le; 100")

    def test_other_sheet_bounds(self):
        self.check("[{Mild:1}, 100]", 90.0, GOOD, error=g("0.00%"), sheets={"Mild": {1: 80.0}},
                   expected="Mild Segment1 (80.0) &le; v &le; 100")
        self.check("[{Mild:1}, 100]", 76.0, FAIR, error=y("-5.00%"), sheets={"Mild": {1: 80.0}})

    def test_reversed_bounds_cannot_pass(self):
        # Segment values can put the minimum above the maximum; nothing is inside an empty range
        self.check("[{1}, {2}]", 7.0, BAD, error=r("n/a"), refs={1: 10.0, 2: 5.0})

    def test_table_formatting_applies_to_bound_values(self):
        e = run_target("[{1} + 1, {1} + 5]", 7.0, refs={1: 4.75}, fmt=".1f")
        self.assertEqual("Segment1 + 1 (5.8) &le; v &le; Segment1 + 5 (9.8)", e.expected)

    def test_matches_the_equivalent_and_formula(self):
        # A range grades the same as "> min and < max", except a value exactly on a bound is
        # inside the range but misses the strict inequality
        for engine in [50.0, 80.0, 84.0, 86.0, 90.0, 94.0, 96.0, 105.0, 120.0]:
            with self.subTest(engine=engine):
                as_range = run_target("[0.90*{1}, {1}]", engine, refs={1: 95.0})
                as_and = run_target("{v} > 0.90*{1} and {v} < {1}", engine, refs={1: 95.0})
                self.assertEqual(as_and.grade, as_range.grade)
        self.assertEqual(GOOD, run_target("[0.90*{1}, {1}]", 95.0, refs={1: 95.0}).grade)
        self.assertEqual(FAIR, run_target("{v} > 0.90*{1} and {v} < {1}", 95.0, refs={1: 95.0}).grade)


class ReferenceLabelTests(_QuietTestCase):
    """How {n} references are labeled in the Validation column."""

    def test_baseline_and_healthy_and_numbered_segments(self):
        for ref, label in [(0, "Baseline"), (-1, "Healthy"), (3, "Segment3"), (10, "Segment10"),
                           (20, "Segment20"), (100, "Segment100")]:
            with self.subTest(ref=ref):
                self.assertEqual(f"v &gt; {label} (5.00)",
                                 run_target(f"{{v}} > {{{ref}}}", 6.0, refs={ref: 5.0}).expected)

    def test_other_sheet_references(self):
        for sheet, seg, label in [("Mild", 1, "Mild Segment1"), ("Mild", 0, "Mild Baseline"),
                                  ("Moderate", 10, "Moderate Segment10"), ("Healthy", -1, "Healthy Healthy"),
                                  ("Standard", 2, "Standard Segment2")]:
            with self.subTest(sheet=sheet, seg=seg):
                e = run_target(f"{{v}} > {{{sheet}:{seg}}}", 6.0, sheets={sheet: {seg: 5.0}})
                self.assertEqual(GOOD, e.grade)
                self.assertEqual(f"v &gt; {label} (5.00)", e.expected)


class TargetGradeTests(_QuietTestCase):
    """The row grade (drives the HTML row color and the summary counts) and the row's cells."""

    def test_single_expression_grade_matches_the_expression(self):
        for formula, engine, grade in [("{v} > 65", 94.3, GOOD), ("{v} > 65", 62.0, FAIR),
                                       ("{v} > 65", 40.0, BAD), ("{v} = 430", 480.0, FAIR),
                                       ("[100,200]", 96.9, FAIR)]:
            with self.subTest(formula=formula, engine=engine):
                e = run_target(formula, engine)
                self.assertEqual(grade, e.grade)
                self.assertEqual([grade], [x.grade for x in e.expressions])
                self.assertFalse(e.tgt.has_expression_join())

    def test_inequality_change_and_error_fields(self):
        passed = run_target("{v} > 65", 94.3).expressions[0]
        self.assertIsNone(passed.error)
        self.assertAlmostEqual(45.0769, passed.change, places=3)
        missed = run_target("{v} > 65", 62.0).expressions[0]
        self.assertAlmostEqual(-4.6154, missed.error, places=3)
        self.assertAlmostEqual(-4.6154, missed.change, places=3)

    def test_engine_value_cell(self):
        self.assertEqual("94.3", run_target("{v} > 65", 94.34).engine)
        self.assertEqual("5600", run_target("{v} > 65", 5600.0).engine)
        self.assertEqual("0.00", run_target("{v} < 1", 1.41e-14).engine)
        self.assertEqual("nan", run_target("{v} > 65", nan).engine)

    def test_table_formatting_applies_to_engine_and_expected_values(self):
        e = run_target("{v} > 65", 94.344, fmt=".2f")
        self.assertEqual("94.34", e.engine)
        self.assertEqual("v &gt; 65", e.expected)  # a literal threshold is shown as typed
        e = run_target("{v} < {1}", 5600.0, refs={1: 6000.0}, fmt=",.0f")
        self.assertEqual("5,600", e.engine)
        self.assertEqual("v &lt; Segment1 (6,000)", e.expected)


class BaselineMatchingTests(unittest.TestCase):
    """The HTML summary matches each expression with its baseline evaluation by a canonical form
    that ignores computed values and the old word notation, so older baselines still match."""

    def test_old_and_new_notation_match(self):
        pairs = [
            ("GreaterThan 65", "v &gt; 65"),
            ("GreaterThanEqualTo 100", "v &ge; 100"),
            ("LessThan Segment1 (75.2)", "v &lt; Segment1 (75.4)"),
            ("LessThanEqualTo 100", "v &le; 100"),
            ("EqualTo 430", "v = 430"),
            ("LessThan 1.10*Segment1 (86.9)", "v &lt; 1.10*Segment1 (87.1)"),
            ("GreaterThan Mild Segment1 (5.00)", "v &gt; Mild Segment1 (6.00)"),
            ("[100,200]", "100 &le; v &le; 200"),
            ("[0.500,1000]", "0.500 &le; v &le; 1000"),
        ]
        for old, new in pairs:
            with self.subTest(old=old):
                self.assertEqual(_canonical_expression(old), _canonical_expression(new))

    def test_different_expressions_do_not_match(self):
        self.assertNotEqual(_canonical_expression("v &gt; 65"), _canonical_expression("v &ge; 65"))
        self.assertNotEqual(_canonical_expression("v &lt; Segment1 (5.0)"), _canonical_expression("v &lt; Segment2 (5.0)"))
        self.assertNotEqual(_canonical_expression("100 &le; v &le; 200"), _canonical_expression("100 &le; v &le; 250"))

    def test_range_with_references(self):
        self.assertEqual("Segment1+1&le;v&le;Segment1+5",
                         _canonical_expression("Segment1 + 1 (5.75) &le; v &le; Segment1 + 5 (9.75)"))


# =============================================================================================
# Patient (time series) validation grading
# =============================================================================================
class TimeSeriesGradeTests(unittest.TestCase):
    """SETimeSeriesValidationTarget grades its error when it is set."""

    def _range(self, good=None):
        t = SETimeSeriesValidationTarget()
        t.set_target_range(100.0, 200.0, SETimeSeriesValidationTarget.eEvaluationType.Mean)
        if good is not None:
            t.set_good_percent_error(good)
        return t

    def _value(self):
        t = SETimeSeriesValidationTarget()
        t.set_target_value(100.0, SETimeSeriesValidationTarget.eEvaluationType.Mean)
        return t

    def test_range_follows_the_inequality_rule(self):
        for error, grade in [(0.0, GOOD), (-3.1, FAIR), (5.0, FAIR), (-10.0, FAIR), (10.0, FAIR),
                             (10.1, BAD), (-15.0, BAD), (nan, BAD)]:
            with self.subTest(error=error):
                t = self._range()
                t.set_error_value(error)
                self.assertEqual(grade, t.get_grade())
                self.assertEqual(generate_grade_span(error, grade),
                                 generate_grade_span(t.get_error_value(), t.get_grade()))

    def test_range_uses_the_row_good_percent(self):
        t = self._range(good=2)
        t.set_error_value(-3.0)
        self.assertEqual(BAD, t.get_grade())

    def test_equal_to_value_keeps_the_good_fair_bands(self):
        for error, grade in [(0.0, GOOD), (-10.0, GOOD), (15.0, FAIR), (30.0, FAIR), (35.0, BAD), (nan, BAD)]:
            with self.subTest(error=error):
                t = self._value()
                t.set_error_value(error)
                self.assertEqual(grade, t.get_grade())

    def test_enum_mismatch_is_bad(self):
        t = SETimeSeriesValidationTarget()
        t.set_target_enum("NormalSinus")
        t.set_error_value(0.0)
        self.assertEqual(GOOD, t.get_grade())
        t.set_error_value(nan)  # a mismatch is recorded as a NaN error
        self.assertEqual(BAD, t.get_grade())


if __name__ == "__main__":
    unittest.main()
