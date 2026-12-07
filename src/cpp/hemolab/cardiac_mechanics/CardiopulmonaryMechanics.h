#pragma once

#include <array>
#include <string>
#include <utility>

class SEFluidCircuit;
class SEFluidCircuitNode;
class SEFluidCircuitPath;
class SECompartmentManager;
namespace pulse { class CircuitManager; }

namespace hemolab::cardiac {

struct CardiopulmonaryParameters {
    double collapse_weight = 0.25;
    double waterfall_leak = 0.10;
    double caval_compliance_mL_per_mmHg = 5.0;
    double caval_allocation_mL = 35.0;
    double extra_alveolar_exponent = 1.0;
    double alveolar_exponent = 2.0;
};

struct PulmonaryFactors {
    double extra_alveolar = 1;
    double alveolar = 1;
};

// Relative conductance of a passive bidirectional, leaky vascular waterfall.
double waterfall_conductance(double source_mmHg, double target_mmHg, double external_mmHg, double leak = 0.10);
PulmonaryFactors pulmonary_volume_factors(double volume_ratio,
                                          double extra_alveolar_exponent = 1.0,
                                          double alveolar_exponent = 2.0);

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
    double vascular_law_error_mmHg = 0;
    double vascular_charge_error_mL = 0;
};

class CardiopulmonaryMechanics {
    struct Storage {
        SEFluidCircuitPath* native = nullptr;
        SEFluidCircuitPath* active = nullptr;
        SEFluidCircuitPath* affine = nullptr;
    };
public:
    CardiopulmonaryMechanics(pulse::CircuitManager& manager, SECompartmentManager& compartments,
                             SEFluidCircuit& circuit, bool restored, bool advanced_arteries = false,
                             CardiopulmonaryParameters parameters = {});
    static void validate(const CardiopulmonaryParameters& parameters);

    // Samples committed native respiratory and vascular state. All writes are
    // pending circuit coefficients and are restored on an exception.
    class Step {
    public:
        Step(CardiopulmonaryMechanics& mechanics, SEFluidCircuitPath& left_heart,
             SEFluidCircuitPath& right_heart, double pulmonary_arterial_compliance_scale = 1,
             const CardiopulmonaryParameters& parameters = {});
        ~Step();
        Step(const Step&) = delete;
        Step& operator=(const Step&) = delete;
        void stamp_storage() const;
        bool check_storage();
        void accept();
        RespiratoryMechanicalSample sample;
    private:
        enum class Element { PressureSource, Resistance, Compliance };
        struct Change { SEFluidCircuitPath* path; double previous; Element element; };
        void set(SEFluidCircuitPath& path, double value, Element element);
        void rollback();
        std::array<std::pair<SEFluidCircuitPath*, double>, 2> native_history_{};
        struct StorageTrial {
            CardiopulmonaryMechanics::Storage stage;
            double reference_mL;
            double native_compliance;
            double anchor_mmHg;
            double guess_mL;
        };
        double collapse_weight_ = 0.25;
        std::array<StorageTrial, 6> storage_;
        std::array<Change, 31> changes_{};
        unsigned count_ = 0;
        bool accepted_ = false;
    };

    static bool is_internal_caval_storage(const SEFluidCircuitNode& node);
    static bool checkpoint_topology_present(const pulse::CircuitManager& manager);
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
    static Storage relocate_storage(pulse::CircuitManager& manager, SEFluidCircuit& circuit,
                                    const std::string& name, SEFluidCircuitNode& reference, bool restored,
                                    bool nonlinear, double collapse_weight = 0.25);
    pulse::CircuitManager& manager_;
    std::array<Lung, 2> lung_;
    std::array<Storage, 7> relocated_storage_;
    SEFluidCircuitPath* aortic_ref_ = nullptr;
    SEFluidCircuitPath* cava_ref_ = nullptr;
    SEFluidCircuitPath* cava_in_ = nullptr;
    SEFluidCircuitPath* cava_out_ = nullptr;
    SEFluidCircuitPath* cava_native_ = nullptr;
};

} // namespace hemolab::cardiac
