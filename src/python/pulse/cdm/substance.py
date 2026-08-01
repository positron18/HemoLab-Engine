# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

from pulse.cdm.properties import SEHistogramFractionVsLength
from pulse.cdm.scalars import SEScalar0To1, SEScalarMassPerVolume, SEScalarNegative1To1


class SESubstanceFraction:
    __slots__ = ["_substance", "_fraction_amount"]

    def __init__(self):
        self._substance = None
        self._fraction_amount = None

    def clear(self):
        self._substance = None
        if self._fraction_amount is not None: self._fraction_amount.invalidate()

    def get_substance(self):
        return self._substance

    def set_substance(self, s: str):
        self._substance = s

    def has_fraction_amount(self):
        return False if self._fraction_amount is None else self._fraction_amount.is_valid()

    def get_fraction_amount(self):
        if self._fraction_amount is None:
            self._fraction_amount = SEScalar0To1()
        return self._fraction_amount


class SESubstanceConcentration:
    __slots__ = ["_substance", "_concentration"]

    def __init__(self):
        self._substance = None
        self._concentration = None

    def clear(self):
        self._substance = None
        if self._concentration is not None:
            self._concentration.invalidate()

    def get_substance(self):
        return self._substance

    def set_substance(self, s: str):
        self._substance = s

    def has_concentration(self):
        return False if self._concentration is None else self._concentration.is_valid()

    def get_concentration(self):
        if self._concentration is None:
            self._concentration = SEScalarMassPerVolume()
        return self._concentration


class SESubstanceAerosolization:
    __slots__ = ["_bronchiole_modifier", "_inflammation_coefficient", "_particulate_size_distribution"]

    def __init__(self):
        self._bronchiole_modifier = None
        self._inflammation_coefficient = None
        self._particulate_size_distribution = None

    def clear(self):
        if self._bronchiole_modifier is not None:
            self._bronchiole_modifier.invalidate()
        if self._inflammation_coefficient is not None:
            self._inflammation_coefficient.invalidate()
        if self._particulate_size_distribution is not None:
            self._particulate_size_distribution.invalidate()

    def has_bronchiole_modifier(self):
        return False if self._bronchiole_modifier is None else self._bronchiole_modifier.is_valid()

    def get_bronchiole_modifier(self):
        if self._bronchiole_modifier is None:
            self._bronchiole_modifier = SEScalarNegative1To1()
        return self._bronchiole_modifier

    def has_inflammation_coefficient(self):
        return False if self._inflammation_coefficient is None else self._inflammation_coefficient.is_valid()

    def get_inflammation_coefficient(self):
        if self._inflammation_coefficient is None:
            self._inflammation_coefficient = SEScalar0To1()
        return self._inflammation_coefficient

    def has_particulate_size_distribution(self):
        return False if self._particulate_size_distribution is None else self._particulate_size_distribution.is_valid()

    def get_particulate_size_distribution(self):
        if self._particulate_size_distribution is None:
            self._particulate_size_distribution = SEHistogramFractionVsLength()
        return self._particulate_size_distribution


class SESubstanceAerosol:
    __slots__ = ["_aerosolization", "_concentration"]

    def __init__(self):
        self._aerosolization = SESubstanceAerosolization()
        self._concentration = SESubstanceConcentration()

    def clear(self):
        self._aerosolization.clear()
        self._concentration.clear()

    # Multiple inheritance by encapsulation/composition

    def get_substance(self):
        return self._concentration.get_substance()

    def set_substance(self, s: str):
        self._concentration.set_substance(s)

    def has_concentration(self):
        return self._concentration.has_concentration()

    def get_concentration(self):
        return self._concentration.get_concentration()

    def has_bronchiole_modifier(self):
        return self._aerosolization.has_bronchiole_modifier()

    def get_bronchiole_modifier(self):
        return self._aerosolization.get_bronchiole_modifier()

    def has_inflammation_coefficient(self):
        return self._aerosolization.has_inflammation_coefficient()

    def get_inflammation_coefficient(self):
        return self._aerosolization.get_inflammation_coefficient()

    def has_particulate_size_distribution(self):
        return self._aerosolization.has_particulate_size_distribution()

    def get_particulate_size_distribution(self):
        return self._aerosolization.get_particulate_size_distribution()