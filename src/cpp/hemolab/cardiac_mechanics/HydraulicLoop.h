#pragma once

#include "Ventricle.h"

#include <memory>
#include <optional>

namespace hemolab::cardiac {

struct LoopParameters {
    VentricleParameters ventricle;
    double initial_ventricular_mL = 120.0;
    double initial_arterial_mmHg = 85.0;
    double initial_venous_mmHg = 10.0;
    double initial_external_mmHg = 0.0;
    double arterial_compliance_mL_per_mmHg = 1.6;
    double venous_compliance_mL_per_mmHg = 18.0;
    double arterial_reference_mL = 300.0;
    double venous_reference_mL = 2400.0;
    double systemic_resistance_mmHg_s_per_mL = 1.15;
    double inlet_resistance_mmHg_s_per_mL = 0.012;
    double outlet_resistance_mmHg_s_per_mL = 0.010;
};

struct BoundaryPressures {
    double inlet_mmHg;
    double outlet_mmHg;
};

struct Sample {
    double time_s, volume_mL, ventricular_mmHg, external_mmHg, arterial_mmHg, venous_mmHg;
    double transmural_mmHg;
    double inlet_mL_per_s, outlet_mL_per_s, systemic_mL_per_s;
    double activation, passive_mmHg, secant_mL_per_mmHg, differential_mL_per_mmHg;
    double storage_reference_mmHg, law_error_mmHg, charge_error_mL, continuity_error_mL;
    double inventory_error_mL, boundary_exchange_mL, total_mL;
    double hydraulic_work_error_mmHg_mL;
    bool inlet_conducting, outlet_conducting;
    int trials;
};

// Boundary pressures at construction select a separate, open pressure-driven circuit.
// A successful step commits exactly once. Discard the instance after a failed step.
class HydraulicLoop {
public:
    HydraulicLoop(double dt_s, LoopParameters parameters = {},
                  std::optional<BoundaryPressures> initial_boundaries = std::nullopt);
    ~HydraulicLoop();
    HydraulicLoop(const HydraulicLoop&) = delete;
    HydraulicLoop& operator=(const HydraulicLoop&) = delete;
    [[nodiscard]] Sample step(double external_mmHg,
                              std::optional<BoundaryPressures> boundaries = std::nullopt);
private:
    struct NativeCircuit;
    std::unique_ptr<NativeCircuit> native_;
};

} // namespace hemolab::cardiac
