#pragma once

#include <array>
#include <iosfwd>

class SEFluidCircuit;
class SEFluidCircuitNode;
class SEFluidCircuitPath;
class SELiquidCompartment;
namespace pulse { class CircuitManager; class CompartmentManager; class SubstanceManager; }

namespace hemolab::cardiac {

struct CoronaryParameters {
    bool compression = true;
    bool autoregulation = false;
    bool energetics = false;
    bool contractility_feedback = false;
    std::array<double, 2> inlet_resistance_multiplier{1.0, 1.0};
    // Exposed provisional coronary & energetic parameters (Phase 4A defaults preserve Phase 3D).
    double lv_territory_fraction = 0.76;
    double resistance_scale = 1.0;
    double feeder_fraction = 0.22;
    double minimum_tone = 0.22;
    double maximum_tone = 2.7;
    std::array<double, 2> compression_fraction{0.80, 0.52};
    double storage_compliance_mL_per_mmHg = 0.13;
    double reference_perfusion_mmHg = 90.0;
    double pva_o2_slope_mL_per_mmHg_mL = 1.64e-5;
    std::array<double, 2> excitation_o2_per_beat_mL{0.018, 0.006};
    std::array<double, 2> basal_o2_mL_per_s{0.025, 0.010};
    std::array<double, 2> demand_reference_mL_per_s{0.22, 0.06};
    double metabolic_demand_gain = 0.35;
    double metabolic_extraction_gain = 0.85;
    double extraction_setpoint = 0.65;
    double max_metabolic_dilation = 0.80;
    double max_extraction = 0.90;
    double deficit_threshold = 0.08;
    double max_contractility_reduction = 0.65;
    double deficit_rise_tau_s = 3.0;
    double deficit_recovery_tau_s = 12.0;
};

struct CoronaryTerritorySample {
    double arterial_mmHg = 0;
    double storage_mmHg = 0;
    double venous_mmHg = 0;
    double external_mmHg = 0;
    double inflow_mL_s = 0;
    double outflow_mL_s = 0;
    double volume_mL = 0;
    double continuity_error_mL = 0;
    double micro_resistance = 0;
    double filtered_perf_pressure_mmHg = 0;
    double resistance_fraction = 1;
    double arterial_oxygen_mL_per_mL = 0;
    double mixed_venous_oxygen_mL_per_mL = 0;
    double mixed_venous_saturation = 0;
    double delivery_mL_s = 0;
    double demand_mL_s = 0;
    double consumed_mL_s = 0;
    double extraction = 0;
    double unmet_mL_s = 0;
    double stroke_work_mmHg_mL = 0;
    double potential_mmHg_mL = 0;
    double energetic_area_mmHg_mL = 0;
    double metabolic_dilation = 0;
    double oxygen_deficit = 0;
    double contractility_modifier = 1;
};

struct CoronaryMechanicalInput {
    double cavity_mL;
    double transmural_mmHg;
    double active_potential_mmHg_mL;
    double activation;
    double inotropy_gain;
};

[[nodiscard]] double coronary_pressure_tone_target(double perfusion_mmHg, double feeder_multiplier,
                                                   double feeder_fraction = 0.22,
                                                   double reference_perfusion_mmHg = 90.0,
                                                   double minimum_tone = 0.22,
                                                   double maximum_tone = 2.7);

using CoronarySample = std::array<CoronaryTerritorySample, 2>;

class CoronaryMechanics {
public:
    CoronaryMechanics(pulse::CircuitManager&, pulse::CompartmentManager&, pulse::SubstanceManager&,
                      SEFluidCircuit&, bool restored, const CoronaryParameters& parameters = {});
    static void validate(const CoronaryParameters&);
    void advance_tone(const CoronaryParameters&, CoronarySample&, double dt_s);
    void advance_energetics(const CoronaryParameters&, CoronarySample&, const std::array<CoronaryMechanicalInput, 2>&,
                           double phase, double dt_s);
    void advance_energetics(CoronarySample& sample, const std::array<CoronaryMechanicalInput, 2>& inputs,
                           double phase, double dt_s)
    {
        advance_energetics(CoronaryParameters{}, sample, inputs, phase, dt_s);
    }
    double consume_oxygen(const CoronaryParameters&, CoronarySample&, double tissue_oxygen_g, double dt_s);
    [[nodiscard]] double contractility_modifier(std::size_t territory,
                                                double max_contractility_reduction = 0.65) const;
    void write(std::ostream&) const;
    void read(std::istream&);

    struct Step {
        Step(CoronaryMechanics&, const CoronaryParameters&, const std::array<double, 2>& envelope_mmHg,
             const std::array<double, 2>& cavity_mmHg);
        ~Step();
        Step(const Step&) = delete;
        Step& operator=(const Step&) = delete;
        [[nodiscard]] CoronarySample inspect(double dt_s) const;
        void accept() { accepted_ = true; }

    private:
        CoronaryMechanics& model_;
        std::array<double, 2> previous_source_{};
        std::array<double, 2> previous_feed_{};
        std::array<double, 2> previous_micro_{};
        bool accepted_ = false;
    };

private:
    struct Territory {
        SEFluidCircuitNode* bed;
        SEFluidCircuitPath* inlet;
        SEFluidCircuitPath* outlet;
        SEFluidCircuitPath* external;
        SEFluidCircuitPath* storage;
    };
    std::array<Territory, 2> territories_{};
    struct EnergeticState {
        double demand_mL_s;
        double delivery_mL_s;
        double dilation = 0;
        double previous_volume_mL = 0;
        double previous_pressure_mmHg = 0;
        double work_mmHg_mL = 0;
        double end_systolic_volume_mL = 0;
        double potential_mmHg_mL = 0;
        double activation_peak = 0;
        double inotropy_peak = 0;
        double last_work_mmHg_mL = 0;
        double last_potential_mmHg_mL = 0;
        double oxygen_deficit = 0;
    };
    std::array<EnergeticState, 2> energetics_{{{0.22, 0.50}, {0.06, 0.16}}};
    double previous_phase_ = -1;
    double beat_elapsed_s_ = 0;
    bool complete_beat_ = false;
    bool pending_oxygen_ = false;
    SELiquidCompartment* arterial_blood_ = nullptr;
    SELiquidCompartment* mixed_blood_ = nullptr;
    pulse::SubstanceManager* substances_ = nullptr;
    std::array<double, 2> filtered_pressure_mmHg_{90, 90};
    std::array<double, 2> pressure_tone_{1, 1};
    SEFluidCircuitPath* exchange_ = nullptr;
    SEFluidCircuitNode* ground_ = nullptr;
};

}
