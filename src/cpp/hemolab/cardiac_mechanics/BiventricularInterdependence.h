#pragma once

#include "Ventricle.h"

namespace hemolab::cardiac {

enum class CouplingMode {
    Uncoupled = 0,
    SeptumOnly = 1,
    SeptumAndPericardium = 2,
    PericardiumOnly = 3
};

// Default Smith et al. (2004) septal mechanics constants (verified via PMC3271239 / PMC10950468).
struct SeptumParameters {
    double end_systolic_elastance_mmHg_per_mL = 48.754;
    double dead_volume_mL = 2.0;
    double reference_volume_mL = 2.0;
    double passive_scale_mmHg = 1.1101;
    double passive_curvature_per_mL = 0.435;
};

// Default Smith et al. (2004) nonlinear pericardial constraint constants (PMC3271239 / PMC10950468).
struct PericardiumParameters {
    double reference_volume_mL = 200.0;
    double pressure_scale_mmHg = 0.5003;
    double stiffness_per_mL = 0.030;
};

struct CoupledEvaluation {
    CouplingMode mode = CouplingMode::Uncoupled;
    double p_tm_lv_mmHg = 0.0;
    double p_tm_rv_mmHg = 0.0;
    double p_pcd_mmHg = 0.0;
    double e_pcd_mmHg_per_mL = 0.0;
    double v_pcd_mL = 0.0;
    double p_lv_rel_mmHg = 0.0;
    double p_rv_rel_mmHg = 0.0;
    double v_spt_mL = 0.0;
    double v_lvf_mL = 0.0;
    double v_rvf_mL = 0.0;
    double p_spt_mmHg = 0.0;
    double septal_residual_mmHg = 0.0;
    int septal_iterations = 0;
    double lv_activation = 0.0;
    double rv_activation = 0.0;
    double spt_activation = 0.0;
    double j_ll = 0.0;
    double j_rr = 0.0;
    double j_lr = 0.0;
    double e_lv_branch = 0.0;
    double e_rv_branch = 0.0;
    double e_shared = 0.0;
};

// Coupled LV free-wall, RV free-wall, interventricular septum, and nonlinear pericardium law.
class BiventricularMechanics {
public:
    BiventricularMechanics(VentricleParameters lv_free_wall,
                           VentricleParameters rv_free_wall,
                           CouplingMode mode = CouplingMode::SeptumAndPericardium,
                           SeptumParameters septum = {},
                           PericardiumParameters pericardium = {});

    [[nodiscard]] CouplingMode mode() const { return mode_; }
    [[nodiscard]] const Ventricle& lv_free_wall() const { return lv_free_wall_; }
    [[nodiscard]] const Ventricle& rv_free_wall() const { return rv_free_wall_; }
    [[nodiscard]] const SeptumParameters& septum() const { return septum_; }
    [[nodiscard]] const PericardiumParameters& pericardium() const { return pericardium_; }

    void set_mode(CouplingMode mode) { mode_ = mode; }
    void set_lv_parameters(VentricleParameters lv);
    void set_rv_parameters(VentricleParameters rv);
    void set_septum_parameters(SeptumParameters septum);
    void set_pericardium_parameters(PericardiumParameters pericardium);

    [[nodiscard]] CoupledEvaluation evaluate(double phase,
                                             double v_lv_mL,
                                             double v_rv_mL,
                                             double v_effusion_mL = 0.0,
                                             double lv_inotropy_gain = 1.0,
                                             double rv_inotropy_gain = 1.0,
                                             double hint_v_spt_mL = 2.0) const;

private:
    struct WallState {
        double pressure_mmHg = 0.0;
        double derivative_mmHg_per_mL = 0.0;
    };

    [[nodiscard]] WallState evaluate_septum(double activation,
                                            double inotropy_gain,
                                            double v_spt_mL) const;

    Ventricle lv_free_wall_;
    Ventricle rv_free_wall_;
    CouplingMode mode_;
    SeptumParameters septum_;
    PericardiumParameters pericardium_;
};

[[nodiscard]] inline bool mode_has_septum(CouplingMode mode)
{
    return mode == CouplingMode::SeptumOnly || mode == CouplingMode::SeptumAndPericardium;
}

[[nodiscard]] inline bool mode_has_pericardium(CouplingMode mode)
{
    return mode == CouplingMode::SeptumAndPericardium || mode == CouplingMode::PericardiumOnly;
}

} // namespace hemolab::cardiac
