#include "Ventricle.h"

#include <cmath>
#include <numbers>
#include <stdexcept>

namespace hemolab::cardiac {

Ventricle::Ventricle(VentricleParameters parameters) : parameters_(parameters)
{
    const auto& p = parameters_;
    if (!std::isfinite(p.reference_volume_mL) || p.reference_volume_mL < 0 ||
        !std::isfinite(p.end_systolic_elastance_mmHg_per_mL) || p.end_systolic_elastance_mmHg_per_mL <= 0 ||
        !std::isfinite(p.passive_scale_mmHg) || p.passive_scale_mmHg <= 0 ||
        !std::isfinite(p.passive_curvature_per_mL) || p.passive_curvature_per_mL <= 0 ||
        !std::isfinite(p.cycle_s) || p.cycle_s <= 0 ||
        !std::isfinite(p.systolic_fraction) || p.systolic_fraction <= 0 || p.systolic_fraction >= 1 ||
        !std::isfinite(p.linear_match_volume_mL) || p.linear_match_volume_mL <= p.reference_volume_mL ||
        !std::isfinite(p.peak_fraction) || p.peak_fraction <= 0 || p.peak_fraction >= 1 ||
        !std::isfinite(p.activation_onset_fraction) || p.activation_onset_fraction < 0 ||
        p.activation_onset_fraction + p.systolic_fraction >= 1.0)
        throw std::invalid_argument("Invalid ventricular parameters");

    const double match = p.linear_match_volume_mL - p.reference_volume_mL;
    linear_stiffness_ = p.passive_scale_mmHg * std::expm1(p.passive_curvature_per_mL * match) / match;
    if (!std::isfinite(linear_stiffness_))
        throw std::invalid_argument("Passive matching pressure overflows");
}

ChamberLaw Ventricle::evaluate(double time_s, double volume_mL) const
{
    if (!std::isfinite(time_s) || time_s < 0)
        throw std::domain_error("Invalid ventricular time");
    return evaluate_phase(std::fmod(time_s, parameters_.cycle_s) / parameters_.cycle_s, volume_mL);
}

ChamberLaw Ventricle::evaluate_phase(double phase, double volume_mL, double inotropy_gain,
                                   double activation_scale) const
{
    if (!std::isfinite(phase) || phase < 0 || phase > 1 || !std::isfinite(volume_mL) || volume_mL <= 0 ||
        !std::isfinite(inotropy_gain) || inotropy_gain <= 0 ||
        !std::isfinite(activation_scale) || activation_scale < 0 || activation_scale > 1)
        throw std::domain_error("Invalid ventricular phase, volume or inotropy gain");
    const auto& p = parameters_;
    double activation = 0.0;
    if (p.activation_onset_fraction == 0.0 && p.peak_fraction == 0.5) {
        // Exact Phase 2A/2B formula preserved when using symmetric unshifted activation.
        activation = phase < p.systolic_fraction
            ? 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * phase / p.systolic_fraction))
            : 0.0;
    } else {
        double shifted = phase - p.activation_onset_fraction;
        if (shifted < 0.0)
            shifted += 1.0;
        if (shifted < p.systolic_fraction) {
            const double rise = p.peak_fraction * p.systolic_fraction;
            if (shifted < rise) {
                activation = 0.5 * (1.0 - std::cos(std::numbers::pi * shifted / rise));
            } else {
                const double fall = (1.0 - p.peak_fraction) * p.systolic_fraction;
                activation = 0.5 * (1.0 + std::cos(std::numbers::pi * (shifted - rise) / fall));
            }
        }
    }
    activation *= activation_scale;
    const double x = volume_mL - p.reference_volume_mL;
    double passive = linear_stiffness_ * x;
    double derivative = linear_stiffness_;
    if (p.passive_law == PassiveLaw::Exponential) {
        passive = p.passive_scale_mmHg * std::expm1(p.passive_curvature_per_mL * x);
        derivative = p.passive_scale_mmHg * p.passive_curvature_per_mL *
                     std::exp(p.passive_curvature_per_mL * x);
    }
    const double end_systolic_elastance = inotropy_gain * p.end_systolic_elastance_mmHg_per_mL;
    const double stiffness = activation * end_systolic_elastance +
                             (1.0 - activation) * derivative;
    const double pressure = activation * end_systolic_elastance * x +
                            (1.0 - activation) * passive;
    if (!std::isfinite(pressure) || !std::isfinite(passive) || !std::isfinite(stiffness) || stiffness <= 0)
        throw std::domain_error("Ventricular pressure law exceeded its finite domain");

    return {pressure, passive, stiffness, activation, phase};
}

} // namespace hemolab::cardiac
