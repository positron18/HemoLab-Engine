#include "hemolab/cardiac_mechanics/HydraulicLoop.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <vector>

using namespace hemolab::cardiac;

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void test_law()
{
    VentricleParameters p;
    Ventricle nonlinear(p);
    p.passive_law = PassiveLaw::MatchedLinear;
    Ventricle linear(p);
    require(nonlinear.evaluate(0, p.reference_volume_mL).pressure_mmHg == 0, "Passive reference volume");
    require(std::abs(nonlinear.evaluate(0, 120).pressure_mmHg - linear.evaluate(0, 120).pressure_mmHg) < 1e-12,
            "Linear chamber pressure at matching volume");
    require(nonlinear.evaluate(0, 135).pressure_mmHg > linear.evaluate(0, 135).pressure_mmHg,
            "Nonlinear increase above matching volume");
    require(std::abs(nonlinear.evaluate(.168, 70).pressure_mmHg - 2.30 * 58) < 1e-12, "End-systolic line");
    for (double t : {0.0, .084, .168, .31, .70, .80}) {
        constexpr double h = 1e-4;
        const double derivative = (nonlinear.evaluate(t, 100 + h).pressure_mmHg -
                                   nonlinear.evaluate(t, 100 - h).pressure_mmHg) / (2 * h);
        require(std::abs(derivative - nonlinear.evaluate(t, 100).derivative_mmHg_per_mL) < 1e-8,
                "Analytic pressure derivative");
    }
    p.cycle_s = .64;
    p.systolic_fraction = .50;
    Ventricle faster(p);
    require(std::abs(faster.evaluate(.16, 95).activation - 1) < 1e-12, "Configurable systole");
    require(std::abs(faster.evaluate(.64 + .16, 95).activation - 1) < 1e-12, "Configurable period");
}

void check_sample(const Sample& s)
{
    require(std::isfinite(s.ventricular_mmHg) && s.volume_mL > 0, "Finite physical chamber state");
    require(std::abs(s.law_error_mmHg) <= 1e-10, "Chamber constitutive residual");
    require(std::abs(s.charge_error_mL) < 1e-7, "Native compliance charge residual");
    require(std::abs(s.continuity_error_mL) < 1e-7, "Ventricular continuity residual");
    require(std::abs(s.inventory_error_mL) < 1e-7, "Global inventory residual");
    require(std::abs(s.hydraulic_work_error_mmHg_mL) < 1e-7, "Discrete hydraulic work residual");
    require(s.inlet_mL_per_s >= -1e-8 && s.outlet_mL_per_s >= -1e-8, "No valve backflow");
    require(s.inlet_conducting || std::abs(s.inlet_mL_per_s) < 1e-8, "Nonconducting inlet");
    require(s.outlet_conducting || std::abs(s.outlet_mL_per_s) < 1e-8, "Nonconducting outlet");
}

struct Beat {
    std::vector<Sample> samples;
    double edv = 0;
    double esv = std::numeric_limits<double>::infinity();
    double sv = 0;
    double peak = 0;
    double mean_venous_pressure = 0;
};

Beat characterize(double dt, const LoopParameters& p = {})
{
    HydraulicLoop loop(dt, p);
    const long beat_steps = std::lround(p.ventricle.cycle_s / dt);
    std::vector<Sample> previous(beat_steps);
    Beat beat;
    bool filling = false;
    bool ejection = false;
    bool isovolumic = false;
    for (long step = 0; step < 40 * beat_steps; ++step) {
        const auto s = loop.step(0);
        check_sample(s);
        if (step >= 38 * beat_steps && step < 39 * beat_steps)
            previous[step % beat_steps] = s;
        if (step < 39 * beat_steps)
            continue;
        const auto& prior = previous[step % beat_steps];
        require(std::abs(s.ventricular_mmHg - prior.ventricular_mmHg) < 1e-3 &&
                std::abs(s.volume_mL - prior.volume_mL) < 1e-3, "Steady periodic pressure and volume");
        beat.edv = std::max(beat.edv, s.volume_mL);
        beat.mean_venous_pressure += s.venous_mmHg / beat_steps;
        beat.esv = std::min(beat.esv, s.volume_mL);
        beat.peak = std::max(beat.peak, s.ventricular_mmHg);
        beat.sv += s.outlet_mL_per_s * dt;
        beat.samples.push_back(s);
        filling = filling || s.inlet_mL_per_s > 0;
        ejection = ejection || s.outlet_mL_per_s > 0;
        isovolumic = isovolumic || (!s.outlet_conducting && !s.inlet_conducting);
    }
    require(filling && ejection && isovolumic, "Valve sequence has filling, ejection and isovolumic phases");
    require(std::abs(beat.sv - (beat.edv - beat.esv)) < 1e-3, "Beat-integrated ejection agrees with volume change");
    return beat;
}

double pressure_rms(const Beat& coarse, const Beat& fine, size_t ratio)
{
    double sum = 0;
    for (size_t j = 0; j < coarse.samples.size(); ++j) {
        const double difference = coarse.samples[j].ventricular_mmHg -
            fine.samples[(j + 1) * ratio - 1].ventricular_mmHg;
        sum += difference * difference;
    }
    return std::sqrt(sum / coarse.samples.size());
}

void test_loading()
{
    HydraulicLoop unshifted(.002, {}, BoundaryPressures{10, 85});
    HydraulicLoop shifted(.002, {}, BoundaryPressures{10, 85});
    for (long k = 1; k <= 800; ++k) {
        const double load = 7 * std::sin(k * .002 * std::numbers::pi);
        const auto a = unshifted.step(0, BoundaryPressures{10, 85});
        const auto b = shifted.step(load, BoundaryPressures{10 + load, 85 + load});
        check_sample(a);
        check_sample(b);
        require(std::abs(b.transmural_mmHg - a.transmural_mmHg) < 1e-8, "Common pressure shift leaves transmural pressure unchanged");
        require(std::abs(b.ventricular_mmHg - a.ventricular_mmHg - load) < 1e-8, "Dynamic external pressure in cavity");
        require(std::abs(b.volume_mL - a.volume_mL) < 1e-8, "Common pressure shift creates no volume");
    }
}

int main()
try {
    test_law();
    test_loading();
    const auto coarse = characterize(.005);
    const auto base = characterize(.002);
    const auto fine = characterize(.001);
    require(pressure_rms(base, fine, 2) < pressure_rms(coarse, fine, 5), "Pressure decreases in RMS error with refinement");

    LoopParameters p;
    p.initial_venous_mmHg += 70 / p.venous_compliance_mL_per_mmHg;
    const auto preload = characterize(.002, p);
    require(preload.edv > base.edv && preload.sv > base.sv, "Increased preload");
    p = {};
    p.systemic_resistance_mmHg_s_per_mL = 1.65;
    const auto afterload = characterize(.002, p);
    require(afterload.peak > base.peak && afterload.sv < base.sv, "Increased afterload");
    p = {};
    p.ventricle.end_systolic_elastance_mmHg_per_mL = 1.35;
    const auto low_contractility = characterize(.002, p);
    require(low_contractility.esv > base.esv && low_contractility.sv < base.sv, "Reduced contractility");
    p = {};
    p.ventricle.passive_curvature_per_mL = .032;
    const auto stiff = characterize(.002, p);
    require(stiff.edv < base.edv && stiff.mean_venous_pressure > base.mean_venous_pressure, "Increased diastolic stiffness");
    p = {};
    p.ventricle.passive_law = PassiveLaw::MatchedLinear;
    characterize(.002, p);
    std::cout << "Native circuit laws, balances, periodicity and perturbations passed.\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
