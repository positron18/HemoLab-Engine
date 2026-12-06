#pragma once

#include <array>
#include <utility>

class SEFluidCircuit;
class SEFluidCircuitNode;
class SEFluidCircuitPath;
class SECompartmentManager;
namespace pulse { class CircuitManager; }

namespace hemolab::cardiac {

struct PulmonaryFactors {
    double extra_alveolar = 1;
    double alveolar = 1;
};

// Relative conductance of a passive bidirectional, leaky vascular waterfall.
double waterfall_conductance(double source_mmHg, double target_mmHg, double external_mmHg);
PulmonaryFactors pulmonary_volume_factors(double volume_ratio);

struct LungMechanicalSample {
    double pleural_mmHg = 0;
    double alveolar_mmHg = 0;
    double volume_mL = 0;
    double volume_ratio = 1;
    double extra_alveolar_multiplier = 1;
    double alveolar_multiplier = 1;
    std::array<double, 2> capillary_conductance{1, 1};
    double venous_conductance = 1;
};

struct RespiratoryMechanicalSample {
    std::array<LungMechanicalSample, 2> lung;
    double mediastinal_mmHg = 0;
    double vena_cava_conductance = 1;
};

class CardiopulmonaryMechanics {
public:
    CardiopulmonaryMechanics(pulse::CircuitManager& manager, SECompartmentManager& compartments,
                             SEFluidCircuit& circuit, bool restored);

    // Samples committed native respiratory and vascular state. All writes are
    // pending circuit coefficients and are restored on an exception.
    class Step {
    public:
        Step(CardiopulmonaryMechanics& mechanics, SEFluidCircuitPath& left_heart,
             SEFluidCircuitPath& right_heart);
        ~Step();
        Step(const Step&) = delete;
        Step& operator=(const Step&) = delete;
        void accept();
        RespiratoryMechanicalSample sample;
    private:
        enum class Element { PressureSource, Resistance, Compliance };
        struct Change { SEFluidCircuitPath* path; double previous; Element element; };
        void set(SEFluidCircuitPath& path, double value, Element element);
        void rollback();
        std::array<std::pair<SEFluidCircuitPath*, double>, 2> native_history_{};
        std::array<Change, 25> changes_{};
        unsigned count_ = 0;
        bool accepted_ = false;
    };

    void commit_native_controls();
    void verify_pending_storage() const;
    double native_capillary_resistance(const SEFluidCircuitPath& path) const;
    SEFluidCircuitPath& atrial_inflow() const { return *cava_out_; }

private:
    struct Lung {
        SEFluidCircuitPath* pleural_ref = nullptr;
        SEFluidCircuitPath* alveolar_ref = nullptr;
        SEFluidCircuitPath* extra_arterial = nullptr;
        std::array<SEFluidCircuitPath*, 2> capillary{};
        SEFluidCircuitPath* venous = nullptr;
        SEFluidCircuitPath* capillary_history = nullptr;
    };
    pulse::CircuitManager& manager_;
    std::array<Lung, 2> lung_;
    std::array<std::pair<SEFluidCircuitPath*, SEFluidCircuitPath*>, 7> relocated_storage_;
    SEFluidCircuitPath* aortic_ref_ = nullptr;
    SEFluidCircuitPath* cava_ref_ = nullptr;
    SEFluidCircuitPath* cava_in_ = nullptr;
    SEFluidCircuitPath* cava_out_ = nullptr;
    SEFluidCircuitPath* cava_native_ = nullptr;
};

} // namespace hemolab::cardiac
