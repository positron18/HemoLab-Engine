#pragma once

namespace hemolab::cardiac {

enum class PassiveLaw { Exponential, MatchedLinear };

struct VentricleParameters {
    double reference_volume_mL = 12.0;
    double end_systolic_elastance_mmHg_per_mL = 2.30;
    double passive_scale_mmHg = 0.70;
    double passive_curvature_per_mL = 0.025;
    double cycle_s = 0.80;
    double systolic_fraction = 0.42;
    double linear_match_volume_mL = 120.0;
    PassiveLaw passive_law = PassiveLaw::Exponential;
    double peak_fraction = 0.50;
    double activation_onset_fraction = 0.0;
};

[[nodiscard]] inline VentricleParameters default_lv_parameters()
{
    return {};
}

// Provisional RV-specific parameters reflecting lower systolic elastance, higher diastolic
// compliance, larger unstressed volume, slightly delayed onset, earlier peak and broader ejection.
[[nodiscard]] inline VentricleParameters default_rv_parameters()
{
    VentricleParameters rv;
    rv.reference_volume_mL = 20.0;
    rv.end_systolic_elastance_mmHg_per_mL = 0.60;
    rv.passive_scale_mmHg = 0.45;
    rv.passive_curvature_per_mL = 0.018;
    rv.cycle_s = 0.80;
    rv.systolic_fraction = 0.48;
    rv.linear_match_volume_mL = 130.0;
    rv.passive_law = PassiveLaw::Exponential;
    rv.peak_fraction = 0.40;
    rv.activation_onset_fraction = 0.015;
    return rv;
}

struct ChamberLaw {
    double pressure_mmHg;
    double passive_mmHg;
    double derivative_mmHg_per_mL;
    double activation;
    double phase;
};

class Ventricle {
public:
    explicit Ventricle(VentricleParameters parameters = {});
    [[nodiscard]] ChamberLaw evaluate(double time_s, double volume_mL) const;
    [[nodiscard]] ChamberLaw evaluate_phase(double phase, double volume_mL, double inotropy_gain = 1.0,
                                           double activation_scale = 1.0) const;
    [[nodiscard]] double reference_volume_mL() const { return parameters_.reference_volume_mL; }

private:
    VentricleParameters parameters_;
    double linear_stiffness_;
};

} // namespace hemolab::cardiac
