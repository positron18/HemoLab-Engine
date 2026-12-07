#include "PulseBiventricular.h"

#include "engine/PulseEngine.h"
#include "engine/common/Engine.h"
#include "engine/common/controller/Controller.h"
#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEPatientConfiguration.h"
#include "cdm/circuit/fluid/SEFluidCircuit.h"
#include "cdm/circuit/fluid/SEFluidCircuitCalculator.h"
#include "cdm/compartment/fluid/SELiquidCompartmentGraph.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <stdexcept>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace hemolab::cardiac {
AtrialParameters default_atrial_parameters(bool left)
{
    AtrialParameters p;
    p.wall.reference_volume_mL = 8.0;
    p.wall.systolic_fraction = 0.17;
    p.wall.end_systolic_elastance_mmHg_per_mL = left ? 0.35 : 0.24;
    p.wall.passive_scale_mmHg = left ? 2.4 : 1.8;
    p.wall.passive_curvature_per_mL = 0.038;
    return p;
}

namespace {

const auto& pressure = PressureUnit::mmHg;
const auto& volume = VolumeUnit::mL;
const auto& flow = VolumePerTimeUnit::mL_Per_s;
const auto& compliance = VolumePerPressureUnit::mL_Per_mmHg;
const char* checkpoint_tag_v1 = "HemoLab-Biv-v1-Pulse-6c0843d9";
const char* checkpoint_tag_v7 = "HemoLab-Engine-v7";
const char* checkpoint_tag_v6 = "HemoLab-Coronary-v6";
const char* checkpoint_tag_v5 = "HemoLab-AdvancedVascular-v5";
const char* checkpoint_tag_v4 = "HemoLab-Cardiopulmonary-v4";
const char* checkpoint_tag_v3 = "HemoLab-FourChamber-v3";
const char* checkpoint_tag_v2 = "HemoLab-Biv-v2-Pulse-6c0843d9";

void validate_native_vascular(const NativeVascularParameters& p)
{
    for (double x : {p.systemic_resistance_scale, p.pulmonary_resistance_scale, p.venous_compliance_scale})
        if (!(std::isfinite(x) && x > 0.05 && x <= 20.0))
            throw std::invalid_argument("Native vascular scaling parameters must be finite and in (0.05, 20.0].");
}

bool has_phase4a_extensions(const BiventricularParameters& p)
{
    const CardiopulmonaryParameters dc{};
    const ArterialParameters da{};
    const CoronaryParameters dco{};
    const NativeVascularParameters dnv{};
    if (p.native_vascular.systemic_resistance_scale != dnv.systemic_resistance_scale ||
        p.native_vascular.pulmonary_resistance_scale != dnv.pulmonary_resistance_scale ||
        p.native_vascular.venous_compliance_scale != dnv.venous_compliance_scale)
        return true;
    if (p.cardiopulmonary.collapse_weight != dc.collapse_weight ||
        p.cardiopulmonary.waterfall_leak != dc.waterfall_leak ||
        p.cardiopulmonary.caval_compliance_mL_per_mmHg != dc.caval_compliance_mL_per_mmHg ||
        p.cardiopulmonary.caval_allocation_mL != dc.caval_allocation_mL ||
        p.cardiopulmonary.extra_alveolar_exponent != dc.extra_alveolar_exponent ||
        p.cardiopulmonary.alveolar_exponent != dc.alveolar_exponent)
        return true;
    if (p.arterial.aortic_valve_resistance != da.aortic_valve_resistance ||
        p.arterial.pulmonary_valve_resistance != da.pulmonary_valve_resistance ||
        p.arterial.mitral_valve_resistance != da.mitral_valve_resistance ||
        p.arterial.tricuspid_valve_resistance != da.tricuspid_valve_resistance ||
        p.arterial.dynamic_valve_open_resistance != da.dynamic_valve_open_resistance ||
        p.arterial.dynamic_valve_opening_s != da.dynamic_valve_opening_s ||
        p.arterial.dynamic_valve_closing_s != da.dynamic_valve_closing_s ||
        p.arterial.dynamic_valve_gradient_scale_mmHg != da.dynamic_valve_gradient_scale_mmHg ||
        p.arterial.systemic_axial_resistance_scale != da.systemic_axial_resistance_scale ||
        p.arterial.abdominal_native_resistance_fraction != da.abdominal_native_resistance_fraction ||
        p.arterial.pulmonary_native_resistance_fraction != da.pulmonary_native_resistance_fraction ||
        p.arterial.systemic_inertance_scale != da.systemic_inertance_scale ||
        p.arterial.pulmonary_inertance_scale != da.pulmonary_inertance_scale ||
        p.arterial.systemic_compliance_fractions != da.systemic_compliance_fractions ||
        p.arterial.pulmonary_trunk_compliance_fraction != da.pulmonary_trunk_compliance_fraction ||
        p.arterial.wall_nonlinearity_gain != da.wall_nonlinearity_gain)
        return true;
    if (p.coronary.lv_territory_fraction != dco.lv_territory_fraction ||
        p.coronary.resistance_scale != dco.resistance_scale ||
        p.coronary.feeder_fraction != dco.feeder_fraction ||
        p.coronary.minimum_tone != dco.minimum_tone ||
        p.coronary.maximum_tone != dco.maximum_tone ||
        p.coronary.compression_fraction != dco.compression_fraction ||
        p.coronary.storage_compliance_mL_per_mmHg != dco.storage_compliance_mL_per_mmHg ||
        p.coronary.reference_perfusion_mmHg != dco.reference_perfusion_mmHg ||
        p.coronary.pva_o2_slope_mL_per_mmHg_mL != dco.pva_o2_slope_mL_per_mmHg_mL ||
        p.coronary.excitation_o2_per_beat_mL != dco.excitation_o2_per_beat_mL ||
        p.coronary.basal_o2_mL_per_s != dco.basal_o2_mL_per_s ||
        p.coronary.demand_reference_mL_per_s != dco.demand_reference_mL_per_s ||
        p.coronary.metabolic_demand_gain != dco.metabolic_demand_gain ||
        p.coronary.metabolic_extraction_gain != dco.metabolic_extraction_gain ||
        p.coronary.extraction_setpoint != dco.extraction_setpoint ||
        p.coronary.max_metabolic_dilation != dco.max_metabolic_dilation ||
        p.coronary.max_extraction != dco.max_extraction ||
        p.coronary.deficit_threshold != dco.deficit_threshold ||
        p.coronary.max_contractility_reduction != dco.max_contractility_reduction ||
        p.coronary.deficit_rise_tau_s != dco.deficit_rise_tau_s ||
        p.coronary.deficit_recovery_tau_s != dco.deficit_recovery_tau_s)
        return true;
    return false;
}

struct ChamberSpec {
    const char* label;
    const char* cavity;
    const char* external;
    const char* external_path;
    const char* inlet;
    const char* outlet;
    const char* stock_storage;
    const char* stamp_node;
    const char* stamp_source;
    const char* stamp_storage;
};

constexpr ChamberSpec lv_spec{
    "LV", "LeftHeart1", "LeftHeart3", "LeftHeart3ToGround",
    "LeftHeart2ToLeftHeart1", "LeftHeart1ToAorta2",
    "LeftHeart1ToLeftHeart3", "HemoLabLVStorageReference", "HemoLabLVOffset", "HemoLabLVStorage"
};

constexpr ChamberSpec rv_spec{
    "RV", "RightHeart1", "RightHeart3", "RightHeart3ToGround",
    "RightHeart2ToRightHeart1", "RightHeart1ToMainPulmonaryArteries1",
    "RightHeart1ToRightHeart3", "HemoLabRVStorageReference", "HemoLabRVOffset", "HemoLabRVStorage"
};

constexpr ChamberSpec la_spec{
    "LA", "LeftHeart2", "LeftHeart3", "LeftHeart3ToGround",
    "LeftIntermediatePulmonaryVeins1ToLeftHeart2", "LeftHeart2ToLeftHeart1",
    nullptr, "HemoLabLAStorageReference", "HemoLabLAOffset", "HemoLabLAStorage"
};
constexpr ChamberSpec ra_spec{
    "RA", "RightHeart2", "RightHeart3", "RightHeart3ToGround",
    "VenaCava1ToRightHeart2", "RightHeart2ToRightHeart1",
    nullptr, "HemoLabRAStorageReference", "HemoLabRAOffset", "HemoLabRAStorage"
};

void validate_atrium(const AtrialParameters& p)
{
    if (!std::isfinite(p.onset_before_ventricular_cycle) || p.onset_before_ventricular_cycle < 0 ||
        p.onset_before_ventricular_cycle >= 1 || !std::isfinite(p.contraction_fraction) ||
        p.contraction_fraction < 0 || p.contraction_fraction > 1)
        throw std::invalid_argument("Invalid atrial timing or contraction fraction.");
}

ChamberLaw atrial_law(const Ventricle& chamber, const AtrialParameters& p,
                     double phase, double v, bool arrested)
{
    const double atrial_phase = std::fmod(phase + p.onset_before_ventricular_cycle, 1.0);
    auto law = chamber.evaluate_phase(atrial_phase, v, 1.0, arrested ? 0.0 : p.contraction_fraction);
    // Keep passive atrial tension throughout the active twitch.
    const auto passive = chamber.evaluate_phase(1.0, v);
    law.pressure_mmHg += law.activation * passive.pressure_mmHg;
    law.derivative_mmHg_per_mL += law.activation * passive.derivative_mmHg_per_mL;
    return law;
}

constexpr const char* shared_coupling_node_name = "HemoLabSharedCouplingNode";
constexpr const char* shared_stamp_node_name = "HemoLabSharedStorageReference";
constexpr const char* shared_storage_path_name = "HemoLabSharedStorage";
constexpr const char* shared_offset_path_name = "HemoLabSharedOffset";
constexpr const char* ground_node_name = "Ground";
constexpr const char* pericardium_node_name = "Pericardium1";
constexpr const char* pericardium_source_path_name = "GroundToPericardium1";

thread_local std::unordered_map<const SEFluidCircuit*, PulseBiventricular*> attachments;

template<class T>
T& required(T* pointer, const char* name)
{
    if (!pointer)
        throw std::runtime_error(std::string("Missing Pulse object ") + name);
    return *pointer;
}

template<class Unit>
struct SavedScalar {
    SEScalarQuantity<Unit>* scalar;
    SEScalarQuantity<Unit> value;

    explicit SavedScalar(SEScalarQuantity<Unit>& source) : scalar(&source) { value.Copy(source); }
    void restore() const
    {
        const bool read_only = scalar->IsReadOnly();
        scalar->SetReadOnly(false);
        scalar->Copy(value);
        scalar->SetReadOnly(read_only);
    }
};

double node_pressure(const SEFluidCircuitNode* n)
{
    if (!n)
        return 0.0;
    if (n->HasPressure())
        return n->GetPressure(pressure);
    return 0.0;
}

double node_next_pressure(const SEFluidCircuitNode* n)
{
    if (!n)
        return 0.0;
    if (n->HasNextPressure())
        return n->GetNextPressure(pressure);
    if (n->HasPressure())
        return n->GetPressure(pressure);
    return 0.0;
}

bool has_atria(CardiacMode mode)
{
    return mode == CardiacMode::FourChamber || mode == CardiacMode::Cardiopulmonary ||
        mode == CardiacMode::AdvancedVascular || mode == CardiacMode::Coronary;
}

double external_source_pressure(const SEFluidCircuitPath* p)
{
    if (p && p->HasNextPressureSource())
        return p->GetNextPressureSource(pressure);
    return 0.0;
}

struct ChamberSlot {
    ChamberSpec spec;
    bool active = false;
    Ventricle chamber;
    SEFluidCircuitNode* cavity = nullptr;
    SEFluidCircuitNode* external = nullptr;
    SEFluidCircuitPath* external_path = nullptr;
    SEFluidCircuitPath* inlet = nullptr;
    SEFluidCircuitPath* second_inlet = nullptr;
    SEFluidCircuitPath* outlet = nullptr;
    SEFluidCircuitPath* offset = nullptr;
    SEFluidCircuitPath* store = nullptr;
    SEFluidCircuitNode* stamp = nullptr;

    ChamberSlot(ChamberSpec s, VentricleParameters p) : spec(s), chamber(p) {}

    void bind(SEFluidCircuit& circuit, pulse::CircuitManager& manager,
              const VentricleParameters& p, SEFluidCircuitNode* offset_origin,
              bool restored, double initial_compliance, double initial_branch_pressure,
              SEFluidCircuitPath* valve = nullptr)
    {
        active = true;
        cavity = &required(circuit.GetNode(spec.cavity), spec.cavity);
        external = &required(circuit.GetNode(spec.external), spec.external);
        external_path = &required(circuit.GetPath(spec.external_path), spec.external_path);
        auto* inlet_path = circuit.GetPath(spec.inlet);
        if (!inlet_path && spec.inlet == ra_spec.inlet)
            inlet_path = manager.GetFluidPath(spec.inlet);
        inlet = valve && spec.stock_storage ? valve : &required(inlet_path, spec.inlet);
        outlet = valve && !spec.stock_storage ? valve : &required(circuit.GetPath(spec.outlet), spec.outlet);

        if (restored) {
            store = &required(circuit.GetPath(spec.stamp_storage), spec.stamp_storage);
            offset = &required(circuit.GetPath(spec.stamp_source), spec.stamp_source);
            stamp = &required(circuit.GetNode(spec.stamp_node), spec.stamp_node);
            if (&store->GetSourceNode() != cavity || &store->GetTargetNode() != stamp ||
                &offset->GetSourceNode() != offset_origin || &offset->GetTargetNode() != stamp ||
                (spec.stock_storage && circuit.GetPath(spec.stock_storage)) || stamp->HasVolume() ||
                std::abs(store->GetCompliance(compliance) * (cavity->GetPressure(pressure) -
                    stamp->GetPressure(pressure)) - (cavity->GetVolume(volume) - p.reference_volume_mL)) > 1e-7)
                throw std::runtime_error(std::string("Checkpoint ") + spec.label +
                    " topology or charge does not match the HemoLab model.");
            return;
        }


        if (manager.HasFluidNode(spec.stamp_node) || manager.HasFluidPath(spec.stamp_source) ||
            manager.HasFluidPath(spec.stamp_storage))
            throw std::runtime_error("An already integrated state must be loaded through the HemoLab checkpoint API.");

        const double v = cavity->GetVolume(volume);
        const double stamp_pressure = cavity->GetPressure(pressure) - (v - p.reference_volume_mL) / initial_compliance;
        stamp = &manager.CreateFluidNode(spec.stamp_node);
        stamp->GetPressure().SetValue(stamp_pressure, pressure);
        stamp->GetNextPressure().SetValue(stamp_pressure, pressure);
        store = &manager.CreateFluidPath(*cavity, *stamp, spec.stamp_storage);
        store->GetCompliance().SetValue(initial_compliance, compliance);
        store->GetNextCompliance().SetValue(initial_compliance, compliance);
        store->GetComplianceBaseline().SetValue(initial_compliance, compliance);
        offset = &manager.CreateFluidPath(*offset_origin, *stamp, spec.stamp_source);
        const double initial_source = stamp_pressure - initial_branch_pressure;
        offset->GetPressureSource().SetValue(initial_source, pressure);
        offset->GetNextPressureSource().SetValue(initial_source, pressure);
        offset->GetPressureSourceBaseline().SetValue(initial_source, pressure);
        if (spec.stock_storage)
            circuit.RemovePath(required(circuit.GetPath(spec.stock_storage), spec.stock_storage));
        circuit.AddNode(*stamp);
        circuit.AddPath(*store);
        circuit.AddPath(*offset);
    }

    void stamp_tangent(double phase, double guess, double gain) const
    {
        const auto law = chamber.evaluate_phase(phase, guess, gain);
        const double tangent_compliance = 1.0 / law.derivative_mmHg_per_mL;
        ValueOverride(store->GetNextCompliance(), tangent_compliance, compliance);
        ValueOverride(offset->GetNextPressureSource(),
            law.pressure_mmHg - law.derivative_mmHg_per_mL * (guess - chamber.reference_volume_mL()), pressure);
    }

    struct ResidualCheck {
        double next_volume = 0;
        double residual_mmHg = 0;
        double tangent_compliance = 0;
        ChamberLaw exact{};
    };

    ResidualCheck evaluate_residual(double phase, double gain) const
    {
        const double next = cavity->GetNextVolume(volume);
        const auto exact = chamber.evaluate_phase(phase, next, gain);
        const double p = cavity->GetNextPressure(pressure);
        const double residual = p - external->GetNextPressure(pressure) - exact.pressure_mmHg;
        if (!std::isfinite(residual))
            throw std::runtime_error(std::string("Nonfinite integrated ") + spec.label + " pressure residual.");
        return {next, residual, store->GetNextCompliance(compliance), exact};
    }

    ChamberStep verify_balance(double dt, double initial_volume, double gain,
                               double next_volume, double activation, double residual_mmHg) const
    {
        const double p = cavity->GetNextPressure(pressure);
        const double c = store->GetNextCompliance(compliance);
        const double charge = c * (p - stamp->GetNextPressure(pressure)) -
            (next_volume - chamber.reference_volume_mL());
        const double continuity = next_volume - initial_volume -
            dt * (inlet->GetNextFlow(flow) + (second_inlet ? second_inlet->GetNextFlow(flow) : 0.0) -
                  outlet->GetNextFlow(flow));
        for (double err : {charge, continuity})
            if (!std::isfinite(err) || std::abs(err) > 1e-6)
                throw std::runtime_error(std::string("Integrated circuit balance failed: ") + spec.label +
                    " charge=" + std::to_string(charge) + ", continuity=" + std::to_string(continuity));
        return {true, activation, gain, residual_mmHg, charge, continuity};
    }

    ChamberStep verify_balance(double dt, double initial_volume, double gain, const ResidualCheck& check) const
    {
        return verify_balance(dt, initial_volume, gain, check.next_volume,
                              check.exact.activation, check.residual_mmHg);
    }
};

// Native Process updates scratch values and can initialize missing current pressures/flows.
class CircuitTrial {
public:
    CircuitTrial(SEFluidCircuit& circuit,
                 const std::vector<ChamberSlot*>& active_slots,
                 SEFluidCircuitPath* shared_store = nullptr,
                 SEFluidCircuitPath* shared_offset = nullptr,
                 SEFluidCircuitPath* envelope_store = nullptr,
                 SEFluidCircuitPath* envelope_offset = nullptr)
    {
        pressures_.reserve(circuit.GetNodes().size() * 2);
        volumes_.reserve(circuit.GetNodes().size());
        flows_.reserve(circuit.GetPaths().size() * 2);
        for (auto* node : circuit.GetNodes()) {
            pressures_.emplace_back(node->GetPressure());
            pressures_.emplace_back(node->GetNextPressure());
            if (node->HasNextVolume())
                volumes_.emplace_back(node->GetNextVolume());
        }
        for (auto* path : circuit.GetPaths()) {
            flows_.emplace_back(path->GetFlow());
            flows_.emplace_back(path->GetNextFlow());
            if (path->HasNextFlowSource())
                flows_.emplace_back(path->GetNextFlowSource());
            if (path->HasNextValve() || path->HasNextPolarizedState())
                gates_.push_back({path, path->GetNextValve(), path->GetNextPolarizedState()});
        }
        for (auto* slot : active_slots) {
            slot_compliances_.emplace_back(slot->store->GetNextCompliance());
            slot_offsets_.emplace_back(slot->offset->GetNextPressureSource());
        }
        if (shared_store)
            slot_compliances_.emplace_back(shared_store->GetNextCompliance());
        if (shared_offset)
            slot_offsets_.emplace_back(shared_offset->GetNextPressureSource());
        if (envelope_store)
            slot_compliances_.emplace_back(envelope_store->GetNextCompliance());
        if (envelope_offset)
            slot_offsets_.emplace_back(envelope_offset->GetNextPressureSource());
    }

    ~CircuitTrial() { if (!accepted_) reset(); }

    void reset() const
    {
        for (const auto& p : pressures_) p.restore();
        for (const auto& v : volumes_) v.restore();
        for (const auto& f : flows_) f.restore();
        for (const auto& record : gates_) {
            record.path->SetNextValve(record.valve);
            record.path->SetNextPolarizedState(record.polarized);
        }
        for (const auto& c : slot_compliances_) c.restore();
        for (const auto& o : slot_offsets_) o.restore();
    }

    void accept() { accepted_ = true; }

private:
    struct GateState { SEFluidCircuitPath* path; eGate valve, polarized; };
    std::vector<SavedScalar<PressureUnit>> pressures_;
    std::vector<SavedScalar<VolumeUnit>> volumes_;
    std::vector<SavedScalar<VolumePerTimeUnit>> flows_;
    std::vector<GateState> gates_;
    std::vector<SavedScalar<VolumePerPressureUnit>> slot_compliances_;
    std::vector<SavedScalar<PressureUnit>> slot_offsets_;
    bool accepted_ = false;
};

void write_params(std::ostream& out, const VentricleParameters& p)
{
    out << static_cast<int>(p.passive_law) << ' ' << p.reference_volume_mL << ' '
        << p.end_systolic_elastance_mmHg_per_mL << ' ' << p.passive_scale_mmHg << ' '
        << p.passive_curvature_per_mL << ' ' << p.cycle_s << ' ' << p.systolic_fraction << ' '
        << p.linear_match_volume_mL << ' ' << p.peak_fraction << ' ' << p.activation_onset_fraction;
}

VentricleParameters read_params(std::istream& in)
{
    VentricleParameters p;
    int mode = -1;
    if (!(in >> mode >> p.reference_volume_mL >> p.end_systolic_elastance_mmHg_per_mL >> p.passive_scale_mmHg
             >> p.passive_curvature_per_mL >> p.cycle_s >> p.systolic_fraction >> p.linear_match_volume_mL
             >> p.peak_fraction >> p.activation_onset_fraction) || (mode != 0 && mode != 1))
        throw std::runtime_error("Invalid HemoLab biventricular checkpoint parameters.");
    p.passive_law = mode == 0 ? PassiveLaw::Exponential : PassiveLaw::MatchedLinear;
    const Ventricle validated(p);
    return p;
}

void write_septum(std::ostream& out, const SeptumParameters& s)
{
    out << s.end_systolic_elastance_mmHg_per_mL << ' ' << s.dead_volume_mL << ' '
        << s.reference_volume_mL << ' ' << s.passive_scale_mmHg << ' ' << s.passive_curvature_per_mL;
}

SeptumParameters read_septum(std::istream& in)
{
    SeptumParameters s;
    if (!(in >> s.end_systolic_elastance_mmHg_per_mL >> s.dead_volume_mL
             >> s.reference_volume_mL >> s.passive_scale_mmHg >> s.passive_curvature_per_mL))
        throw std::runtime_error("Invalid HemoLab septal checkpoint parameters.");
    return s;
}

void write_pericardium(std::ostream& out, const PericardiumParameters& pc)
{
    out << pc.reference_volume_mL << ' ' << pc.pressure_scale_mmHg << ' ' << pc.stiffness_per_mL;
}

PericardiumParameters read_pericardium(std::istream& in)
{
    PericardiumParameters pc;
    if (!(in >> pc.reference_volume_mL >> pc.pressure_scale_mmHg >> pc.stiffness_per_mL))
        throw std::runtime_error("Invalid HemoLab pericardial checkpoint parameters.");
    return pc;
}

double compute_effusion_volume(const SEFluidCircuitNode* peri_node, double delta_effusion_mL = 0.0)
{
    if (!peri_node || !peri_node->HasVolume())
        return 0.0;
    const double base = peri_node->HasVolumeBaseline() ? peri_node->GetVolumeBaseline(volume) : peri_node->GetVolume(volume);
    return std::max(0.0, peri_node->GetVolume(volume) + delta_effusion_mL - base);
}

} // namespace

struct PulseBiventricular::Integration {
    PhysiologyEngine& engine;
    pulse::CircuitManager& manager;
    SEFluidCircuit& circuit;
    CardiacMode mode;
    BiventricularParameters parameters;
    ChamberSlot lv;
    ChamberSlot rv;
    ChamberSlot la;
    ChamberSlot ra;
    SEFluidCircuitPath* mitral = nullptr;
    SEFluidCircuitPath* tricuspid = nullptr;
    SEFluidCircuitNode* envelope_node = nullptr;
    SEFluidCircuitPath* envelope_store = nullptr;
    SEFluidCircuitPath* envelope_offset = nullptr;
    std::vector<ChamberSlot*> active_slots;
    BiventricularMechanics mechanics;
    SEFluidCircuitNode* ground_node = nullptr;
    SEFluidCircuitNode* peri_node = nullptr;
    SEFluidCircuitPath* peri_source = nullptr;
    SEFluidCircuitNode* shared_coupling = nullptr;
    SEFluidCircuitNode* shared_stamp = nullptr;
    SEFluidCircuitPath* shared_store = nullptr;
    SEFluidCircuitPath* shared_offset = nullptr;
    double last_v_spt_mL = 2.0;
    BiventricularStep last;
    std::unique_ptr<CardiopulmonaryMechanics> respiratory;
    std::unique_ptr<ArterialMechanics> arteries;
    std::unique_ptr<CoronaryMechanics> coronary;

    bool coupled() const
    {
        return mode != CardiacMode::LVOnly && parameters.coupling != CouplingMode::Uncoupled;
    }

    bool four() const { return has_atria(mode); }

    Integration(PhysiologyEngine& e, CardiacMode m, BiventricularParameters p, bool restored)
        : engine(e), manager(dynamic_cast<pulse::Engine&>(e).GetController().GetData().GetCircuits()),
          circuit(manager.GetActiveCardiovascularCircuit()), mode(m), parameters(p),
          lv(lv_spec, p.lv), rv(rv_spec, p.rv),
          la(la_spec, p.la.wall), ra(ra_spec, p.ra.wall),
          mechanics(p.lv, p.rv, has_atria(m) ? CouplingMode::SeptumOnly : p.coupling,
                    p.septum, p.pericardium),
          last_v_spt_mL(p.septum.reference_volume_mL)
    {
        if (attachments.contains(&circuit))
            throw std::logic_error("This Pulse circuit already has a HemoLab cardiac owner.");
        if (mode == CardiacMode::LVOnly && parameters.coupling != CouplingMode::Uncoupled)
            throw std::invalid_argument("Coupled ventricular interdependence requires Biventricular mode.");
        validate_native_vascular(p.native_vascular);

        ground_node = &required(circuit.GetNode(ground_node_name), ground_node_name);
        peri_node = circuit.GetNode(pericardium_node_name);
        peri_source = circuit.GetPath(pericardium_source_path_name);

        if (four()) {
            if (p.coupling != CouplingMode::SeptumAndPericardium)
                throw std::invalid_argument("FourChamber requires septum and four-chamber pericardium.");
            validate_atrium(p.la);
            validate_atrium(p.ra);
            const auto& pc = p.four_chamber_pericardium;
            if (!(std::isfinite(pc.reference_volume_mL) && pc.reference_volume_mL > 0 &&
                  std::isfinite(pc.pressure_scale_mmHg) && pc.pressure_scale_mmHg > 0 &&
                  std::isfinite(pc.stiffness_per_mL) && pc.stiffness_per_mL > 0))
                throw std::invalid_argument("Invalid four-chamber pericardium.");
            const bool advanced = mode == CardiacMode::AdvancedVascular || mode == CardiacMode::Coronary;
            if (!advanced)
                bind_atrial_envelope(restored);
            if (mode == CardiacMode::Cardiopulmonary || advanced) {
                auto& compartments = dynamic_cast<pulse::Engine&>(engine).GetController().GetData().GetCompartments();
                respiratory = std::make_unique<CardiopulmonaryMechanics>(
                    manager, compartments, circuit, restored, advanced, p.cardiopulmonary);
                if (advanced) {
                    ArterialMechanics::validate(p.arterial);
                    arteries = std::make_unique<ArterialMechanics>(
                        manager, compartments, circuit, restored, p.arterial.dynamic_valves, p.arterial);
                    if (mode == CardiacMode::Coronary) {
                        CoronaryMechanics::validate(p.coronary);
                        auto& substances = dynamic_cast<pulse::Engine&>(engine).GetController().GetData().GetSubstances();
                        coronary = std::make_unique<CoronaryMechanics>(
                            manager, compartments, substances, circuit, restored, p.coronary);
                    }
                }
            }
            // Shared native capacitor charge must see the final chamber
            // allocation, including blood transferred to the pulmonary trunk.
            if (advanced)
                bind_atrial_envelope(restored);
            if (respiratory)
                ra.inlet = &respiratory->atrial_inflow();
            if (arteries)
                arteries->bind_valves(restored, p.arterial);
        }

        if (!coupled()) {
            const double c_lv = 1.0 / lv.chamber.evaluate_phase(1.0,
                required(circuit.GetNode(lv_spec.cavity), lv_spec.cavity).GetVolume(volume)).derivative_mmHg_per_mL;
            auto* lv_ext = &required(circuit.GetNode(lv_spec.external), lv_spec.external);
            lv.bind(circuit, manager, p.lv, lv_ext, restored, c_lv, node_pressure(lv_ext));
            active_slots.push_back(&lv);
            if (mode == CardiacMode::Biventricular) {
                const double c_rv = 1.0 / rv.chamber.evaluate_phase(1.0,
                    required(circuit.GetNode(rv_spec.cavity), rv_spec.cavity).GetVolume(volume)).derivative_mmHg_per_mL;
                auto* rv_ext = &required(circuit.GetNode(rv_spec.external), rv_spec.external);
                rv.bind(circuit, manager, p.rv, rv_ext, restored, c_rv, node_pressure(rv_ext));
                active_slots.push_back(&rv);
            } else {
                if (circuit.GetPath(rv_spec.stamp_storage) || !circuit.GetPath(rv_spec.stock_storage))
                    throw std::runtime_error("LVOnly mode requires intact stock RV storage.");
            }
            if (circuit.GetPath(shared_storage_path_name) || circuit.GetPath(shared_offset_path_name))
                throw std::runtime_error("Uncoupled mode requires absence of shared coupling paths.");
            if (!restored)
                circuit.StateChange();
            return;
        }

        // Coupled Y-network topology: LeftHeart1 -> HemoLabLVStorage -> LVStamp <- LVOffset <- SharedCouplingNode,
        // RightHeart1 -> HemoLabRVStorage -> RVStamp <- RVOffset <- SharedCouplingNode,
        // SharedCouplingNode -> HemoLabSharedStorage -> SharedStamp <- SharedOffset <- Ground.
        auto* lv_cav = &required(circuit.GetNode(lv_spec.cavity), lv_spec.cavity);
        auto* rv_cav = &required(circuit.GetNode(rv_spec.cavity), rv_spec.cavity);
        const double v_lv0 = lv_cav->GetVolume(volume);
        const double v_rv0 = rv_cav->GetVolume(volume);
        const double v_eff0 = compute_effusion_volume(peri_node);
        const auto ev0 = mechanics.evaluate(1.0, v_lv0, v_rv0, v_eff0, 1.0, 1.0, last_v_spt_mL);
        last_v_spt_mL = ev0.v_spt_mL;

        auto& shared_origin = four() ? *envelope_node : *ground_node;
        if (restored) {
            shared_coupling = &required(circuit.GetNode(shared_coupling_node_name), shared_coupling_node_name);
            shared_stamp = &required(circuit.GetNode(shared_stamp_node_name), shared_stamp_node_name);
            shared_store = &required(circuit.GetPath(shared_storage_path_name), shared_storage_path_name);
            shared_offset = &required(circuit.GetPath(shared_offset_path_name), shared_offset_path_name);
            if (&shared_store->GetSourceNode() != shared_coupling || &shared_store->GetTargetNode() != shared_stamp ||
                &shared_offset->GetSourceNode() != &shared_origin || &shared_offset->GetTargetNode() != shared_stamp ||
                shared_coupling->HasVolume() || shared_stamp->HasVolume())
                throw std::runtime_error("Checkpoint shared coupling topology does not match HemoLab model.");
            const double expected_shared_charge = (v_lv0 - p.lv.reference_volume_mL) + (v_rv0 - p.rv.reference_volume_mL);
            const double actual_shared_charge = shared_store->GetCompliance(compliance) *
                (shared_coupling->GetPressure(pressure) - shared_stamp->GetPressure(pressure));
            if (std::abs(actual_shared_charge - expected_shared_charge) > 1e-7)
                throw std::runtime_error("Checkpoint shared capacitor charge does not match HemoLab model.");
            lv.bind(circuit, manager, p.lv, shared_coupling, true, 1.0, 0.0, mitral);
            rv.bind(circuit, manager, p.rv, shared_coupling, true, 1.0, 0.0, tricuspid);
            active_slots.push_back(&lv);
            active_slots.push_back(&rv);
            return;
        }

        if (manager.HasFluidNode(shared_coupling_node_name) || manager.HasFluidNode(shared_stamp_node_name) ||
            manager.HasFluidPath(shared_storage_path_name) || manager.HasFluidPath(shared_offset_path_name))
            throw std::runtime_error("An already integrated coupled state must be loaded through HemoLab restore.");

        const double c_lv = 1.0 / ev0.e_lv_branch;
        const double c_rv = 1.0 / ev0.e_rv_branch;
        const double c_shared = 1.0 / ev0.e_shared;
        const double q_shared0 = (v_lv0 - p.lv.reference_volume_mL) + (v_rv0 - p.rv.reference_volume_mL);
        const double p_m0 = ev0.p_pcd_mmHg;
        const double p_sm0 = p_m0 - q_shared0 / c_shared;

        shared_coupling = &manager.CreateFluidNode(shared_coupling_node_name);
        shared_coupling->GetPressure().SetValue(p_m0, pressure);
        shared_coupling->GetNextPressure().SetValue(p_m0, pressure);

        shared_stamp = &manager.CreateFluidNode(shared_stamp_node_name);
        shared_stamp->GetPressure().SetValue(p_sm0, pressure);
        shared_stamp->GetNextPressure().SetValue(p_sm0, pressure);

        shared_store = &manager.CreateFluidPath(*shared_coupling, *shared_stamp, shared_storage_path_name);
        shared_store->GetCompliance().SetValue(c_shared, compliance);
        shared_store->GetNextCompliance().SetValue(c_shared, compliance);
        shared_store->GetComplianceBaseline().SetValue(c_shared, compliance);

        shared_offset = &manager.CreateFluidPath(shared_origin, *shared_stamp, shared_offset_path_name);
        const double s_m0 = p_sm0 - node_pressure(&shared_origin);
        shared_offset->GetPressureSource().SetValue(s_m0, pressure);
        shared_offset->GetNextPressureSource().SetValue(s_m0, pressure);
        shared_offset->GetPressureSourceBaseline().SetValue(s_m0, pressure);

        circuit.AddNode(*shared_coupling);
        circuit.AddNode(*shared_stamp);
        circuit.AddPath(*shared_store);
        circuit.AddPath(*shared_offset);

        lv.bind(circuit, manager, p.lv, shared_coupling, false, c_lv, p_m0, mitral);
        rv.bind(circuit, manager, p.rv, shared_coupling, false, c_rv, p_m0, tricuspid);
        active_slots.push_back(&lv);
        active_slots.push_back(&rv);
        circuit.StateChange();
    }

    struct EnvelopeLaw {
        double pressure;
        double elastance;
    };

    EnvelopeLaw envelope_law(double total) const
    {
        const auto& pc = parameters.four_chamber_pericardium;
        const double x = pc.stiffness_per_mL * (total - pc.reference_volume_mL);
        const EnvelopeLaw law{pc.pressure_scale_mmHg * std::expm1(x),
                              pc.pressure_scale_mmHg * pc.stiffness_per_mL * std::exp(x)};
        if (!std::isfinite(law.pressure) || !(law.elastance > 0) || !std::isfinite(law.elastance))
            throw std::runtime_error("Four-chamber pericardial law exceeded its finite domain.");
        return law;
    }

    SEFluidCircuitPath& bind_av_valve(const ChamberSpec& spec, const ChamberSpec& ventricle,
                                      bool restored, double resistance_value)
    {
        const std::string label = std::string("HemoLab") + spec.label;
        auto& atrium = required(circuit.GetNode(spec.cavity), spec.cavity);
        const auto& resistance = PressureTimePerVolumeUnit::mmHg_s_Per_mL;
        const auto valve_name = label + "AVValve";
        const auto resistance_name = label + "AVResistance";
        const auto junction_name = label + "AVJunction";
        if (restored) {
            auto& valve = required(circuit.GetPath(valve_name), valve_name.c_str());
            const auto& series = required(circuit.GetPath(resistance_name), resistance_name.c_str());
            if (circuit.GetPath(spec.outlet) || &series.GetSourceNode() != &atrium ||
                &series.GetTargetNode() != &valve.GetSourceNode() || valve.GetSourceNode().HasVolume() ||
                &valve.GetTargetNode() != circuit.GetNode(ventricle.cavity) ||
                series.GetResistanceBaseline(resistance) != resistance_value)
                throw std::runtime_error("Invalid AV valve checkpoint topology.");
            return valve;
        }
        auto& stock = required(circuit.GetPath(spec.outlet), spec.outlet);
        auto& junction = circuit.CreateNode(junction_name);
        junction.GetPressure().SetValue(atrium.GetPressure(pressure), pressure);
        junction.GetNextPressure().SetValue(atrium.GetNextPressure(pressure), pressure);
        auto& series = circuit.CreatePath(atrium, junction, resistance_name);
        series.GetResistanceBaseline().SetValue(resistance_value, resistance);
        series.GetResistance().SetValue(resistance_value, resistance);
        series.GetNextResistance().SetValue(resistance_value, resistance);
        auto& valve = circuit.CreatePath(junction, stock.GetTargetNode(), valve_name);
        valve.SetNextValve(stock.GetNextValve());
        valve.SetValve(stock.GetValve());
        circuit.RemovePath(stock);
        return valve;
    }

    void bind_atrial_envelope(bool restored)
    {
        mitral = &bind_av_valve(la_spec, lv_spec, restored, parameters.arterial.mitral_valve_resistance);
        tricuspid = &bind_av_valve(ra_spec, rv_spec, restored, parameters.arterial.tricuspid_valve_resistance);
        constexpr const char* envelope = "HemoLabFourChamberEnvelope";
        constexpr const char* stamp_name = "HemoLabFourChamberEnvelopeReference";
        constexpr const char* storage = "HemoLabFourChamberEnvelopeStorage";
        constexpr const char* source = "HemoLabFourChamberEnvelopeOffset";
        auto& lv_node = required(circuit.GetNode(lv_spec.cavity), lv_spec.cavity);
        auto& rv_node = required(circuit.GetNode(rv_spec.cavity), rv_spec.cavity);
        auto& la_node = required(circuit.GetNode(la_spec.cavity), la_spec.cavity);
        auto& ra_node = required(circuit.GetNode(ra_spec.cavity), ra_spec.cavity);
        la.second_inlet = &required(circuit.GetPath("RightIntermediatePulmonaryVeins1ToLeftHeart2"),
                                    "right pulmonary venous inlet to LA");
        constexpr double seed_mL = 24.0;
        constexpr double baseline_allocation_mL = 8.0;
        if (!restored) {
            for (auto pair : {std::pair{&lv_node, &la_node}, std::pair{&rv_node, &ra_node}}) {
                if (pair.second->HasVolume() || pair.second->HasNextVolume() ||
                    pair.first->GetVolume(volume) <= seed_mL || pair.first->GetNextVolume(volume) <= seed_mL ||
                    pair.first->GetVolumeBaseline(volume) <= baseline_allocation_mL)
                    throw std::runtime_error("Cannot conservatively seed atrial volume from this checkpoint.");
            }
            if (manager.HasFluidNode(envelope))
                throw std::runtime_error("Use restore for an existing four-chamber circuit.");
            // These are already nodes of the same native liquid compartment.
            // Transfer its volume internally and leave its substance masses unchanged.
            for (auto pair : {std::pair{&lv_node, &la_node}, std::pair{&rv_node, &ra_node}}) {
                IncrementOverride(pair.first->GetVolume(), -seed_mL, volume);
                IncrementOverride(pair.first->GetNextVolume(), -seed_mL, volume);
                IncrementOverride(pair.first->GetVolumeBaseline(), -baseline_allocation_mL, volume);
                pair.second->GetVolume().SetValue(seed_mL, volume);
                pair.second->GetNextVolume().SetValue(seed_mL, volume);
                pair.second->GetVolumeBaseline().SetValue(baseline_allocation_mL, volume);
            }
            auto& compartments = dynamic_cast<pulse::Engine&>(engine).GetController().GetData().GetCompartments();
            for (const char* name : {"LeftHeart", "RightHeart"})
                required(compartments.GetLiquidCompartment(name), name).GetNodeMapping().StateChange();
        }

        const double total = lv_node.GetVolume(volume) + rv_node.GetVolume(volume) +
            la_node.GetVolume(volume) + ra_node.GetVolume(volume);
        const double q = total - parameters.lv.reference_volume_mL - parameters.rv.reference_volume_mL -
            parameters.la.wall.reference_volume_mL - parameters.ra.wall.reference_volume_mL;
        const auto law = envelope_law(total + compute_effusion_volume(peri_node));
        if (restored) {
            envelope_node = &required(circuit.GetNode(envelope), envelope);
            auto& stamp = required(circuit.GetNode(stamp_name), stamp_name);
            envelope_store = &required(circuit.GetPath(storage), storage);
            envelope_offset = &required(circuit.GetPath(source), source);
            const double charge = envelope_store->GetCompliance(compliance) *
                (envelope_node->GetPressure(pressure) - stamp.GetPressure(pressure));
            if (&envelope_store->GetSourceNode() != envelope_node || &envelope_store->GetTargetNode() != &stamp ||
                &envelope_offset->GetSourceNode() != ground_node || &envelope_offset->GetTargetNode() != &stamp ||
                envelope_node->HasVolume() || stamp.HasVolume() || !std::isfinite(charge) ||
                std::abs(charge - q) > 1e-6)
                throw std::runtime_error("Invalid four-chamber envelope checkpoint topology or charge.");
        } else {
            envelope_node = &circuit.CreateNode(envelope);
            auto& stamp = circuit.CreateNode(stamp_name);
            const double p = law.pressure + node_pressure(ground_node);
            const double p_stamp = p - law.elastance * q;
            for (auto pair : {std::pair{envelope_node, p}, std::pair{&stamp, p_stamp}}) {
                pair.first->GetPressure().SetValue(pair.second, pressure);
                pair.first->GetNextPressure().SetValue(pair.second, pressure);
            }
            envelope_store = &circuit.CreatePath(*envelope_node, stamp, storage);
            envelope_store->GetCompliance().SetValue(1.0 / law.elastance, compliance);
            envelope_store->GetNextCompliance().SetValue(1.0 / law.elastance, compliance);
            envelope_store->GetComplianceBaseline().SetValue(1.0 / law.elastance, compliance);
            envelope_offset = &circuit.CreatePath(*ground_node, stamp, source);
            const double offset = p_stamp - node_pressure(ground_node);
            envelope_offset->GetPressureSource().SetValue(offset, pressure);
            envelope_offset->GetNextPressureSource().SetValue(offset, pressure);
            envelope_offset->GetPressureSourceBaseline().SetValue(offset, pressure);
        }
        la.bind(circuit, manager, parameters.la.wall, envelope_node, restored,
                1.0 / atrial_law(la.chamber, parameters.la, 1.0, la_node.GetVolume(volume), true).derivative_mmHg_per_mL,
                node_pressure(envelope_node), mitral);
        ra.bind(circuit, manager, parameters.ra.wall, envelope_node, restored,
                1.0 / atrial_law(ra.chamber, parameters.ra, 1.0, ra_node.GetVolume(volume), true).derivative_mmHg_per_mL,
                node_pressure(envelope_node), tricuspid);
        active_slots.push_back(&la);
        active_slots.push_back(&ra);
    }

    void solve(SEFluidCircuitCalculator& solver, double dt, double phase,
               double lv_gain, double rv_gain, bool arrested)
    {
        if (respiratory) {
            const double pa_scale = arteries
                ? (1.0 - parameters.arterial.pulmonary_trunk_compliance_fraction) / parameters.arterial.pulmonary_stiffness
                : 1.0;
            CardiopulmonaryMechanics::Step stamp(*respiratory, *lv.external_path, *rv.external_path,
                pa_scale, parameters.cardiopulmonary);
            if (arteries) {
                ArterialMechanics::Step vascular(*arteries, parameters.arterial, stamp.sample.mediastinal_mmHg, dt);
                if (coronary) {
                    if (parameters.coronary.contractility_feedback) {
                        lv_gain *= coronary->contractility_modifier(0, parameters.coronary.max_contractility_reduction);
                        rv_gain *= coronary->contractility_modifier(1, parameters.coronary.max_contractility_reduction);
                    }
                    const double ground = node_pressure(ground_node);
                    CoronaryMechanics::Step perfusion(*coronary, parameters.coronary,
                        {node_pressure(lv.external) - ground + node_pressure(envelope_node) - ground,
                         node_pressure(rv.external) - ground + node_pressure(envelope_node) - ground},
                        {node_pressure(lv.cavity) - ground, node_pressure(rv.cavity) - ground});
                    solve_coupled(solver, dt, phase, lv_gain, rv_gain, arrested, &stamp, &vascular, &perfusion);
                    perfusion.accept();
                    coronary->advance_tone(parameters.coronary, last.coronary, dt);
                    if (parameters.coronary.energetics) {
                        const auto mechanical_input = [&](const ChamberSlot& wall, const ChamberStep& step,
                                                          double free_volume, double transmural, const VentricleParameters& p) {
                            const double distension = std::max(0.0, free_volume - p.reference_volume_mL);
                            double passive = 0;
                            if (distension > 0) {
                                if (p.passive_law == PassiveLaw::Exponential) {
                                    const double b = p.passive_curvature_per_mL;
                                    passive = p.passive_scale_mmHg * (std::expm1(b * distension) / b - distension);
                                } else {
                                    const auto law = wall.chamber.evaluate_phase(1, free_volume);
                                    passive = 0.5 * distension * law.passive_mmHg;
                                }
                            }
                            const double activated_elastic_energy = 0.5 * p.end_systolic_elastance_mmHg_per_mL *
                                step.inotropy_gain * distension * distension;
                            return CoronaryMechanicalInput{wall.cavity->GetNextVolume(volume), transmural,
                                step.activation * std::max(0.0, activated_elastic_energy - passive),
                                step.activation, step.inotropy_gain};
                        };
                        coronary->advance_energetics(parameters.coronary, last.coronary, {
                            mechanical_input(lv, last.lv, last.v_lvf_mL, last.p_tm_lv_mmHg, parameters.lv),
                            mechanical_input(rv, last.rv, last.v_rvf_mL, last.p_tm_rv_mmHg, parameters.rv)}, phase, dt);
                    }
                } else {
                    solve_coupled(solver, dt, phase, lv_gain, rv_gain, arrested, &stamp, &vascular);
                }
                last.arteries = vascular.sample;
                vascular.accept();
                last.respiratory = stamp.sample;
                stamp.accept();
                return;
            }
            solve_coupled(solver, dt, phase, lv_gain, rv_gain, arrested, &stamp);
            last.respiratory = stamp.sample;
            stamp.accept();
            return;
        }
        if (coupled()) {
            solve_coupled(solver, dt, phase, lv_gain, rv_gain, arrested);
            return;
        }
        solve_uncoupled(solver, dt, phase, lv_gain, rv_gain);
    }

    void solve_uncoupled(SEFluidCircuitCalculator& solver, double dt, double phase,
                         double lv_gain, double rv_gain)
    {
        const auto start = std::chrono::steady_clock::now();
        CircuitTrial trial(circuit, active_slots);
        auto finite_storage = [](const SEFluidCircuitNode& n) {
            return n.HasVolume() && n.HasNextVolume() &&
                std::isfinite(n.GetVolume(volume)) && std::isfinite(n.GetNextVolume(volume));
        };
        double presolve_change = 0;
        for (const auto* node : circuit.GetNodes())
            if (finite_storage(*node))
                presolve_change += node->GetNextVolume(volume) - node->GetVolume(volume);

        const std::array<double, 2> gains{lv_gain, rv_gain};
        std::array<double, 2> initials{lv.cavity->GetVolume(volume),
                                       rv.active ? rv.cavity->GetVolume(volume) : 0.0};
        std::array<double, 2> guesses = initials;
        std::array<ChamberSlot::ResidualCheck, 2> checks{};

        constexpr int max_trials = 32;
        for (int attempt = 1; attempt <= max_trials; ++attempt) {
            for (size_t i = 0; i < active_slots.size(); ++i)
                active_slots[i]->stamp_tangent(phase, guesses[i], gains[i]);

            solver.Process(circuit, dt);

            bool converged = true;
            for (size_t i = 0; i < active_slots.size(); ++i) {
                checks[i] = active_slots[i]->evaluate_residual(phase, gains[i]);
                if (std::abs(checks[i].residual_mmHg) > 1e-8)
                    converged = false;
            }
            if (!converged) {
                trial.reset();
                for (size_t i = 0; i < active_slots.size(); ++i) {
                    const double v0 = active_slots[i]->chamber.reference_volume_mL();
                    const double next = checks[i].next_volume;
                    const double step = next - guesses[i];
                    if (next <= 0.5 * v0 || std::abs(step) > 40.0) {
                        const double clamped = std::clamp(guesses[i] + 0.5 * step,
                            std::max(0.5 * v0, 1.0), guesses[i] + 40.0);
                        guesses[i] = clamped;
                    } else {
                        guesses[i] = next;
                    }
                }
                continue;
            }

            const ChamberStep lv_step = lv.verify_balance(dt, initials[0], gains[0], checks[0]);
            const ChamberStep rv_step = rv.active
                ? rv.verify_balance(dt, initials[1], gains[1], checks[1])
                : ChamberStep{};

            double stored_change = 0;
            double finite_storage_transfer = 0;
            for (const auto* node : circuit.GetNodes())
                if (finite_storage(*node))
                    stored_change += node->GetNextVolume(volume) - node->GetVolume(volume);
            for (const auto* path : circuit.GetPaths())
                if (path->HasNextCompliance()) {
                    const int net = finite_storage(path->GetSourceNode()) - finite_storage(path->GetTargetNode());
                    if (net != 0)
                        finite_storage_transfer += net * dt * path->GetNextFlow(flow);
                }
            const double storage_error = stored_change - presolve_change - finite_storage_transfer;
            if (!std::isfinite(storage_error) || std::abs(storage_error) > 1e-6)
                throw std::runtime_error("Integrated circuit balance failed: aggregate=" +
                    std::to_string(storage_error) + ", stored=" + std::to_string(stored_change) +
                    ", stamp=" + std::to_string(finite_storage_transfer));

            const double v_eff = compute_effusion_volume(peri_node,
                (peri_node && peri_node->HasNextVolume())
                    ? (peri_node->GetNextVolume(volume) - peri_node->GetVolume(volume)) : 0.0);
            const double p_ext_lv = node_next_pressure(lv.external);
            const double p_ext_rv = rv.active ? node_next_pressure(rv.external) : 0.0;
            const double p_tm_lv = checks[0].exact.pressure_mmHg;
            const double p_tm_rv = rv.active ? checks[1].exact.pressure_mmHg : 0.0;

            last = {};
            last.trials = attempt;
            last.phase = phase;
            last.lv = lv_step;
            last.rv = rv_step;
            last.circuit_storage_error_mL = storage_error;
            last.pre_solve_storage_delta_mL = presolve_change;
            last.solve_wall_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            last.coupling = parameters.coupling;
            last.v_lvf_mL = checks[0].next_volume;
            last.v_rvf_mL = rv.active ? checks[1].next_volume : 0.0;
            last.p_spt_mmHg = rv.active ? (p_tm_lv - p_tm_rv) : 0.0;
            last.v_effusion_mL = v_eff;
            last.v_pcd_mL = last.v_lvf_mL + last.v_rvf_mL + v_eff;
            last.p_ext_lv_mmHg = p_ext_lv;
            last.p_ext_rv_mmHg = p_ext_rv;
            last.p_tm_lv_mmHg = p_tm_lv;
            last.p_tm_rv_mmHg = p_tm_rv;
            last.j_ll_mmHg_per_mL = checks[0].exact.derivative_mmHg_per_mL;
            last.j_rr_mmHg_per_mL = rv.active ? checks[1].exact.derivative_mmHg_per_mL : 0.0;
            trial.accept();
            return;
        }
        throw std::runtime_error("Integrated biventricular solver exhausted 32 constitutive trials.");
    }

    void solve_coupled(SEFluidCircuitCalculator& solver, double dt, double phase,
                       double lv_gain, double rv_gain, bool arrested,
                       CardiopulmonaryMechanics::Step* lung_storage = nullptr,
                       ArterialMechanics::Step* arterial_storage = nullptr,
                       CoronaryMechanics::Step* coronary_storage = nullptr)
    {
        const auto start = std::chrono::steady_clock::now();
        CircuitTrial trial(circuit, active_slots, shared_store, shared_offset, envelope_store, envelope_offset);
        auto finite_storage = [](const SEFluidCircuitNode& n) {
            return n.HasVolume() && n.HasNextVolume() &&
                std::isfinite(n.GetVolume(volume)) && std::isfinite(n.GetNextVolume(volume));
        };
        double presolve_change = 0;
        for (const auto* node : circuit.GetNodes())
            if (finite_storage(*node))
                presolve_change += node->GetNextVolume(volume) - node->GetVolume(volume);

        // Effusion inflow is prescribed on GroundToPericardium1 before solver.Process.
        double q_eff = 0.0;
        if (peri_source && peri_source->HasNextFlowSource())
            q_eff = peri_source->GetNextFlowSource(flow);
        const double v_eff_next = compute_effusion_volume(peri_node, dt * q_eff);

        const double p_ext_lv_expected = external_source_pressure(lv.external_path);
        const double p_ext_rv_expected = external_source_pressure(rv.external_path);
        const double v0_lv = lv.chamber.reference_volume_mL();
        const double v0_rv = rv.chamber.reference_volume_mL();

        const double v_lv_init = lv.cavity->GetVolume(volume);
        const double v_rv_init = rv.cavity->GetVolume(volume);
        const double v_la_init = four() ? la.cavity->GetVolume(volume) : 0;
        const double v_ra_init = four() ? ra.cavity->GetVolume(volume) : 0;
        double guess_la = v_la_init;
        double guess_ra = v_ra_init;
        const double chamber_v0 = v0_lv + v0_rv + la.chamber.reference_volume_mL() + ra.chamber.reference_volume_mL();
        auto stamp_atrium = [&](const ChamberSlot& slot, const AtrialParameters& p, double guess, double ext) {
            const auto law = atrial_law(slot.chamber, p, phase, guess, arrested);
            ValueOverride(slot.store->GetNextCompliance(), 1.0 / law.derivative_mmHg_per_mL, compliance);
            ValueOverride(slot.offset->GetNextPressureSource(), ext + law.pressure_mmHg -
                law.derivative_mmHg_per_mL * (guess - slot.chamber.reference_volume_mL()), pressure);
        };

        double guess_lv = v_lv_init;
        double guess_rv = v_rv_init;
        double hint_spt = last_v_spt_mL;

        const int max_trials = lung_storage ? 48 : 32;
        double chamber_residual = 0;
        for (int attempt = 1; attempt <= max_trials; ++attempt) {
            const auto ev_guess = mechanics.evaluate(
                phase, guess_lv, guess_rv, v_eff_next, lv_gain, rv_gain, hint_spt);
            hint_spt = ev_guess.v_spt_mL;

            const double c_lv = 1.0 / ev_guess.e_lv_branch;
            const double c_rv = 1.0 / ev_guess.e_rv_branch;
            const double c_shared = 1.0 / ev_guess.e_shared;

            const double s_m = ev_guess.p_pcd_mmHg -
                ev_guess.e_shared * ((guess_lv - v0_lv) + (guess_rv - v0_rv));
            const double s_l = p_ext_lv_expected + ev_guess.p_tm_lv_mmHg -
                ev_guess.e_lv_branch * (guess_lv - v0_lv);
            const double s_r = p_ext_rv_expected + ev_guess.p_tm_rv_mmHg -
                ev_guess.e_rv_branch * (guess_rv - v0_rv);

            ValueOverride(lv.store->GetNextCompliance(), c_lv, compliance);
            ValueOverride(rv.store->GetNextCompliance(), c_rv, compliance);
            ValueOverride(shared_store->GetNextCompliance(), c_shared, compliance);
            ValueOverride(lv.offset->GetNextPressureSource(), s_l, pressure);
            ValueOverride(rv.offset->GetNextPressureSource(), s_r, pressure);
            ValueOverride(shared_offset->GetNextPressureSource(), s_m, pressure);

            if (four()) {
                const double total = guess_lv + guess_rv + guess_la + guess_ra;
                const auto pc = envelope_law(total + v_eff_next);
                ValueOverride(envelope_store->GetNextCompliance(), 1.0 / pc.elastance, compliance);
                ValueOverride(envelope_offset->GetNextPressureSource(),
                    pc.pressure - pc.elastance * (total - chamber_v0), pressure);
                stamp_atrium(la, parameters.la, guess_la, p_ext_lv_expected);
                stamp_atrium(ra, parameters.ra, guess_ra, p_ext_rv_expected);
            }

            if (lung_storage)
                lung_storage->stamp_storage();
            if (arterial_storage)
                arterial_storage->stamp_storage();
            solver.Process(circuit, dt);
            const bool arterial_converged = !arterial_storage || arterial_storage->check_storage(dt);
            const bool pulmonary_converged = !lung_storage || lung_storage->check_storage();

            const double v_lv_next = lv.cavity->GetNextVolume(volume);
            const double v_rv_next = rv.cavity->GetNextVolume(volume);
            const double p_gnd_next = node_next_pressure(ground_node);
            const double p_lv_next = lv.cavity->GetNextPressure(pressure) - p_gnd_next;
            const double p_rv_next = rv.cavity->GetNextPressure(pressure) - p_gnd_next;
            const double p_ext_lv_next = node_next_pressure(lv.external) - p_gnd_next;
            const double p_ext_rv_next = node_next_pressure(rv.external) - p_gnd_next;

            const double v_eff_actual = compute_effusion_volume(peri_node,
                (peri_node && peri_node->HasNextVolume())
                    ? (peri_node->GetNextVolume(volume) - peri_node->GetVolume(volume)) : 0.0);

            const auto ev_exact = mechanics.evaluate(
                phase, v_lv_next, v_rv_next, v_eff_actual, lv_gain, rv_gain, ev_guess.v_spt_mL);

            const double next_la = four() ? la.cavity->GetNextVolume(volume) : 0.0;
            const double next_ra = four() ? ra.cavity->GetNextVolume(volume) : 0.0;
            const double total = v_lv_next + v_rv_next + next_la + next_ra;
            const auto envelope = four() ? envelope_law(total + v_eff_actual) : EnvelopeLaw{};
            const double pc = envelope.pressure;
            const double res_lv = (p_lv_next - p_ext_lv_next) - ev_exact.p_lv_rel_mmHg - pc;
            const double res_rv = (p_rv_next - p_ext_rv_next) - ev_exact.p_rv_rel_mmHg - pc;
            ChamberLaw law_la{};
            ChamberLaw law_ra{};
            double res_la = 0;
            double res_ra = 0;
            if (four()) {
                law_la = atrial_law(la.chamber, parameters.la, phase, next_la, arrested);
                law_ra = atrial_law(ra.chamber, parameters.ra, phase, next_ra, arrested);
                res_la = la.cavity->GetNextPressure(pressure) - p_gnd_next - p_ext_lv_next - pc - law_la.pressure_mmHg;
                res_ra = ra.cavity->GetNextPressure(pressure) - p_gnd_next - p_ext_rv_next - pc - law_ra.pressure_mmHg;
            }
            if (!std::isfinite(res_lv) || !std::isfinite(res_rv) || !std::isfinite(res_la) || !std::isfinite(res_ra))
                throw std::runtime_error("Nonfinite integrated coupled ventricular pressure residual.");

            chamber_residual = std::max({std::abs(res_lv), std::abs(res_rv), std::abs(res_la), std::abs(res_ra)});
            if (!pulmonary_converged || !arterial_converged || chamber_residual > 1e-8) {
                trial.reset();
                const double relax = attempt > 10 ? 0.5 : 1.0;
                const double min_lv = std::max(0.5 * v0_lv, 5.0);
                const double min_rv = std::max(0.5 * v0_rv, 5.0);
                const double step_lv = std::clamp(relax * (v_lv_next - guess_lv), -30.0, 30.0);
                const double step_rv = std::clamp(relax * (v_rv_next - guess_rv), -30.0, 30.0);
                guess_lv = std::max(min_lv, guess_lv + step_lv);
                guess_rv = std::max(min_rv, guess_rv + step_rv);
                guess_la += relax * (next_la - guess_la);
                guess_ra += relax * (next_ra - guess_ra);
                hint_spt = ev_exact.v_spt_mL;
                continue;
            }

            if (std::abs(ev_exact.septal_residual_mmHg) > 1e-9)
                throw std::runtime_error("Integrated circuit balance failed: septal residual=" +
                    std::to_string(ev_exact.septal_residual_mmHg));

            const ChamberStep lv_step = lv.verify_balance(
                dt, v_lv_init, lv_gain, v_lv_next, ev_exact.lv_activation, res_lv);
            const ChamberStep rv_step = rv.verify_balance(
                dt, v_rv_init, rv_gain, v_rv_next, ev_exact.rv_activation, res_rv);

            ChamberStep la_step{};
            ChamberStep ra_step{};
            double envelope_error = 0;
            if (four()) {
                la_step = la.verify_balance(dt, v_la_init, parameters.la.contraction_fraction,
                                            next_la, law_la.activation, res_la);
                ra_step = ra.verify_balance(dt, v_ra_init, parameters.ra.contraction_fraction,
                                            next_ra, law_ra.activation, res_ra);
                envelope_error = envelope_store->GetNextCompliance(compliance) *
                    (envelope_node->GetNextPressure(pressure) - envelope_store->GetTargetNode().GetNextPressure(pressure)) -
                    (total - chamber_v0);
                if (!std::isfinite(envelope_error) || std::abs(envelope_error) > 1e-6)
                    throw std::runtime_error("Integrated circuit balance failed: four-chamber envelope charge.");
            }

            const double shared_charge = shared_store->GetNextCompliance(compliance) *
                (shared_coupling->GetNextPressure(pressure) - shared_stamp->GetNextPressure(pressure)) -
                ((v_lv_next - v0_lv) + (v_rv_next - v0_rv));
            if (!std::isfinite(shared_charge) || std::abs(shared_charge) > 1e-6)
                throw std::runtime_error("Integrated circuit balance failed: shared charge=" +
                    std::to_string(shared_charge));

            if (peri_node && peri_node->HasNextVolume()) {
                const double peri_err = std::abs(v_eff_actual - v_eff_next);
                if (!std::isfinite(peri_err) || peri_err > 1e-6)
                    throw std::runtime_error("Integrated circuit balance failed: pericardium volume mismatch=" +
                        std::to_string(peri_err));
            }

            double stored_change = 0;
            double finite_storage_transfer = 0;
            for (const auto* node : circuit.GetNodes())
                if (finite_storage(*node))
                    stored_change += node->GetNextVolume(volume) - node->GetVolume(volume);
            for (const auto* path : circuit.GetPaths())
                if (path->HasNextCompliance()) {
                    const int net = finite_storage(path->GetSourceNode()) - finite_storage(path->GetTargetNode());
                    if (net != 0)
                        finite_storage_transfer += net * dt * path->GetNextFlow(flow);
                }
            const double storage_error = stored_change - presolve_change - finite_storage_transfer;
            if (!std::isfinite(storage_error) || std::abs(storage_error) > 1e-6)
                throw std::runtime_error("Integrated circuit balance failed: aggregate=" +
                    std::to_string(storage_error) + ", stored=" + std::to_string(stored_change) +
                    ", stamp=" + std::to_string(finite_storage_transfer));

            if (respiratory)
                respiratory->verify_pending_storage();

            const auto perfusion = coronary_storage ? coronary_storage->inspect(dt) : CoronarySample{};
            last_v_spt_mL = ev_exact.v_spt_mL;
            last = {};
            last.trials = attempt;
            last.phase = phase;
            last.coronary = perfusion;
            last.lv = lv_step;
            last.rv = rv_step;
            last.circuit_storage_error_mL = storage_error;
            last.pre_solve_storage_delta_mL = presolve_change;
            last.solve_wall_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            last.coupling = parameters.coupling;
            last.v_spt_mL = ev_exact.v_spt_mL;
            last.v_lvf_mL = ev_exact.v_lvf_mL;
            last.v_rvf_mL = ev_exact.v_rvf_mL;
            last.p_spt_mmHg = ev_exact.p_spt_mmHg;
            last.septal_residual_mmHg = ev_exact.septal_residual_mmHg;
            last.septal_iterations = ev_exact.septal_iterations;
            last.v_effusion_mL = v_eff_actual;
            last.v_pcd_mL = four() ? total + v_eff_actual : ev_exact.v_pcd_mL;
            last.p_pcd_mmHg = four() ? pc : ev_exact.p_pcd_mmHg;
            last.la = la_step;
            last.ra = ra_step;
            last.p_tm_la_mmHg = law_la.pressure_mmHg;
            last.p_tm_ra_mmHg = law_ra.pressure_mmHg;
            last.atrioventricular_envelope_charge_error_mL = envelope_error;
            last.p_ext_lv_mmHg = p_ext_lv_next;
            last.p_ext_rv_mmHg = p_ext_rv_next;
            last.p_tm_lv_mmHg = ev_exact.p_tm_lv_mmHg;
            last.p_tm_rv_mmHg = ev_exact.p_tm_rv_mmHg;
            last.shared_charge_error_mL = shared_charge;
            last.j_ll_mmHg_per_mL = ev_exact.j_ll + envelope.elastance;
            last.j_rr_mmHg_per_mL = ev_exact.j_rr + envelope.elastance;
            last.j_lr_mmHg_per_mL = ev_exact.j_lr + envelope.elastance;
            trial.accept();
            return;
        }
        std::ostringstream error;
        error << "Integrated coupled solver exhausted " << max_trials << " constitutive trials. Chamber error " << chamber_residual;
        if (arterial_storage)
            error << ", arterial wall/charge/continuity errors " << arterial_storage->sample.wall_error_mmHg
                  << '/' << arterial_storage->sample.charge_error_mL << '/' << arterial_storage->sample.continuity_error_mL;
        if (lung_storage)
            error << ", pulmonary wall/charge errors " << lung_storage->sample.vascular_law_error_mmHg
                  << '/' << lung_storage->sample.vascular_charge_error_mL;
        throw std::runtime_error(error.str());
    }
};

PulseBiventricular::PulseBiventricular(PhysiologyEngine& engine, CardiacMode mode,
                                       BiventricularParameters parameters)
    : PulseBiventricular(engine, mode, parameters, false) {}

PulseBiventricular::PulseBiventricular(PhysiologyEngine& engine, CardiacMode mode,
                                       BiventricularParameters parameters, bool restored)
    : integration_(std::make_unique<Integration>(engine, mode, parameters, restored))
{
    attachments.emplace(&integration_->circuit, this);
}

PulseBiventricular::~PulseBiventricular() { attachments.erase(&integration_->circuit); }

CardiacMode PulseBiventricular::mode() const { return integration_->mode; }
CouplingMode PulseBiventricular::coupling_mode() const { return integration_->parameters.coupling; }
const BiventricularStep& PulseBiventricular::diagnostics() const { return integration_->last; }
const BiventricularParameters& PulseBiventricular::parameters() const { return integration_->parameters; }

void PulseBiventricular::set_lv_parameters(VentricleParameters parameters)
{
    if (parameters.reference_volume_mL != integration_->parameters.lv.reference_volume_mL)
        throw std::invalid_argument("Changing LV reference volume requires explicit charge-preserving migration.");
    integration_->mechanics.set_lv_parameters(parameters);
    integration_->lv.chamber = Ventricle(parameters);
    integration_->parameters.lv = parameters;
}

void PulseBiventricular::set_rv_parameters(VentricleParameters parameters)
{
    if (integration_->mode == CardiacMode::LVOnly)
        throw std::logic_error("RV parameters cannot be set in LVOnly mode.");
    if (parameters.reference_volume_mL != integration_->parameters.rv.reference_volume_mL)
        throw std::invalid_argument("Changing RV reference volume requires explicit charge-preserving migration.");
    integration_->mechanics.set_rv_parameters(parameters);
    integration_->rv.chamber = Ventricle(parameters);
    integration_->parameters.rv = parameters;
}

void PulseBiventricular::set_cardiopulmonary_parameters(CardiopulmonaryParameters parameters)
{
    if (!integration_->respiratory)
        throw std::logic_error("Cardiopulmonary parameters require Cardiopulmonary or later mode.");
    CardiopulmonaryMechanics::validate(parameters);
    if (parameters.caval_compliance_mL_per_mmHg != integration_->parameters.cardiopulmonary.caval_compliance_mL_per_mmHg ||
        parameters.caval_allocation_mL != integration_->parameters.cardiopulmonary.caval_allocation_mL)
        throw std::invalid_argument("Caval thoracic volume and compliance must be configured before attachment.");
    integration_->parameters.cardiopulmonary = parameters;
}

void PulseBiventricular::set_native_vascular_parameters(NativeVascularParameters parameters)
{
    validate_native_vascular(parameters);
    integration_->parameters.native_vascular = parameters;
}

void PulseBiventricular::set_arterial_parameters(ArterialParameters p)
{
    if (!integration_->arteries)
        throw std::logic_error("Arterial parameters require AdvancedVascular mode.");
    ArterialMechanics::validate(p);
    if (p.dynamic_valves != integration_->parameters.arterial.dynamic_valves)
        throw std::invalid_argument("Valve topology is selected at attachment or checkpoint load.");
    if (p.systemic_compliance_fractions != integration_->parameters.arterial.systemic_compliance_fractions ||
        p.pulmonary_trunk_compliance_fraction != integration_->parameters.arterial.pulmonary_trunk_compliance_fraction ||
        p.wall_nonlinearity_gain != integration_->parameters.arterial.wall_nonlinearity_gain)
        throw std::invalid_argument("Arterial wall distribution and nonlinearity must be configured at attachment.");
    integration_->arteries->apply_mutable_parameters(p);
    integration_->parameters.arterial = p;
}

void PulseBiventricular::set_coronary_parameters(CoronaryParameters p)
{
    if (!integration_->coronary)
        throw std::logic_error("Coronary parameters require Coronary mode.");
    CoronaryMechanics::validate(p);
    if (p.lv_territory_fraction != integration_->parameters.coronary.lv_territory_fraction ||
        p.feeder_fraction != integration_->parameters.coronary.feeder_fraction ||
        p.storage_compliance_mL_per_mmHg != integration_->parameters.coronary.storage_compliance_mL_per_mmHg)
        throw std::invalid_argument("Coronary bed volume split, feeder fraction, and compliance must be configured at attachment.");
    integration_->parameters.coronary = p;
}

void PulseBiventricular::set_atrial_parameters(bool left, AtrialParameters parameters)
{
    if (!integration_->four())
        throw std::logic_error("Atrial parameters require FourChamber mode.");
    validate_atrium(parameters);
    auto& p = left ? integration_->parameters.la : integration_->parameters.ra;
    if (parameters.wall.reference_volume_mL != p.wall.reference_volume_mL)
        throw std::invalid_argument("Changing atrial reference volume requires explicit charge-preserving migration.");
    auto& slot = left ? integration_->la : integration_->ra;
    slot.chamber = Ventricle(parameters.wall);
    p = parameters;
}

void PulseBiventricular::set_septum_parameters(SeptumParameters parameters)
{
    if (integration_->mode == CardiacMode::LVOnly)
        throw std::logic_error("Septum parameters cannot be set in LVOnly mode.");
    integration_->mechanics.set_septum_parameters(parameters);
    integration_->parameters.septum = parameters;
}

void PulseBiventricular::set_pericardium_parameters(PericardiumParameters parameters)
{
    if (integration_->mode == CardiacMode::LVOnly)
        throw std::logic_error("Pericardium parameters cannot be set in LVOnly mode.");
    integration_->mechanics.set_pericardium_parameters(parameters);
    integration_->parameters.pericardium = parameters;
}

bool PulseBiventricular::attached(const SEFluidCircuit& circuit)
{
    if (attachments.contains(&circuit))
        return true;
    if (circuit.GetPath(lv_spec.stamp_storage) || circuit.GetPath(rv_spec.stamp_storage) ||
        circuit.GetPath(shared_storage_path_name))
        throw std::runtime_error("Integrated cardiac graph requires a HemoLab owner on the engine thread.");
    return false;
}

bool PulseBiventricular::owns_lv(const SEFluidCircuit& circuit)
{
    return attached(circuit) && attachments.at(&circuit)->integration_->lv.active;
}

bool PulseBiventricular::owns_rv(const SEFluidCircuit& circuit)
{
    return attached(circuit) && attachments.at(&circuit)->integration_->rv.active;
}

double PulseBiventricular::systemic_resistance_scale(const SEFluidCircuit& circuit)
{
    const auto it = attachments.find(&circuit);
    return it == attachments.end() ? 1.0 : it->second->integration_->parameters.native_vascular.systemic_resistance_scale;
}

double PulseBiventricular::pulmonary_resistance_scale(const SEFluidCircuit& circuit)
{
    const auto it = attachments.find(&circuit);
    return it == attachments.end() ? 1.0 : it->second->integration_->parameters.native_vascular.pulmonary_resistance_scale;
}

double PulseBiventricular::venous_compliance_scale(const SEFluidCircuit& circuit)
{
    const auto it = attachments.find(&circuit);
    return it == attachments.end() ? 1.0 : it->second->integration_->parameters.native_vascular.venous_compliance_scale;
}

double PulseBiventricular::native_pulmonary_resistance(const SEFluidCircuit& circuit, const SEFluidCircuitPath& path)
{
    if (owns_cardiopulmonary(circuit))
        return attachments.at(&circuit)->integration_->respiratory->native_capillary_resistance(path);
    return path.GetResistance(PressureTimePerVolumeUnit::mmHg_s_Per_mL);
}

void PulseBiventricular::commit_cardiopulmonary_controls(const SEFluidCircuit& circuit)
{
    if (owns_cardiopulmonary(circuit)) {
        auto& integration = *attachments.at(&circuit)->integration_;
        integration.respiratory->commit_native_controls();
        if (integration.arteries)
            integration.arteries->commit_native_controls();
    }
}

bool PulseBiventricular::owns_cardiopulmonary(const SEFluidCircuit& circuit)
{
    return attached(circuit) && attachments.at(&circuit)->integration_->respiratory != nullptr;
}

bool PulseBiventricular::owns_advanced_arteries(const SEFluidCircuit& circuit)
{
    return attached(circuit) && attachments.at(&circuit)->integration_->arteries != nullptr;
}

bool PulseBiventricular::owns_myocardial_oxygen(const SEFluidCircuit& circuit)
{
    return attached(circuit) && attachments.at(&circuit)->integration_->coronary &&
        attachments.at(&circuit)->integration_->parameters.coronary.energetics;
}

double PulseBiventricular::myocardial_oxygen_use_g(const SEFluidCircuit& circuit, double available_g, double dt)
{
    auto& integration = *attachments.at(&circuit)->integration_;
    return integration.coronary->consume_oxygen(integration.parameters.coronary, integration.last.coronary, available_g, dt);
}

bool PulseBiventricular::owns_pericardium(const SEFluidCircuit& circuit)
{
    if (!attached(circuit))
        return false;
    const auto& integ = *attachments.at(&circuit)->integration_;
    return integ.mode != CardiacMode::LVOnly && mode_has_pericardium(integ.parameters.coupling);
}

void PulseBiventricular::solve(SEFluidCircuit& circuit, SEFluidCircuitCalculator& calculator,
                               double dt, double phase,
                               double lv_inotropy_gain, double rv_inotropy_gain, bool arrested)
{
    attachments.at(&circuit)->integration_->solve(calculator, dt, phase, lv_inotropy_gain, rv_inotropy_gain, arrested);
}

void PulseBiventricular::record_transport(SEFluidCircuit& circuit, TracerInventory before, TracerInventory after)
{
    auto& last = attachments.at(&circuit)->integration_->last;
    last.sodium_transport_delta_mg = after.sodium_mg - before.sodium_mg;
    last.hemoglobin_transport_delta_mg = after.hemoglobin_mg - before.hemoglobin_mg;
    last.oxygen_transport_delta_mmol = after.oxygen_mmol - before.oxygen_mmol;
}

void PulseBiventricular::record_myocardial_oxygen_sink(const SEFluidCircuit& circuit, double residual_g)
{
    attachments.at(&circuit)->integration_->last.myocardial_oxygen_sink_residual_g = residual_g;
}

void PulseBiventricular::save(const std::filesystem::path& file) const
{
    std::string native_state;
    if (!integration_->engine.SerializeToString(native_state, eSerializationFormat::JSON))
        throw std::runtime_error("Pulse could not serialize the integrated biventricular state.");
    const auto& p = parameters();
    const auto temporary = file.string() + ".tmp";
    std::ofstream out(temporary, std::ios::binary);
    const bool use_v7 = has_phase4a_extensions(p);
    const auto* tag = use_v7 ? checkpoint_tag_v7 :
        (integration_->coronary ? checkpoint_tag_v6 : integration_->arteries ? checkpoint_tag_v5 :
        (integration_->respiratory ? checkpoint_tag_v4 : (integration_->four() ? checkpoint_tag_v3 : checkpoint_tag_v2)));
    out << tag << '\n' << std::setprecision(17)
        << static_cast<int>(mode()) << ' ' << static_cast<int>(p.coupling) << ' ';
    write_params(out, p.lv);
    out << ' ';
    write_params(out, p.rv);
    out << ' ';
    write_septum(out, p.septum);
    out << ' ';
    write_pericardium(out, p.pericardium);
    if (integration_->four()) {
        for (const auto* a : {&p.la, &p.ra}) {
            out << ' ';
            write_params(out, a->wall);
            out << ' ' << a->onset_before_ventricular_cycle << ' ' << a->contraction_fraction;
        }
        out << ' ';
        write_pericardium(out, p.four_chamber_pericardium);
    }
    if (integration_->arteries)
        out << ' ' << p.arterial.systemic_stiffness << ' ' << p.arterial.pulmonary_stiffness << ' ' << p.arterial.dynamic_valves;
    if (integration_->coronary) {
        out << ' ' << p.coronary.compression << ' ' << p.coronary.autoregulation << ' ' << p.coronary.energetics << ' ' << p.coronary.contractility_feedback
            << ' ' << p.coronary.inlet_resistance_multiplier[0] << ' ' << p.coronary.inlet_resistance_multiplier[1];
    }
    if (use_v7) {
        out << ' ' << p.native_vascular.systemic_resistance_scale << ' ' << p.native_vascular.pulmonary_resistance_scale
            << ' ' << p.native_vascular.venous_compliance_scale
            << ' ' << p.cardiopulmonary.collapse_weight << ' ' << p.cardiopulmonary.waterfall_leak
            << ' ' << p.cardiopulmonary.caval_compliance_mL_per_mmHg << ' ' << p.cardiopulmonary.caval_allocation_mL
            << ' ' << p.cardiopulmonary.extra_alveolar_exponent << ' ' << p.cardiopulmonary.alveolar_exponent
            << ' ' << p.arterial.aortic_valve_resistance << ' ' << p.arterial.pulmonary_valve_resistance
            << ' ' << p.arterial.mitral_valve_resistance << ' ' << p.arterial.tricuspid_valve_resistance;
        for (double x : p.arterial.dynamic_valve_open_resistance) out << ' ' << x;
        for (double x : p.arterial.dynamic_valve_opening_s) out << ' ' << x;
        for (double x : p.arterial.dynamic_valve_closing_s) out << ' ' << x;
        out << ' ' << p.arterial.dynamic_valve_gradient_scale_mmHg
            << ' ' << p.arterial.systemic_axial_resistance_scale << ' ' << p.arterial.abdominal_native_resistance_fraction
            << ' ' << p.arterial.pulmonary_native_resistance_fraction << ' ' << p.arterial.systemic_inertance_scale
            << ' ' << p.arterial.pulmonary_inertance_scale;
        for (double x : p.arterial.systemic_compliance_fractions) out << ' ' << x;
        out << ' ' << p.arterial.pulmonary_trunk_compliance_fraction << ' ' << p.arterial.wall_nonlinearity_gain
            << ' ' << p.coronary.lv_territory_fraction << ' ' << p.coronary.resistance_scale
            << ' ' << p.coronary.feeder_fraction << ' ' << p.coronary.minimum_tone << ' ' << p.coronary.maximum_tone
            << ' ' << p.coronary.compression_fraction[0] << ' ' << p.coronary.compression_fraction[1]
            << ' ' << p.coronary.storage_compliance_mL_per_mmHg << ' ' << p.coronary.reference_perfusion_mmHg
            << ' ' << p.coronary.pva_o2_slope_mL_per_mmHg_mL
            << ' ' << p.coronary.excitation_o2_per_beat_mL[0] << ' ' << p.coronary.excitation_o2_per_beat_mL[1]
            << ' ' << p.coronary.basal_o2_mL_per_s[0] << ' ' << p.coronary.basal_o2_mL_per_s[1]
            << ' ' << p.coronary.demand_reference_mL_per_s[0] << ' ' << p.coronary.demand_reference_mL_per_s[1]
            << ' ' << p.coronary.metabolic_demand_gain << ' ' << p.coronary.metabolic_extraction_gain
            << ' ' << p.coronary.extraction_setpoint << ' ' << p.coronary.max_metabolic_dilation
            << ' ' << p.coronary.max_extraction << ' ' << p.coronary.deficit_threshold
            << ' ' << p.coronary.max_contractility_reduction << ' ' << p.coronary.deficit_rise_tau_s
            << ' ' << p.coronary.deficit_recovery_tau_s;
    }
    if (integration_->coronary)
        integration_->coronary->write(out);
    out << '\n' << native_state;
    out.close();
    if (!out)
        throw std::runtime_error("Could not write integrated biventricular checkpoint.");
    std::filesystem::rename(temporary, file);
}

std::unique_ptr<PulseBiventricular> PulseBiventricular::restore(PhysiologyEngine& engine,
                                                                const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::string tag;
    if (!std::getline(in, tag) || (tag != checkpoint_tag_v1 && tag != checkpoint_tag_v2 &&
                                    tag != checkpoint_tag_v3 && tag != checkpoint_tag_v4 &&
                                    tag != checkpoint_tag_v5 && tag != checkpoint_tag_v6 &&
                                    tag != checkpoint_tag_v7))
        throw std::runtime_error("Invalid HemoLab biventricular checkpoint header.");

    int mode_int = 0;
    int coupling_int = static_cast<int>(CouplingMode::Uncoupled);
    if (!(in >> mode_int) ||
        (mode_int != static_cast<int>(CardiacMode::LVOnly) &&
         mode_int != static_cast<int>(CardiacMode::Biventricular) &&
         mode_int != static_cast<int>(CardiacMode::FourChamber) &&
         mode_int != static_cast<int>(CardiacMode::Cardiopulmonary) &&
         mode_int != static_cast<int>(CardiacMode::AdvancedVascular) &&
         mode_int != static_cast<int>(CardiacMode::Coronary)) ||
        (tag != checkpoint_tag_v7 &&
         (((mode_int == static_cast<int>(CardiacMode::Coronary)) != (tag == checkpoint_tag_v6)) ||
          ((mode_int == static_cast<int>(CardiacMode::AdvancedVascular)) != (tag == checkpoint_tag_v5)) ||
          ((mode_int == static_cast<int>(CardiacMode::Cardiopulmonary)) != (tag == checkpoint_tag_v4)) ||
          ((mode_int == static_cast<int>(CardiacMode::FourChamber)) != (tag == checkpoint_tag_v3)))))
        throw std::runtime_error("Invalid HemoLab biventricular checkpoint cardiac mode.");

    if (tag != checkpoint_tag_v1) {
        if (!(in >> coupling_int) || coupling_int < 0 || coupling_int > 3)
            throw std::runtime_error("Invalid HemoLab biventricular checkpoint coupling mode.");
    }

    const auto m = static_cast<CardiacMode>(mode_int);
    const bool is_four = has_atria(m);
    const bool is_adv = m == CardiacMode::AdvancedVascular || m == CardiacMode::Coronary;
    const bool is_cor = m == CardiacMode::Coronary;

    BiventricularParameters p;
    p.coupling = static_cast<CouplingMode>(coupling_int);
    p.lv = read_params(in);
    p.rv = read_params(in);
    if (tag != checkpoint_tag_v1) {
        p.septum = read_septum(in);
        p.pericardium = read_pericardium(in);
    }
    if (tag == checkpoint_tag_v3 || tag == checkpoint_tag_v4 || tag == checkpoint_tag_v5 ||
        tag == checkpoint_tag_v6 || (tag == checkpoint_tag_v7 && is_four)) {
        for (auto* a : {&p.la, &p.ra}) {
            a->wall = read_params(in);
            if (!(in >> a->onset_before_ventricular_cycle >> a->contraction_fraction))
                throw std::runtime_error("Invalid atrial checkpoint parameters.");
            validate_atrium(*a);
        }
        p.four_chamber_pericardium = read_pericardium(in);
    }
    if (tag == checkpoint_tag_v5 || tag == checkpoint_tag_v6 || (tag == checkpoint_tag_v7 && is_adv)) {
        if (!(in >> p.arterial.systemic_stiffness >> p.arterial.pulmonary_stiffness >> p.arterial.dynamic_valves))
            throw std::runtime_error("Invalid advanced arterial checkpoint parameters.");
    }
    if (tag == checkpoint_tag_v6 || (tag == checkpoint_tag_v7 && is_cor)) {
        if (!(in >> p.coronary.compression >> p.coronary.autoregulation >> p.coronary.energetics
                 >> p.coronary.contractility_feedback >> p.coronary.inlet_resistance_multiplier[0]
                 >> p.coronary.inlet_resistance_multiplier[1]))
            throw std::runtime_error("Invalid coronary checkpoint parameters.");
    }
    if (tag == checkpoint_tag_v7) {
        if (!(in >> p.native_vascular.systemic_resistance_scale >> p.native_vascular.pulmonary_resistance_scale
                 >> p.native_vascular.venous_compliance_scale
                 >> p.cardiopulmonary.collapse_weight >> p.cardiopulmonary.waterfall_leak
                 >> p.cardiopulmonary.caval_compliance_mL_per_mmHg >> p.cardiopulmonary.caval_allocation_mL
                 >> p.cardiopulmonary.extra_alveolar_exponent >> p.cardiopulmonary.alveolar_exponent
                 >> p.arterial.aortic_valve_resistance >> p.arterial.pulmonary_valve_resistance
                 >> p.arterial.mitral_valve_resistance >> p.arterial.tricuspid_valve_resistance))
            throw std::runtime_error("Invalid v7 vascular checkpoint parameters.");
        for (double& x : p.arterial.dynamic_valve_open_resistance) if (!(in >> x)) throw std::runtime_error("Invalid v7 valve open R.");
        for (double& x : p.arterial.dynamic_valve_opening_s) if (!(in >> x)) throw std::runtime_error("Invalid v7 valve opening tau.");
        for (double& x : p.arterial.dynamic_valve_closing_s) if (!(in >> x)) throw std::runtime_error("Invalid v7 valve closing tau.");
        if (!(in >> p.arterial.dynamic_valve_gradient_scale_mmHg
                 >> p.arterial.systemic_axial_resistance_scale >> p.arterial.abdominal_native_resistance_fraction
                 >> p.arterial.pulmonary_native_resistance_fraction >> p.arterial.systemic_inertance_scale
                 >> p.arterial.pulmonary_inertance_scale))
            throw std::runtime_error("Invalid v7 arterial checkpoint parameters.");
        for (double& x : p.arterial.systemic_compliance_fractions) if (!(in >> x)) throw std::runtime_error("Invalid v7 compliance fractions.");
        if (!(in >> p.arterial.pulmonary_trunk_compliance_fraction >> p.arterial.wall_nonlinearity_gain
                 >> p.coronary.lv_territory_fraction >> p.coronary.resistance_scale
                 >> p.coronary.feeder_fraction >> p.coronary.minimum_tone >> p.coronary.maximum_tone
                 >> p.coronary.compression_fraction[0] >> p.coronary.compression_fraction[1]
                 >> p.coronary.storage_compliance_mL_per_mmHg >> p.coronary.reference_perfusion_mmHg
                 >> p.coronary.pva_o2_slope_mL_per_mmHg_mL
                 >> p.coronary.excitation_o2_per_beat_mL[0] >> p.coronary.excitation_o2_per_beat_mL[1]
                 >> p.coronary.basal_o2_mL_per_s[0] >> p.coronary.basal_o2_mL_per_s[1]
                 >> p.coronary.demand_reference_mL_per_s[0] >> p.coronary.demand_reference_mL_per_s[1]
                 >> p.coronary.metabolic_demand_gain >> p.coronary.metabolic_extraction_gain
                 >> p.coronary.extraction_setpoint >> p.coronary.max_metabolic_dilation
                 >> p.coronary.max_extraction >> p.coronary.deficit_threshold
                 >> p.coronary.max_contractility_reduction >> p.coronary.deficit_rise_tau_s
                 >> p.coronary.deficit_recovery_tau_s))
            throw std::runtime_error("Invalid v7 coronary checkpoint parameters.");
    }
    validate_native_vascular(p.native_vascular);
    CardiopulmonaryMechanics::validate(p.cardiopulmonary);
    if (is_adv)
        ArterialMechanics::validate(p.arterial);
    if (is_cor)
        CoronaryMechanics::validate(p.coronary);

    std::string coronary_state;
    if (is_cor)
        std::getline(in, coronary_state);
    else if (in.get() != '\n')
        throw std::runtime_error("Malformed HemoLab biventricular checkpoint header terminator.");

    const std::string native_state((std::istreambuf_iterator<char>(in)), {});
    if (!engine.SerializeFromString(native_state, eSerializationFormat::JSON))
        throw std::runtime_error("Pulse could not load native state from HemoLab checkpoint.");
    auto restored = std::unique_ptr<PulseBiventricular>(new PulseBiventricular(engine, m, p, true));
    if (restored->integration_->coronary) {
        std::istringstream input(coronary_state);
        restored->integration_->coronary->read(input);
    }
    return restored;
}

std::unique_ptr<PulseBiventricular> PulseBiventricular::initialize_fresh(
    PhysiologyEngine& engine,
    const SEPatientConfiguration& patient_configuration,
    CardiacMode mode,
    BiventricularParameters parameters,
    const SEDataRequestManager* drMgr)
{
    auto& pe = dynamic_cast<pulse::Engine&>(engine);
    auto& controller = pe.GetController();
    std::unique_ptr<PulseBiventricular> attached_owner;
    struct HookGuard {
        pulse::Controller& c;
        ~HookGuard() { c.SetPreStabilizationHook(nullptr); }
    } guard{controller};

    controller.SetPreStabilizationHook([&]() {
        // Ensure ventricular cavities hold sufficient blood volume for four-chamber/trunk transfers
        // if TuneCircuit stopped near end-systole.
        auto& circuit = controller.GetData().GetCircuits().GetActiveCardiovascularCircuit();
        auto* lv_n = circuit.GetNode(lv_spec.cavity);
        auto* rv_n = circuit.GetNode(rv_spec.cavity);
        const double min_lv = has_atria(mode) ? 30.0 : 5.0;
        const double min_rv = has_atria(mode) ? ((mode == CardiacMode::AdvancedVascular || mode == CardiacMode::Coronary) ? 46.0 : 30.0) : 5.0;
        for (int k = 0; k < 400; ++k) {
            if ((!lv_n || lv_n->GetVolume(volume) > min_lv) && (!rv_n || rv_n->GetVolume(volume) > min_rv))
                break;
            if (!controller.AdvanceModelTime())
                throw std::runtime_error("Native pre-attachment stabilization step failed.");
        }
        attached_owner = std::make_unique<PulseBiventricular>(engine, mode, parameters);
    });

    if (!engine.InitializeEngine(patient_configuration, drMgr))
        throw std::runtime_error("Pulse InitializeEngine failed during HemoLab fresh initialization.");
    if (!attached_owner)
        throw std::runtime_error("Pre-stabilization hook did not attach HemoLab physiology.");
    return attached_owner;
}

} // namespace hemolab::cardiac
