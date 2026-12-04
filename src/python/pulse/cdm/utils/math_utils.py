# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import logging
import numpy as np


_pulse_logger = logging.getLogger('pulse')


# Magnitudes below this are solver noise (e.g. a leak fraction of 1.41e-14) and are shown as 0
FORMAT_ZERO_THRESHOLD = 1e-12
# Magnitudes at or above this (after rounding to 3 significant figures) use scientific notation
FORMAT_SCIENTIFIC_THRESHOLD = 1e6


def format_float(f: float, fmt: str = "") -> str:
    """
    Format a value for a validation table.

    The default is 3 significant figures, keeping trailing zeros ("5.00", "0.140").
    Fixed point is used from 1e-4 up to (not including) 1e6, so at most 3 placeholder zeros
    are ever shown ("0.000123", "999000"); outside that, scientific ("1.23e-05", "5.17e+06").
    Magnitudes below FORMAT_ZERO_THRESHOLD are treated as 0, which also follows fmt.
    A trailing decimal point is dropped ("100." -> "100").
    """
    if f is None:
        return ""
    #  https://docs.python.org/3/library/string.html#formatspec
    if np.isnan(f) or np.isinf(f):
        return f"{float(f)}"
    if abs(f) < FORMAT_ZERO_THRESHOLD:
        f = 0.0  # Also removes negative zero

    if fmt is None or len(fmt) == 0:
        s = f"{f:#.3g}"
        if "e+" in s and abs(float(s)) < FORMAT_SCIENTIFIC_THRESHOLD:
            # Rounded to 3 significant figures, but printed without an exponent ("5.60e+03" -> "5600")
            s = f"{float(s):.0f}"
    else:
        s = f"{f:{fmt}}"

    if s[-1] == '.':
        s = s[0:-1]
    return s


def format_percent(p: float) -> str:
    """
    Format a percentage for a validation table, including the "%" sign.

    Fixed to the hundredths place ("45.11%", "12345.68%", never scientific). A non-zero value
    that would round to 0.00 is shown as "&lt;0.01%" (or "&gt;-0.01%") so a real, tiny miss
    does not read as an exact match. NaN is "n/a" (nothing to compare) and infinity is
    "&infin;%" (e.g. any difference from a 0 target). Entities are used so the text is
    safe in both the markdown (doxygen) and HTML tables.
    """
    if p is None:
        return ""
    if np.isnan(p):
        return "n/a"
    if np.isinf(p):
        return "&infin;%" if p > 0 else "-&infin;%"
    s = f"{p:.2f}"
    if s in ("0.00", "-0.00"):
        if p == 0:
            return "0.00%"
        return "&lt;0.01%" if p > 0 else "&gt;-0.01%"
    return f"{s}%"


def percent_tolerance(expected: float, calculated: float, epsilon: float, verbose: bool = True):
    # Check for 'invalid' numbers
    if np.isnan(expected) or np.isnan(calculated) or np.isinf(expected) or np.isinf(calculated):
        if verbose:
            _pulse_logger.warning(f"While finding percent tolerance from values "
                                  f"'expected' = {expected} and 'calculated' = {calculated}, "
                                  f"invalid values (NaN or Infinity) were found. Unexpected results may occur.")
        if (np.isnan(expected) and np.isnan(calculated)) or (np.isinf(expected) and np.isinf(calculated)):
            return 0.0
        return np.nan

    # Special cases
    if expected == 0.0 and calculated == 0.0:
        return 0.0
    elif expected == 0.0 or calculated == 0.0:
        if abs(expected + calculated) < epsilon:
            return 0.0
        if expected == 0.0:
            # No finite percentage of zero reaches a non-zero value; keep the direction.
            return float('inf') if calculated > 0.0 else float('-inf')
        # calculated == 0.0: the engine collapsed to zero, so it is 100% away from expected,
        # BELOW a positive target and ABOVE a negative one. Same convention as percent_change.
        return -100.0 if expected > 0.0 else 100.0
    else:
        # Signed: negative when the calculated value is BELOW expected, positive when above.
        # The denominator is abs(expected) so the sign reflects the direction of the error and
        # not the sign of the expected value (e.g. pressures with negative targets).
        return (calculated - expected) / abs(expected) * 100.0


def percent_difference(expected: float, calculated: float, epsilon: float = 1e-10, verbose: bool = True):
    # Check for 'invalid' numbers
    if np.isnan(expected) or np.isnan(calculated) or np.isinf(expected) or np.isinf(calculated):
        if verbose:
            _pulse_logger.warning(f"While finding percent difference from values "
                                  f"'expected' = {expected} and 'calculated' = {calculated}, "
                                  f"invalid values (NaN or Infinity) were found. Unexpected results may occur.")
        if (np.isnan(expected) and np.isnan(calculated)) or (np.isinf(expected) and np.isinf(calculated)):
            return 0.0
        return np.nan

    # Special cases
    if expected == 0.0 and calculated == 0.0:
        return 0.0
    elif expected == 0.0 or calculated == 0.0:
        if abs(expected + calculated) < epsilon:
            return 0.0
        else:
            return 200.0
    else:
        difference = calculated - expected
        average = (calculated + expected) / 2.0

        if average == 0.0:
            return float('inf')

        return abs(difference / average) * 100.0


def percent_change(expected: float, calculated: float, epsilon: float, verbose: bool = True):
    # Check for 'invalid' numbers
    if np.isnan(expected) or np.isnan(calculated) or np.isinf(expected) or np.isinf(calculated):
        if verbose:
            _pulse_logger.warning(f"While finding percent change from values "
                                  f"'expected' = {expected} and 'calculated' = {calculated}, "
                                  f"invalid values (NaN or Infinity) were found. Unexpected results may occur.")
        if (np.isnan(expected) and np.isnan(calculated)) or (np.isinf(expected) and np.isinf(calculated)):
            return 0.0
        return np.nan

    # Special cases
    if expected == 0.0 and calculated == 0.0:
        return 0.0
    elif expected == 0.0 or calculated == 0.0:
        if abs(expected + calculated) < epsilon:
            return 0.0
        elif expected == 0.0:
            # Keep the direction, as percent_tolerance does: a drop below 0 is -inf, not +inf.
            return float('inf') if calculated > 0.0 else float('-inf')

    return (calculated - expected) / abs(expected) * 100.0
