#include "PulseBiventricular.h"

#include "engine/PulseEngine.h"
#include "engine/common/Engine.h"
#include "engine/common/controller/Controller.h"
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
#include <string>
#include <unordered_map>
#include <vector>

namespace hemolab::cardiac {
namespace {

const auto& pressure = PressureUnit::mmHg;
const auto& volume = VolumeUnit::mL;
const auto& flow = VolumePerTimeUnit::mL_Per_s;
const auto& compliance = VolumePerPressureUnit::mL_Per_mmHg;
const char* checkpoint_tag_v1 = "HemoLab-Biv-v1-Pulse-6c0843d9";
const char* checkpoint_tag_v2 = "HemoLab-Biv-v2-Pulse-6c0843d9";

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
    SEFluidCircuitPath* outlet = nullptr;
    SEFluidCircuitPath* offset = nullptr;
    SEFluidCircuitPath* store = nullptr;
    SEFluidCircuitNode* stamp = nullptr;

    ChamberSlot(ChamberSpec s, VentricleParameters p) : spec(s), chamber(p) {}

    void bind(SEFluidCircuit& circuit, pulse::CircuitManager& manager,
              const VentricleParameters& p, SEFluidCircuitNode* offset_origin,
              bool restored, double initial_compliance, double initial_branch_pressure)
    {
        active = true;
        cavity = &required(circuit.GetNode(spec.cavity), spec.cavity);
        external = &required(circuit.GetNode(spec.external), spec.external);
        external_path = &required(circuit.GetPath(spec.external_path), spec.external_path);
        inlet = &required(circuit.GetPath(spec.inlet), spec.inlet);
        outlet = &required(circuit.GetPath(spec.outlet), spec.outlet);

        if (restored) {
            store = &required(circuit.GetPath(spec.stamp_storage), spec.stamp_storage);
            offset = &required(circuit.GetPath(spec.stamp_source), spec.stamp_source);
            stamp = &required(circuit.GetNode(spec.stamp_node), spec.stamp_node);
            if (&store->GetSourceNode() != cavity || &store->GetTargetNode() != stamp ||
                &offset->GetSourceNode() != offset_origin || &offset->GetTargetNode() != stamp ||
                circuit.GetPath(spec.stock_storage) || stamp->HasVolume() ||
                std::abs(store->GetCompliance(compliance) * (cavity->GetPressure(pressure) -
                    stamp->GetPressure(pressure)) - (cavity->GetVolume(volume) - p.reference_volume_mL)) > 1e-7)
                throw std::runtime_error(std::string("Checkpoint ") + spec.label +
                    " topology or charge does not match the HemoLab model.");
            return;
        }

        auto& stock = required(circuit.GetPath(spec.stock_storage), spec.stock_storage);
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
        circuit.RemovePath(stock);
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
            dt * (inlet->GetNextFlow(flow) - outlet->GetNextFlow(flow));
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
                 SEFluidCircuitPath* shared_offset = nullptr)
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

    bool coupled() const
    {
        return mode == CardiacMode::Biventricular && parameters.coupling != CouplingMode::Uncoupled;
    }

    Integration(PhysiologyEngine& e, CardiacMode m, BiventricularParameters p, bool restored)
        : engine(e), manager(dynamic_cast<pulse::Engine&>(e).GetController().GetData().GetCircuits()),
          circuit(manager.GetActiveCardiovascularCircuit()), mode(m), parameters(p),
          lv(lv_spec, p.lv), rv(rv_spec, p.rv),
          mechanics(p.lv, p.rv, p.coupling, p.septum, p.pericardium),
          last_v_spt_mL(p.septum.reference_volume_mL)
    {
        if (attachments.contains(&circuit))
            throw std::logic_error("This Pulse circuit already has a HemoLab cardiac owner.");
        if (mode == CardiacMode::LVOnly && parameters.coupling != CouplingMode::Uncoupled)
            throw std::invalid_argument("Coupled ventricular interdependence requires Biventricular mode.");

        ground_node = &required(circuit.GetNode(ground_node_name), ground_node_name);
        peri_node = circuit.GetNode(pericardium_node_name);
        peri_source = circuit.GetPath(pericardium_source_path_name);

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

        if (restored) {
            shared_coupling = &required(circuit.GetNode(shared_coupling_node_name), shared_coupling_node_name);
            shared_stamp = &required(circuit.GetNode(shared_stamp_node_name), shared_stamp_node_name);
            shared_store = &required(circuit.GetPath(shared_storage_path_name), shared_storage_path_name);
            shared_offset = &required(circuit.GetPath(shared_offset_path_name), shared_offset_path_name);
            if (&shared_store->GetSourceNode() != shared_coupling || &shared_store->GetTargetNode() != shared_stamp ||
                &shared_offset->GetSourceNode() != ground_node || &shared_offset->GetTargetNode() != shared_stamp ||
                shared_coupling->HasVolume() || shared_stamp->HasVolume())
                throw std::runtime_error("Checkpoint shared coupling topology does not match HemoLab model.");
            const double expected_shared_charge = (v_lv0 - p.lv.reference_volume_mL) + (v_rv0 - p.rv.reference_volume_mL);
            const double actual_shared_charge = shared_store->GetCompliance(compliance) *
                (shared_coupling->GetPressure(pressure) - shared_stamp->GetPressure(pressure));
            if (std::abs(actual_shared_charge - expected_shared_charge) > 1e-7)
                throw std::runtime_error("Checkpoint shared capacitor charge does not match HemoLab model.");
            lv.bind(circuit, manager, p.lv, shared_coupling, true, 1.0, 0.0);
            rv.bind(circuit, manager, p.rv, shared_coupling, true, 1.0, 0.0);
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

        shared_offset = &manager.CreateFluidPath(*ground_node, *shared_stamp, shared_offset_path_name);
        const double s_m0 = p_sm0 - node_pressure(ground_node);
        shared_offset->GetPressureSource().SetValue(s_m0, pressure);
        shared_offset->GetNextPressureSource().SetValue(s_m0, pressure);
        shared_offset->GetPressureSourceBaseline().SetValue(s_m0, pressure);

        circuit.AddNode(*shared_coupling);
        circuit.AddNode(*shared_stamp);
        circuit.AddPath(*shared_store);
        circuit.AddPath(*shared_offset);

        lv.bind(circuit, manager, p.lv, shared_coupling, false, c_lv, p_m0);
        rv.bind(circuit, manager, p.rv, shared_coupling, false, c_rv, p_m0);
        active_slots.push_back(&lv);
        active_slots.push_back(&rv);
        circuit.StateChange();
    }

    void solve(SEFluidCircuitCalculator& solver, double dt, double phase,
               double lv_gain, double rv_gain)
    {
        if (coupled()) {
            solve_coupled(solver, dt, phase, lv_gain, rv_gain);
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
                       double lv_gain, double rv_gain)
    {
        const auto start = std::chrono::steady_clock::now();
        CircuitTrial trial(circuit, active_slots, shared_store, shared_offset);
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
        double guess_lv = v_lv_init;
        double guess_rv = v_rv_init;
        double hint_spt = last_v_spt_mL;

        constexpr int max_trials = 32;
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

            solver.Process(circuit, dt);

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

            const double res_lv = (p_lv_next - p_ext_lv_next) - ev_exact.p_lv_rel_mmHg;
            const double res_rv = (p_rv_next - p_ext_rv_next) - ev_exact.p_rv_rel_mmHg;
            if (!std::isfinite(res_lv) || !std::isfinite(res_rv))
                throw std::runtime_error("Nonfinite integrated coupled ventricular pressure residual.");

            if (std::abs(res_lv) > 1e-8 || std::abs(res_rv) > 1e-8) {
                trial.reset();
                const double relax = attempt > 10 ? 0.5 : 1.0;
                const double min_lv = std::max(0.5 * v0_lv, 5.0);
                const double min_rv = std::max(0.5 * v0_rv, 5.0);
                const double step_lv = std::clamp(relax * (v_lv_next - guess_lv), -30.0, 30.0);
                const double step_rv = std::clamp(relax * (v_rv_next - guess_rv), -30.0, 30.0);
                guess_lv = std::max(min_lv, guess_lv + step_lv);
                guess_rv = std::max(min_rv, guess_rv + step_rv);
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

            last_v_spt_mL = ev_exact.v_spt_mL;
            last = {};
            last.trials = attempt;
            last.phase = phase;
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
            last.v_pcd_mL = ev_exact.v_pcd_mL;
            last.p_pcd_mmHg = ev_exact.p_pcd_mmHg;
            last.p_ext_lv_mmHg = p_ext_lv_next;
            last.p_ext_rv_mmHg = p_ext_rv_next;
            last.p_tm_lv_mmHg = ev_exact.p_tm_lv_mmHg;
            last.p_tm_rv_mmHg = ev_exact.p_tm_rv_mmHg;
            last.shared_charge_error_mL = shared_charge;
            last.j_ll_mmHg_per_mL = ev_exact.j_ll;
            last.j_rr_mmHg_per_mL = ev_exact.j_rr;
            last.j_lr_mmHg_per_mL = ev_exact.j_lr;
            trial.accept();
            return;
        }
        throw std::runtime_error("Integrated coupled biventricular solver exhausted 32 constitutive trials.");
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
    if (integration_->mode != CardiacMode::Biventricular)
        throw std::logic_error("RV parameters cannot be set in LVOnly mode.");
    if (parameters.reference_volume_mL != integration_->parameters.rv.reference_volume_mL)
        throw std::invalid_argument("Changing RV reference volume requires explicit charge-preserving migration.");
    integration_->mechanics.set_rv_parameters(parameters);
    integration_->rv.chamber = Ventricle(parameters);
    integration_->parameters.rv = parameters;
}

void PulseBiventricular::set_septum_parameters(SeptumParameters parameters)
{
    if (integration_->mode != CardiacMode::Biventricular)
        throw std::logic_error("Septum parameters cannot be set in LVOnly mode.");
    integration_->mechanics.set_septum_parameters(parameters);
    integration_->parameters.septum = parameters;
}

void PulseBiventricular::set_pericardium_parameters(PericardiumParameters parameters)
{
    if (integration_->mode != CardiacMode::Biventricular)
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

bool PulseBiventricular::owns_pericardium(const SEFluidCircuit& circuit)
{
    if (!attached(circuit))
        return false;
    const auto& integ = *attachments.at(&circuit)->integration_;
    return integ.mode == CardiacMode::Biventricular && mode_has_pericardium(integ.parameters.coupling);
}

void PulseBiventricular::solve(SEFluidCircuit& circuit, SEFluidCircuitCalculator& calculator,
                               double dt, double phase,
                               double lv_inotropy_gain, double rv_inotropy_gain)
{
    attachments.at(&circuit)->integration_->solve(calculator, dt, phase, lv_inotropy_gain, rv_inotropy_gain);
}

void PulseBiventricular::record_transport(SEFluidCircuit& circuit, TracerInventory before, TracerInventory after)
{
    auto& last = attachments.at(&circuit)->integration_->last;
    last.sodium_transport_delta_mg = after.sodium_mg - before.sodium_mg;
    last.hemoglobin_transport_delta_mg = after.hemoglobin_mg - before.hemoglobin_mg;
}

void PulseBiventricular::save(const std::filesystem::path& file) const
{
    std::string native_state;
    if (!integration_->engine.SerializeToString(native_state, eSerializationFormat::JSON))
        throw std::runtime_error("Pulse could not serialize the integrated biventricular state.");
    const auto& p = parameters();
    const auto temporary = file.string() + ".tmp";
    std::ofstream out(temporary, std::ios::binary);
    out << checkpoint_tag_v2 << '\n' << std::setprecision(17)
        << static_cast<int>(mode()) << ' ' << static_cast<int>(p.coupling) << ' ';
    write_params(out, p.lv);
    out << ' ';
    write_params(out, p.rv);
    out << ' ';
    write_septum(out, p.septum);
    out << ' ';
    write_pericardium(out, p.pericardium);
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
    if (!std::getline(in, tag) || (tag != checkpoint_tag_v1 && tag != checkpoint_tag_v2))
        throw std::runtime_error("Invalid HemoLab biventricular checkpoint header.");

    int mode_int = 0;
    int coupling_int = static_cast<int>(CouplingMode::Uncoupled);
    if (!(in >> mode_int) ||
        (mode_int != static_cast<int>(CardiacMode::LVOnly) &&
         mode_int != static_cast<int>(CardiacMode::Biventricular)))
        throw std::runtime_error("Invalid HemoLab biventricular checkpoint cardiac mode.");

    if (tag == checkpoint_tag_v2) {
        if (!(in >> coupling_int) || coupling_int < 0 || coupling_int > 3)
            throw std::runtime_error("Invalid HemoLab biventricular checkpoint coupling mode.");
    }

    BiventricularParameters p;
    p.coupling = static_cast<CouplingMode>(coupling_int);
    p.lv = read_params(in);
    p.rv = read_params(in);
    if (tag == checkpoint_tag_v2) {
        p.septum = read_septum(in);
        p.pericardium = read_pericardium(in);
    }
    if (in.get() != '\n')
        throw std::runtime_error("Malformed HemoLab biventricular checkpoint header terminator.");

    const std::string native_state((std::istreambuf_iterator<char>(in)), {});
    if (!engine.SerializeFromString(native_state, eSerializationFormat::JSON))
        throw std::runtime_error("Pulse could not load native state from HemoLab checkpoint.");
    const auto m = mode_int == static_cast<int>(CardiacMode::LVOnly)
        ? CardiacMode::LVOnly : CardiacMode::Biventricular;
    return std::unique_ptr<PulseBiventricular>(new PulseBiventricular(engine, m, p, true));
}

} // namespace hemolab::cardiac
