#pragma once

#include <array>

class SEFluidCircuit;
class SEFluidCircuitNode;
class SEFluidCircuitPath;
class SECompartmentManager;
namespace pulse { class CircuitManager; }

namespace hemolab::cardiac {

struct ArterialParameters {
    double systemic_stiffness = 1;
    double pulmonary_stiffness = 1;
    bool dynamic_valves = false;
};

struct ArterialWall {
    double pressure_mmHg;
    double elastance_mmHg_per_mL;
};

ArterialWall arterial_wall(double volume_mL, double reference_mL, double reference_pressure_mmHg,
                           double reference_compliance_mL_per_mmHg);

// Order is aortic, pulmonary, mitral and tricuspid.
struct ValveSample {
    double opening = 0;
    double gradient_mmHg = 0;
    double flow_mL_per_s = 0;
    double dissipation_mmHg_mL_per_s = 0;
};

struct ArterialSample {
    std::array<ValveSample, 4> valves;
    double wall_error_mmHg = 0;
    double charge_error_mL = 0;
    double continuity_error_mL = 0;
};

class ArterialMechanics {
    struct Segment {
        SEFluidCircuitNode* node;
        SEFluidCircuitPath* storage;
        SEFluidCircuitPath* offset;
        double fraction;
        double reference_mL;
    };
public:
    ArterialMechanics(pulse::CircuitManager& manager, SECompartmentManager& compartments,
                      SEFluidCircuit& circuit, bool restored, bool dynamic_valves);
    void bind_valves(bool restored);
    void commit_native_controls();
    static bool is_internal_arterial_storage(const SEFluidCircuitNode& node);
    static void validate(const ArterialParameters& parameters);

    class Step {
    public:
        Step(ArterialMechanics& model, const ArterialParameters& parameters, double pleural_mmHg, double dt_s);
        ~Step();
        Step(const Step&) = delete;
        Step& operator=(const Step&) = delete;
        void stamp_storage() const;
        bool check_storage(double dt_s);
        void accept() { accepted_ = true; }
        ArterialSample sample;
    private:
        enum class Element { PressureSource, Resistance, Compliance };
        struct Change { SEFluidCircuitPath* path; double previous; Element element; };
        struct WallTrial { Segment segment; double guess; double compliance; };
        void set(SEFluidCircuitPath& path, double value, Element element);
        void rollback();
        std::array<WallTrial, 6> walls_{};
        std::array<Change, 21> changes_{};
        unsigned changes_count_ = 0;
        bool accepted_ = false;
        ArterialMechanics& model_;
    };

private:
    struct Valve {
        SEFluidCircuitPath* gated_path;
        SEFluidCircuitPath* loss_path;
        double open_resistance;
        double opening_s;
        double closing_s;
    };
    std::array<Valve, 4> valves_{};
    bool dynamic_valves_;
    std::array<Segment, 6> segments_{};
    std::array<SEFluidCircuitPath*, 2> native_pa_compliances_{};
    std::array<SEFluidCircuitPath*, 3> adjustable_axial_resistances_{};
    SEFluidCircuitPath* native_aortic_compliance_ = nullptr;
    SEFluidCircuitPath* native_leg_resistance_ = nullptr;
    SEFluidCircuitPath* active_leg_resistance_ = nullptr;
    SEFluidCircuitPath* thoracic_ref_ = nullptr;
    SEFluidCircuit& circuit_;
};

} // namespace hemolab::cardiac
