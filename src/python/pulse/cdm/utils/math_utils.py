# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import logging
import numpy as np


_pulse_logger = logging.getLogger('pulse')


def format_float(f: float, fmt: str = "") -> str:
    if f is None:
        return ""
    abs_p = abs(f)
    #  https://docs.python.org/2/library/string.html#formatstrings
    #  https://stackoverflow.com/questions/15238120/keep-trailing-zeroes-in-python

    if abs_p == 0:
        s = "0.00"
    elif fmt is None or len(fmt) == 0:
        s = f"{f:#.3g}"
    else:
        s = f"{f:{fmt}}"

    if s[-1] == '.':
        s = s[0:-1]
    return s


def format_percent(p: float) -> str:
    """
    Format a percentage for a validation table: fixed to the hundredths place.

    Unlike format_float's 3-significant-figure default, this keeps a negligible error
    readable as "0.00" rather than "-3.02e-06", and keeps a large one as "1234.50"
    rather than "1.23e+03". NaN/Infinity are passed through so a failed comparison
    stays visibly distinct from a passing one.
    """
    if p is None:
        return ""
    if np.isnan(p) or np.isinf(p):
        return f"{p}"
    s = f"{p:.2f}"
    # A tiny negative error rounds to "-0.00"; there is no negative zero percent.
    return "0.00" if s == "-0.00" else s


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
            return float('inf')

    return (calculated - expected) / abs(expected) * 100.0
