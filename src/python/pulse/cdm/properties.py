# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

from pulse.cdm.scalars import LengthUnit

class SEFunction:
    __slots__ = ["_dependent", "_independent", "_dependent_unit", "_independent_unit"]

    def __init__(self):
        self._dependent = []
        self._independent = []
        self._dependent_unit = ""
        self._independent_unit = ""

    def clear(self):
        self.__init__()

    def is_valid(self) -> bool:
        if len(self._dependent) == 0 and len(self._independent) == 0:
            return False

        if len(self._dependent) != len(self._independent):
            return False

        return True

    def get_dependent(self):
        return self._dependent

    def get_independent(self):
        return self._independent

    def get_dependent_unit(self):
        return self._dependent_unit

    def set_dependent_unit(self, unit: str):
        self._dependent_unit = unit

    def get_independent_unit(self):
        return self._independent_unit

    def set_independent_unit(self, unit: str):
        self._independent_unit = unit


class SEHistogram(SEFunction):

    def __init__(self):
        super().__init__()

    def clear(self):
        self.__init__()

    def is_valid(self) -> bool:
        if len(self._dependent) == 0 and len(self._independent) == 0:
            return False

        if len(self._dependent)+1 != len(self._independent):
            return False

        return True


class SEHistogramFractionVsLength(SEHistogram):

    def __init__(self):
        super().__init__()

    def clear(self):
        self.__init__()

    def get_fraction(self):
        return self._dependent

    def get_length(self):
        return self._independent

    def set_values(self, fractions: list, lengths: list, length_unit: LengthUnit):

        self._dependent = fractions
        self._independent = lengths
        self._independent_unit = length_unit.get_string()

    def set_length_unit(self, unit: str):
        self._independent_unit = unit

    def get_length_unit(self) -> str:
        return self._independent_unit
