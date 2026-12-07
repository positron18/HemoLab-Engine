#pragma once

#include <array>
#include <iosfwd>

class SEFluidCircuit;
class SEFluidCircuitNode;
class SEFluidCircuitPath;
namespace pulse { class CircuitManager; class CompartmentManager; }

namespace hemolab::cardiac {

struct CoronaryParameters {
    bool compression = true;
    bool autoregulation = false;
    std::array<double, 2> inlet_resistance_multiplier{1.0, 1.0};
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
};

using CoronarySample = std::array<CoronaryTerritorySample, 2>;

class CoronaryMechanics {
public:
    CoronaryMechanics(pulse::CircuitManager&, pulse::CompartmentManager&, SEFluidCircuit&, bool restored);
    static void validate(const CoronaryParameters&);
    void advance_tone(const CoronaryParameters&, CoronarySample&, double dt_s);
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
    std::array<double, 2> filtered_pressure_mmHg_{90, 90};
    std::array<double, 2> pressure_tone_{1, 1};
    SEFluidCircuitPath* exchange_ = nullptr;
    SEFluidCircuitNode* ground_ = nullptr;
};

}
