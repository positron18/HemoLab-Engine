#include "BiventricularInterdependence.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace hemolab::cardiac {
namespace {

void validate_septum(const SeptumParameters& s)
{
    if (!std::isfinite(s.end_systolic_elastance_mmHg_per_mL) || s.end_systolic_elastance_mmHg_per_mL <= 0.0 ||
        !std::isfinite(s.dead_volume_mL) || s.dead_volume_mL < 0.0 ||
        !std::isfinite(s.reference_volume_mL) || s.reference_volume_mL < 0.0 ||
        !std::isfinite(s.passive_scale_mmHg) || s.passive_scale_mmHg <= 0.0 ||
        !std::isfinite(s.passive_curvature_per_mL) || s.passive_curvature_per_mL <= 0.0)
        throw std::invalid_argument("Invalid septal mechanics parameters.");
}

void validate_pericardium(const PericardiumParameters& p)
{
    if (!std::isfinite(p.reference_volume_mL) || p.reference_volume_mL < 0.0 ||
        !std::isfinite(p.pressure_scale_mmHg) || p.pressure_scale_mmHg <= 0.0 ||
        !std::isfinite(p.stiffness_per_mL) || p.stiffness_per_mL <= 0.0)
        throw std::invalid_argument("Invalid pericardial parameters.");
}

} // namespace

BiventricularMechanics::BiventricularMechanics(VentricleParameters lv_free_wall,
                                               VentricleParameters rv_free_wall,
                                               CouplingMode mode,
                                               SeptumParameters septum,
                                               PericardiumParameters pericardium)
    : lv_free_wall_(lv_free_wall),
      rv_free_wall_(rv_free_wall),
      mode_(mode),
      septum_(septum),
      pericardium_(pericardium)
{
    validate_septum(septum_);
    validate_pericardium(pericardium_);
}

void BiventricularMechanics::set_lv_parameters(VentricleParameters lv)
{
    lv_free_wall_ = Ventricle(lv);
}

void BiventricularMechanics::set_rv_parameters(VentricleParameters rv)
{
    rv_free_wall_ = Ventricle(rv);
}

void BiventricularMechanics::set_septum_parameters(SeptumParameters septum)
{
    validate_septum(septum);
    septum_ = septum;
}

void BiventricularMechanics::set_pericardium_parameters(PericardiumParameters pericardium)
{
    validate_pericardium(pericardium);
    pericardium_ = pericardium;
}

BiventricularMechanics::WallState BiventricularMechanics::evaluate_septum(
    double activation, double inotropy_gain, double v_spt_mL) const
{
    const auto& s = septum_;
    const double x_d = v_spt_mL - s.dead_volume_mL;
    const double x_0 = v_spt_mL - s.reference_volume_mL;
    const double abs_x0 = std::abs(x_0);
    const double sign = x_0 >= 0.0 ? 1.0 : -1.0;

    // C1 odd extension prevents passive pressure saturation under leftward bowing (v_spt < v0_spt).
    const double p_pas = sign * s.passive_scale_mmHg * std::expm1(s.passive_curvature_per_mL * abs_x0);
    const double dp_pas = s.passive_scale_mmHg * s.passive_curvature_per_mL *
                          std::exp(s.passive_curvature_per_mL * abs_x0);
    const double e_sys = inotropy_gain * s.end_systolic_elastance_mmHg_per_mL;
    const double p = activation * e_sys * x_d + (1.0 - activation) * p_pas;
    const double dp = activation * e_sys + (1.0 - activation) * dp_pas;
    if (!std::isfinite(p) || !std::isfinite(dp) || dp <= 0.0)
        throw std::domain_error("Septal mechanics law exceeded finite domain.");
    return {p, dp};
}

CoupledEvaluation BiventricularMechanics::evaluate(double phase,
                                                    double v_lv_mL,
                                                    double v_rv_mL,
                                                    double v_effusion_mL,
                                                    double lv_inotropy_gain,
                                                    double rv_inotropy_gain,
                                                    double hint_v_spt_mL) const
{
    if (!std::isfinite(phase) || phase < 0.0 || phase > 1.0 ||
        !std::isfinite(v_lv_mL) || v_lv_mL <= 1e-2 ||
        !std::isfinite(v_rv_mL) || v_rv_mL <= 1e-2 ||
        !std::isfinite(v_effusion_mL) || v_effusion_mL < 0.0 ||
        !std::isfinite(lv_inotropy_gain) || lv_inotropy_gain <= 0.0 ||
        !std::isfinite(rv_inotropy_gain) || rv_inotropy_gain <= 0.0)
        throw std::domain_error("Invalid input state for coupled biventricular evaluation.");

    CoupledEvaluation out{};
    out.mode = mode_;
    out.v_pcd_mL = v_lv_mL + v_rv_mL + v_effusion_mL;

    if (mode_has_pericardium(mode_)) {
        const auto& pc = pericardium_;
        const double dv = out.v_pcd_mL - pc.reference_volume_mL;
        out.p_pcd_mmHg = pc.pressure_scale_mmHg * std::expm1(pc.stiffness_per_mL * dv);
        out.e_pcd_mmHg_per_mL = pc.pressure_scale_mmHg * pc.stiffness_per_mL *
                                std::exp(pc.stiffness_per_mL * dv);
        if (!std::isfinite(out.p_pcd_mmHg) || !std::isfinite(out.e_pcd_mmHg_per_mL) ||
            out.e_pcd_mmHg_per_mL <= 0.0)
            throw std::domain_error("Pericardial constitutive law exceeded finite domain.");
    }

    if (!mode_has_septum(mode_)) {
        const auto lv_law = lv_free_wall_.evaluate_phase(phase, v_lv_mL, lv_inotropy_gain);
        const auto rv_law = rv_free_wall_.evaluate_phase(phase, v_rv_mL, rv_inotropy_gain);
        out.v_spt_mL = 0.0;
        out.v_lvf_mL = v_lv_mL;
        out.v_rvf_mL = v_rv_mL;
        out.p_tm_lv_mmHg = lv_law.pressure_mmHg;
        out.p_tm_rv_mmHg = rv_law.pressure_mmHg;
        out.p_spt_mmHg = lv_law.pressure_mmHg - rv_law.pressure_mmHg;
        out.lv_activation = lv_law.activation;
        out.rv_activation = rv_law.activation;
        out.spt_activation = lv_law.activation;
        out.p_lv_rel_mmHg = out.p_tm_lv_mmHg + out.p_pcd_mmHg;
        out.p_rv_rel_mmHg = out.p_tm_rv_mmHg + out.p_pcd_mmHg;
        out.j_ll = lv_law.derivative_mmHg_per_mL + out.e_pcd_mmHg_per_mL;
        out.j_rr = rv_law.derivative_mmHg_per_mL + out.e_pcd_mmHg_per_mL;
        out.j_lr = out.e_pcd_mmHg_per_mL;
        out.e_lv_branch = lv_law.derivative_mmHg_per_mL;
        out.e_rv_branch = rv_law.derivative_mmHg_per_mL;
        out.e_shared = out.e_pcd_mmHg_per_mL;
        return out;
    }

    // Read LV/RV activations at the given phase without solving free-wall pressure yet.
    const auto lv_act = lv_free_wall_.evaluate_phase(phase, v_lv_mL, lv_inotropy_gain).activation;
    const auto rv_act = rv_free_wall_.evaluate_phase(phase, v_rv_mL, rv_inotropy_gain).activation;
    out.lv_activation = lv_act;
    out.rv_activation = rv_act;
    out.spt_activation = lv_act;

    const double lo = -v_rv_mL + 1e-3;
    const double hi = v_lv_mL - 1e-3;
    const double margin = 1e-6 * (hi - lo);
    double v_s = std::clamp(std::isfinite(hint_v_spt_mL) ? hint_v_spt_mL : septum_.reference_volume_mL,
                            lo + margin, hi - margin);

    bool has_lo = false;
    bool has_hi = false;
    double a = lo;
    double b = hi;

    ChamberLaw lv_law{};
    ChamberLaw rv_law{};
    WallState spt{};
    double g = 0.0;
    int iter = 0;
    constexpr int max_iters = 64;
    for (iter = 1; iter <= max_iters; ++iter) {
        const double v_lvf = v_lv_mL - v_s;
        const double v_rvf = v_rv_mL + v_s;
        lv_law = lv_free_wall_.evaluate_phase(phase, v_lvf, lv_inotropy_gain);
        rv_law = rv_free_wall_.evaluate_phase(phase, v_rvf, rv_inotropy_gain);
        spt = evaluate_septum(lv_act, lv_inotropy_gain, v_s);

        g = spt.pressure_mmHg + rv_law.pressure_mmHg - lv_law.pressure_mmHg;
        const double dg = spt.derivative_mmHg_per_mL + rv_law.derivative_mmHg_per_mL +
                          lv_law.derivative_mmHg_per_mL;
        if (!std::isfinite(g) || !std::isfinite(dg) || dg <= 0.0)
            throw std::domain_error("Nonfinite septal equilibrium residual or derivative.");

        if (std::abs(g) < 1e-12 || (has_lo && has_hi && (b - a) < 1e-13))
            break;

        if (g < 0.0) {
            a = v_s;
            has_lo = true;
        } else {
            b = v_s;
            has_hi = true;
        }

        double v_next = v_s - g / dg;
        const bool out_of_bracket = (has_lo && v_next <= a) || (has_hi && v_next >= b) ||
                                    v_next <= lo || v_next >= hi;
        if (out_of_bracket || !std::isfinite(v_next)) {
            if (has_lo && has_hi)
                v_next = 0.5 * (a + b);
            else if (v_next <= lo || !std::isfinite(v_next))
                v_next = 0.5 * (lo + v_s);
            else
                v_next = 0.5 * (v_s + hi);
        }
        v_s = v_next;
    }

    if (std::abs(g) > 1e-9 && !(has_lo && has_hi && (b - a) < 1e-11))
        throw std::runtime_error("Septal equilibrium solver failed to converge.");

    out.v_spt_mL = v_s;
    out.v_lvf_mL = v_lv_mL - v_s;
    out.v_rvf_mL = v_rv_mL + v_s;
    out.p_tm_lv_mmHg = lv_law.pressure_mmHg;
    out.p_tm_rv_mmHg = rv_law.pressure_mmHg;
    out.p_spt_mmHg = spt.pressure_mmHg;
    out.septal_residual_mmHg = g;
    out.septal_iterations = iter;
    out.p_lv_rel_mmHg = out.p_tm_lv_mmHg + out.p_pcd_mmHg;
    out.p_rv_rel_mmHg = out.p_tm_rv_mmHg + out.p_pcd_mmHg;

    const double e_lf = lv_law.derivative_mmHg_per_mL;
    const double e_rf = rv_law.derivative_mmHg_per_mL;
    const double e_s = spt.derivative_mmHg_per_mL;
    const double denom = e_lf + e_rf + e_s;
    out.e_lv_branch = (e_lf * e_s) / denom;
    out.e_rv_branch = (e_rf * e_s) / denom;
    out.e_shared = (e_lf * e_rf) / denom + out.e_pcd_mmHg_per_mL;
    out.j_lr = out.e_shared;
    out.j_ll = out.e_lv_branch + out.e_shared;
    out.j_rr = out.e_rv_branch + out.e_shared;
    return out;
}

} // namespace hemolab::cardiac
