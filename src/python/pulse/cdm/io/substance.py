# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

from pulse.cdm.bind.Substance_pb2 import (SubstanceAerosolData, SubstanceAerosolizationData,
                                          SubstanceConcentrationData, SubstanceFractionData)

from pulse.cdm.io.properties import serialize_histogram_fraction_vs_length_to_bind, \
    serialize_histogram_fraction_vs_length_from_bind
from pulse.cdm.io.scalars import serialize_scalar_0to1_to_bind, serialize_scalar_0to1_from_bind, \
    serialize_scalar_negative1to1_to_bind, serialize_scalar_negative1to1_from_bind, \
    serialize_scalar_mass_per_volume_to_bind, serialize_scalar_mass_per_volume_from_bind
from pulse.cdm.substance import (SESubstanceAerosol, SESubstanceAerosolization,
                                 SESubstanceConcentration, SESubstanceFraction)


def serialize_substance_fraction_to_bind(src: SESubstanceFraction) -> SubstanceFractionData:
    dst = SubstanceFractionData()
    serialize_substance_fraction_to_bind(src, dst)
    return dst


def serialize_substance_fraction_to_bind(src: SESubstanceFraction, dst: SubstanceFractionData):
    dst.Name = src.get_substance()
    serialize_scalar_0to1_to_bind(src.get_fraction_amount(), dst.Amount)


def serialize_substance_fraction_from_bind(src: SubstanceFractionData, dst: SESubstanceFraction):
    if src.HasField("Amount"):
        serialize_scalar_0to1_from_bind(src.Amount, dst.get_fraction_amount())


def serialize_substance_aerosol_to_bind(src: SESubstanceAerosol) -> SubstanceAerosolData:
    dst = SubstanceAerosolData()
    serialize_substance_aerosol_to_bind(src, dst)
    return dst


def serialize_substance_concentration_to_bind(src: SESubstanceConcentration, dst: SubstanceConcentrationData | None = None) -> SubstanceConcentrationData:
    if dst is None:
        dst = SubstanceConcentrationData()
    dst.Name = src.get_substance()
    serialize_scalar_mass_per_volume_to_bind(src.get_concentration(), dst.Concentration)
    return dst


def serialize_substance_concentration_from_bind(src: SubstanceConcentrationData, dst: SESubstanceConcentration):
    if src.HasField("Concentration"):
        serialize_scalar_mass_per_volume_from_bind(src.Concentration, dst.get_concentration())


def serialize_substance_aerosol_to_bind(src: SESubstanceAerosol, dst: SubstanceAerosolData | None = None) -> SubstanceAerosolData:
    if dst is None:
        dst = SubstanceAerosolData()
    dst.Name = src.get_substance()
    serialize_substance_aerosolization_to_bind(src._aerosolization, dst.Aerosolization)
    if src.has_concentration():
        serialize_scalar_mass_per_volume_to_bind(src.get_concentration(), dst.Concentration)
    return dst


def serialize_substance_aerosol_from_bind(src: SubstanceAerosolData, dst: SESubstanceAerosol):
    dst.set_substance(src.Name)
    if src.HasField("Aerosolization"):
        serialize_substance_aerosolization_from_bind(src.Aerosolization, dst._aerosolization)
    if src.HasField("Concentration"):
        serialize_scalar_mass_per_volume_from_bind(src.Concentration, dst.get_concentration())


def serialize_substance_aerosolization_to_bind(src: SESubstanceAerosolization, dst: SubstanceAerosolizationData | None = None) -> SubstanceAerosolizationData:
    if dst is None:
        dst = SubstanceAerosolizationData()
    serialize_scalar_negative1to1_to_bind(src.get_bronchiole_modifier(), dst.BronchioleModifier)
    serialize_scalar_0to1_to_bind(src.get_inflammation_coefficient(), dst.InflammationCoefficient)
    serialize_histogram_fraction_vs_length_to_bind(src.get_particulate_size_distribution(), dst.ParticulateSizeDistribution)
    return dst


def serialize_substance_aerosolization_from_bind(src: SubstanceAerosolizationData, dst: SESubstanceAerosolization):
    if src.HasField("BronchioleModifier"):
        serialize_scalar_negative1to1_from_bind(src.BronchioleModifier, dst.get_bronchiole_modifier())
    if src.HasField("InflammationCoefficient"):
        serialize_scalar_0to1_from_bind(src.InflammationCoefficient, dst.get_inflammation_coefficient())
    if src.HasField("ParticulateSizeDistribution"):
        serialize_histogram_fraction_vs_length_from_bind(src.ParticulateSizeDistribution, dst.get_particulate_size_distribution())
