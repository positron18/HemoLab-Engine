#include "ArterialMechanics.h"

#include "engine/common/controller/CircuitManager.h"
#include "cdm/circuit/fluid/SEFluidCircuit.h"
#include "cdm/compartment/SECompartmentManager.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/compartment/fluid/SELiquidCompartmentLink.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace hemolab::cardiac {
namespace {

const auto& mmHg = PressureUnit::mmHg;
const auto& mL = VolumeUnit::mL;
const auto& flow = VolumePerTimeUnit::mL_Per_s;
const auto& resistance = PressureTimePerVolumeUnit::mmHg_s_Per_mL;
const auto& compliance = VolumePerPressureUnit::mL_Per_mmHg;
const auto& inertance = PressureTimeSquaredPerVolumeUnit::mmHg_s2_Per_mL;
constexpr double closed_conductance = 1e-8;

double valve_opening(double minimum_r, double r)
{
    return std::sqrt(std::clamp((minimum_r / r - closed_conductance) / (1 - closed_conductance), 0.0, 1.0));
}

double valve_resistance(double minimum_r, double opening)
{
    return minimum_r / (closed_conductance + (1 - closed_conductance) * opening * opening);
}

template<class T>
T& required(T* pointer, const std::string& name)
{
    if (!pointer)
        throw std::runtime_error("Missing native arterial element: " + name);
    return *pointer;
}

void transfer_volume(SEFluidCircuitNode& from, SEFluidCircuitNode& to, double transfer, double baseline)
{
    if (!(from.GetVolume(mL) > transfer) || !(from.GetNextVolume(mL) > transfer) ||
        !(from.GetVolumeBaseline(mL) > baseline))
        throw std::runtime_error("Unable to allocate existing arterial blood volume: " + to.GetName());
    IncrementOverride(from.GetVolume(), -transfer, mL);
    IncrementOverride(from.GetNextVolume(), -transfer, mL);
    IncrementOverride(from.GetVolumeBaseline(), -baseline, mL);
    to.GetVolume().SetValue(transfer, mL);
    to.GetNextVolume().SetValue(transfer, mL);
    to.GetVolumeBaseline().SetValue(baseline, mL);
}

void seed_pressure(SEFluidCircuitNode& node, const SEFluidCircuitNode& source)
{
    ValueOverride(node.GetPressure(), source.GetPressure(mmHg), mmHg);
    ValueOverride(node.GetNextPressure(), source.GetNextPressure(mmHg), mmHg);
}

void set_resistance(SEFluidCircuitPath& path, double r)
{
    path.GetResistanceBaseline().SetValue(r, resistance);
    path.GetResistance().SetValue(r, resistance);
    path.GetNextResistance().SetValue(r, resistance);
}

void set_inertance(SEFluidCircuitPath& path, double l, double q)
{
    path.GetInertanceBaseline().SetValue(l, inertance);
    path.GetInertance().SetValue(l, inertance);
    path.GetNextInertance().SetValue(l, inertance);
    path.GetFlow().SetValue(q, flow);
    path.GetNextFlow().SetValue(q, flow);
}

} // namespace

ArterialWall arterial_wall(double v, double vref, double pref, double cref, double g)
{
    if (!(std::isfinite(v) && v > 0 && std::isfinite(vref) && vref > 0 &&
          std::isfinite(cref) && cref > 0 && std::isfinite(pref) &&
          std::isfinite(g) && g > 0 && g <= 2.0))
        throw std::invalid_argument("Invalid arterial pressure–volume law input.");
    const double x = v / vref;
    const double x2 = x * x;
    return {pref + vref / cref * (g * (1 - 1 / x) + g * (x2 * x2 - 1)),
            (g / x2 + (4.0 * g) * x2 * x) / cref};
}

void ArterialMechanics::validate(const ArterialParameters& values)
{
    for (double x : {values.systemic_stiffness, values.pulmonary_stiffness,
                     values.aortic_valve_resistance, values.pulmonary_valve_resistance,
                     values.mitral_valve_resistance, values.tricuspid_valve_resistance,
                     values.dynamic_valve_gradient_scale_mmHg,
                     values.systemic_axial_resistance_scale,
                     values.systemic_inertance_scale,
                     values.pulmonary_inertance_scale,
                     values.wall_nonlinearity_gain})
        if (!(std::isfinite(x) && x > 0))
            throw std::invalid_argument("Arterial scalar parameters must be finite and positive.");
    if (!(std::isfinite(values.abdominal_native_resistance_fraction) &&
          values.abdominal_native_resistance_fraction > 0 &&
          values.abdominal_native_resistance_fraction <= 2.0) ||
        !(std::isfinite(values.pulmonary_native_resistance_fraction) &&
          values.pulmonary_native_resistance_fraction > 0 &&
          values.pulmonary_native_resistance_fraction <= 2.0) ||
        !(std::isfinite(values.pulmonary_trunk_compliance_fraction) &&
          values.pulmonary_trunk_compliance_fraction > 0.01 &&
          values.pulmonary_trunk_compliance_fraction < 0.8))
        throw std::invalid_argument("Arterial fraction parameters out of bounds.");
    double sum = 0;
    for (double f : values.systemic_compliance_fractions) {
        if (!(std::isfinite(f) && f > 0))
            throw std::invalid_argument("Systemic compliance fractions must be positive.");
        sum += f;
    }
    if (std::abs(sum - 1.0) > 1e-6)
        throw std::invalid_argument("Systemic compliance fractions must sum to 1.0.");
    for (unsigned i = 0; i < 4; ++i) {
        if (!(std::isfinite(values.dynamic_valve_open_resistance[i]) && values.dynamic_valve_open_resistance[i] > 0 &&
              std::isfinite(values.dynamic_valve_opening_s[i]) && values.dynamic_valve_opening_s[i] > 0 &&
              std::isfinite(values.dynamic_valve_closing_s[i]) && values.dynamic_valve_closing_s[i] > 0))
            throw std::invalid_argument("Dynamic valve parameters must be finite and positive.");
    }
}

ArterialMechanics::ArterialMechanics(pulse::CircuitManager& manager, SECompartmentManager& compartments,
                                     SEFluidCircuit& circuit, bool restored, bool dynamic_valves,
                                     const ArterialParameters& parameters)
    : dynamic_valves_(dynamic_valves), circuit_(circuit)
{
    auto node = [&](const std::string& name) -> SEFluidCircuitNode& {
        return required(circuit.GetNode(name), name);
    };
    auto path = [&](const std::string& name) -> SEFluidCircuitPath& {
        return required(circuit.GetPath(name), name);
    };
    auto added_node = [&](const std::string& name, const SEFluidCircuitNode& seed) -> SEFluidCircuitNode& {
        if (restored)
            return node(name);
        auto& new_node = circuit.CreateNode(name);
        seed_pressure(new_node, seed);
        return new_node;
    };
    auto added_path = [&](const std::string& name, SEFluidCircuitNode& from,
                          SEFluidCircuitNode& to) -> SEFluidCircuitPath& {
        if (!restored)
            return circuit.CreatePath(from, to, name);
        auto& existing = path(name);
        if (&existing.GetSourceNode() != &from || &existing.GetTargetNode() != &to)
            throw std::runtime_error("Invalid advanced arterial topology: " + name);
        return existing;
    };

    auto& ground = node("Ground");
    auto& abdominal = node("Aorta1");
    auto& outlet = node("Aorta2");
    auto& aortic_junction = node("Aorta3");
    auto& abdominal_reference = node("Aorta4");
    auto& systemic = required(compartments.GetLiquidCompartment("Aorta"), "Aorta");
    auto& rv = node("RightHeart1");
    auto& right_heart = required(compartments.GetLiquidCompartment("RightHeart"), "RightHeart");
    auto& pulmonary_outlet = node("MainPulmonaryArteries1");

    native_aortic_compliance_ = &required(manager.GetFluidPath("Aorta1ToAorta4"), "Aorta1ToAorta4");
    adjustable_axial_resistances_[0] = &path("Aorta3ToAorta1");

    auto& thoracic_reference = added_node("HemoLabArterialPleuralReference", ground);
    thoracic_ref_ = &added_path("HemoLabArterialPleuralSource", ground, thoracic_reference);
    if (!restored) {
        thoracic_ref_->GetPressureSourceBaseline().SetValue(0, mmHg);
        thoracic_ref_->GetPressureSource().SetValue(0, mmHg);
        thoracic_ref_->GetNextPressureSource().SetValue(0, mmHg);
    }
    auto& root = added_node("HemoLabAorticRoot", outlet);
    auto& proximal = added_node("HemoLabProximalAorta", abdominal);
    auto& descending = added_node("HemoLabDescendingThoracicAorta", abdominal);
    auto& trunk = added_node("HemoLabPulmonaryTrunk", pulmonary_outlet);
    auto& peripheral = added_node("HemoLabPeripheralArtery", abdominal);
    auto& leg = node("LeftLeg1");
    native_leg_resistance_ = &required(manager.GetFluidPath("Aorta1ToLeftLeg1"), "Aorta1ToLeftLeg1");
    active_leg_resistance_ = &added_path("HemoLabPeripheralArteryToLeftLeg1", peripheral, leg);
    auto& leg_link = required(compartments.GetLiquidLink("AortaToLeftLeg"), "AortaToLeftLeg");
    auto& valve_aorta = added_path("HemoLabAorticValveLoss", outlet, root);
    auto& valve_pulmonary = added_path("HemoLabPulmonaryValveLoss", pulmonary_outlet, trunk);

    const double aorta_q = adjustable_axial_resistances_[0]->GetFlow(flow);
    const auto axial = [&](unsigned idx, const std::string& name, SEFluidCircuitNode& from, SEFluidCircuitNode& to,
                           double r, double l, double q) {
        auto& junction = added_node(name + "Junction", to);
        auto& r_path = added_path(name + "Resistance", from, junction);
        auto& l_path = added_path(name + "Inertance", junction, to);
        systemic_axial_resistances_[idx] = &r_path;
        systemic_axial_base_resistances_[idx] = r;
        systemic_inertances_[idx] = &l_path;
        systemic_base_inertances_[idx] = l;
        if (!restored) {
            set_resistance(r_path, r * parameters.systemic_axial_resistance_scale);
            set_inertance(l_path, l * parameters.systemic_inertance_scale, q);
        }
    };
    axial(0, "HemoLabAscending", root, proximal, 0.005, 0.00055, aorta_q);
    axial(1, "HemoLabArch", proximal, descending, 0.006, 0.00085, aorta_q);
    axial(2, "HemoLabDescending", descending, aortic_junction, 0.004, 0.00070, aorta_q);

    axial(3, "HemoLabPeripheral", abdominal, peripheral, 0.015, 0.0020, native_leg_resistance_->GetFlow(flow));

    if (!restored) {
        set_resistance(*active_leg_resistance_, native_leg_resistance_->GetResistanceBaseline(resistance));
        circuit.RemovePath(*native_leg_resistance_);
        leg_link.MapPath(*active_leg_resistance_);
        set_resistance(valve_aorta, parameters.aortic_valve_resistance);
        set_resistance(valve_pulmonary, parameters.pulmonary_valve_resistance);
        circuit.RemovePath(path("Aorta2ToAorta3"));
        circuit.RemovePath(*native_aortic_compliance_);
        const double aorta_baseline = abdominal.GetVolumeBaseline(mL);
        const std::array<SEFluidCircuitNode*, 4> targets{&root, &proximal, &descending, &peripheral};
        const std::array<double, 4> fracs{
            parameters.systemic_compliance_fractions[0],
            parameters.systemic_compliance_fractions[1],
            parameters.systemic_compliance_fractions[2],
            parameters.systemic_compliance_fractions[4]
        };
        for (unsigned k = 0; k < 4; ++k) {
            transfer_volume(abdominal, *targets[k], fracs[k] * aorta_baseline, fracs[k] * aorta_baseline);
            systemic.MapNode(*targets[k]);
        }
        systemic.GetNodeMapping().StateChange();
        transfer_volume(rv, trunk, 16.0, 3.0);
        right_heart.MapNode(trunk);
        right_heart.GetNodeMapping().StateChange();
    } else if (leg_link.GetPath() != active_leg_resistance_ || circuit.GetPath(native_leg_resistance_->GetName())) {
        throw std::runtime_error("Invalid advanced arterial leg transport link mapping.");
    }

    for (unsigned i = 0; i < native_pa_compliances_.size(); ++i) {
        const std::string side = i == 0 ? "Left" : "Right";
        const std::string intermediate = side + "IntermediatePulmonaryArteries1";
        const std::string old_name = "MainPulmonaryArteries1To" + intermediate;
        auto& branch = added_path("HemoLabPulmonaryTrunkTo" + side, trunk, node(intermediate));
        pulmonary_inertances_[i] = &branch;
        auto& link = required(compartments.GetLiquidLink("RightHeartTo" + side + "PulmonaryArteries"),
                              "right heart to " + side + " pulmonary arteries");
        native_pa_compliances_[i] = &required(manager.GetFluidPath(side + "PulmonaryArteries1ToGround"),
                                             side + " pulmonary artery compliance");
        adjustable_axial_resistances_[i + 1] = &path(intermediate + "To" + side + "PulmonaryArteries1");
        if (!restored) {
            set_inertance(branch, 0.00060 * parameters.pulmonary_inertance_scale, path(old_name).GetFlow(flow));
            circuit.RemovePath(path(old_name));
            link.MapPath(branch);
        } else if (link.GetPath() != &branch || circuit.GetPath(old_name)) {
            throw std::runtime_error("Invalid advanced pulmonary transport link mapping.");
        }
    }

    const double aorta_c = native_aortic_compliance_->GetCompliance(compliance);
    const double lungs_c = native_pa_compliances_[0]->GetCompliance(compliance) +
                           native_pa_compliances_[1]->GetCompliance(compliance);
    const auto add_wall = [&](unsigned i, const std::string& label, SEFluidCircuitNode& cavity,
                              SEFluidCircuitNode& reference, double fraction, double native_c) {
        auto& stamp_node = added_node(label + "AffineReference", reference);
        auto& offset = added_path(label + "Offset", reference, stamp_node);
        auto& store = added_path(label + "Storage", cavity, stamp_node);
        const double vref = (i == 5) ? 16.0 : cavity.GetVolumeBaseline(mL);
        segments_[i] = {&cavity, &store, &offset, fraction, vref};
        const double v = cavity.GetVolume(mL);
        if (restored) {
            const double charge = store.GetCompliance(compliance) *
                (cavity.GetPressure(mmHg) - stamp_node.GetPressure(mmHg));
            if (!(std::abs(charge - (v - vref)) < 1e-7))
                throw std::runtime_error("Invalid advanced arterial checkpoint charge: " + label);
            return;
        }
        const double c = native_c * fraction;
        const double trans = cavity.GetPressure(mmHg) - reference.GetPressure(mmHg);
        const auto unanchored = arterial_wall(v, vref, 0, c, parameters.wall_nonlinearity_gain);
        const double anchor = trans - unanchored.pressure_mmHg;
        const double e = unanchored.elastance_mmHg_per_mL;
        const double source = trans - e * (v - vref);
        ValueOverride(stamp_node.GetPressure(), reference.GetPressure(mmHg) + source, mmHg);
        ValueOverride(stamp_node.GetNextPressure(), reference.GetNextPressure(mmHg) + source, mmHg);
        offset.GetPressureSourceBaseline().SetValue(anchor, mmHg);
        offset.GetPressureSource().SetValue(source, mmHg);
        offset.GetNextPressureSource().SetValue(source, mmHg);
        store.GetComplianceBaseline().SetValue(c, compliance);
        store.GetCompliance().SetValue(1 / e, compliance);
        store.GetNextCompliance().SetValue(1 / e, compliance);
    };
    add_wall(0, "HemoLabRoot", root, thoracic_reference, parameters.systemic_compliance_fractions[0], aorta_c);
    add_wall(1, "HemoLabProximal", proximal, thoracic_reference, parameters.systemic_compliance_fractions[1], aorta_c);
    add_wall(2, "HemoLabThoracic", descending, thoracic_reference, parameters.systemic_compliance_fractions[2], aorta_c);
    add_wall(3, "HemoLabAbdominal", abdominal, abdominal_reference, parameters.systemic_compliance_fractions[3], aorta_c);
    add_wall(4, "HemoLabPeripheral", peripheral, ground, parameters.systemic_compliance_fractions[4], aorta_c);
    add_wall(5, "HemoLabPulmonaryTrunk", trunk, thoracic_reference, parameters.pulmonary_trunk_compliance_fraction, lungs_c);
    if (!restored)
        circuit.StateChange();
}

bool ArterialMechanics::is_internal_arterial_storage(const SEFluidCircuitNode& node)
{
    const auto& name = node.GetName();
    return name == "HemoLabAorticRoot" || name == "HemoLabProximalAorta" ||
           name == "HemoLabDescendingThoracicAorta" || name == "HemoLabPeripheralArtery" ||
           name == "HemoLabPulmonaryTrunk";
}

void ArterialMechanics::commit_native_controls()
{
    auto& native = *native_leg_resistance_;
    ValueOverride(native.GetResistance(), native.GetNextResistance(resistance), resistance);
    ValueOverride(native.GetNextResistance(), native.GetResistanceBaseline(resistance), resistance);
}

void ArterialMechanics::bind_valves(bool restored, const ArterialParameters& parameters)
{
    auto path = [&](const std::string& name) -> SEFluidCircuitPath& {
        return required(circuit_.GetPath(name), name);
    };
    valves_[0] = {&path("LeftHeart1ToAorta2"), &path("HemoLabAorticValveLoss"),
                  parameters.dynamic_valve_open_resistance[0],
                  parameters.dynamic_valve_opening_s[0],
                  parameters.dynamic_valve_closing_s[0]};
    valves_[1] = {&path("RightHeart1ToMainPulmonaryArteries1"), &path("HemoLabPulmonaryValveLoss"),
                  parameters.dynamic_valve_open_resistance[1],
                  parameters.dynamic_valve_opening_s[1],
                  parameters.dynamic_valve_closing_s[1]};
    valves_[2] = {&path("HemoLabLAAVValve"), &path("HemoLabLAAVResistance"),
                  parameters.dynamic_valve_open_resistance[2],
                  parameters.dynamic_valve_opening_s[2],
                  parameters.dynamic_valve_closing_s[2]};
    valves_[3] = {&path("HemoLabRAAVValve"), &path("HemoLabRAAVResistance"),
                  parameters.dynamic_valve_open_resistance[3],
                  parameters.dynamic_valve_opening_s[3],
                  parameters.dynamic_valve_closing_s[3]};

    if (!restored) {
        if (dynamic_valves_)
            for (const auto& valve : valves_) {
                auto& gate = *valve.gated_path;
                const double opening = gate.GetValve() == eGate::Closed ? 1.0 : 0.0;
                gate.InvalidateValve();
                gate.InvalidateNextValve();
                set_resistance(gate, valve_resistance(valve.open_resistance, opening));
            }
        circuit_.StateChange();
    } else {
        for (const auto& valve : valves_) {
            if (valve.gated_path->HasValve() == dynamic_valves_ ||
                valve.gated_path->HasResistance() != dynamic_valves_)
                throw std::runtime_error("Checkpoint valve configuration disagrees with native topology.");
        }
    }
}

void ArterialMechanics::apply_mutable_parameters(const ArterialParameters& parameters)
{
    for (unsigned i = 0; i < 4; ++i) {
        valves_[i].open_resistance = parameters.dynamic_valve_open_resistance[i];
        valves_[i].opening_s = parameters.dynamic_valve_opening_s[i];
        valves_[i].closing_s = parameters.dynamic_valve_closing_s[i];
        auto& lp = *valves_[i].loss_path;
        double r_loss = parameters.aortic_valve_resistance;
        if (i == 1) r_loss = parameters.pulmonary_valve_resistance;
        else if (i == 2) r_loss = parameters.mitral_valve_resistance;
        else if (i == 3) r_loss = parameters.tricuspid_valve_resistance;
        ValueOverride(lp.GetResistanceBaseline(), r_loss, resistance);
        ValueOverride(lp.GetResistance(), r_loss, resistance);
        ValueOverride(lp.GetNextResistance(), r_loss, resistance);
        auto* ax = systemic_axial_resistances_[i];
        const double ax_r = systemic_axial_base_resistances_[i] * parameters.systemic_axial_resistance_scale;
        ValueOverride(ax->GetResistanceBaseline(), ax_r, resistance);
        ValueOverride(ax->GetResistance(), ax_r, resistance);
        ValueOverride(ax->GetNextResistance(), ax_r, resistance);
        auto* l_path = systemic_inertances_[i];
        const double l_val = systemic_base_inertances_[i] * parameters.systemic_inertance_scale;
        ValueOverride(l_path->GetInertanceBaseline(), l_val, inertance);
        ValueOverride(l_path->GetInertance(), l_val, inertance);
        ValueOverride(l_path->GetNextInertance(), l_val, inertance);
    }
    for (unsigned i = 0; i < pulmonary_inertances_.size(); ++i) {
        auto* l_path = pulmonary_inertances_[i];
        const double l_val = pulmonary_base_inertances_[i] * parameters.pulmonary_inertance_scale;
        ValueOverride(l_path->GetInertanceBaseline(), l_val, inertance);
        ValueOverride(l_path->GetInertance(), l_val, inertance);
        ValueOverride(l_path->GetNextInertance(), l_val, inertance);
    }
}

ArterialMechanics::Step::Step(ArterialMechanics& model, const ArterialParameters& parameters,
                              double pleural_mmHg, double dt_s)
    : nonlinearity_gain_(parameters.wall_nonlinearity_gain), model_(model)
{
    try {
        set(*model.thoracic_ref_, pleural_mmHg, Element::PressureSource);
        set(*model.active_leg_resistance_, model.native_leg_resistance_->GetNextResistance(resistance), Element::Resistance);
        set(*model.valves_[0].loss_path, parameters.aortic_valve_resistance, Element::Resistance);
        set(*model.valves_[1].loss_path, parameters.pulmonary_valve_resistance, Element::Resistance);
        set(*model.valves_[2].loss_path, parameters.mitral_valve_resistance, Element::Resistance);
        set(*model.valves_[3].loss_path, parameters.tricuspid_valve_resistance, Element::Resistance);
        for (unsigned i = 0; i < 4; ++i) {
            set(*model.systemic_axial_resistances_[i],
                model.systemic_axial_base_resistances_[i] * parameters.systemic_axial_resistance_scale,
                Element::Resistance);
        }
        for (unsigned i = 0; i < model.adjustable_axial_resistances_.size(); ++i) {
            auto& path = *model.adjustable_axial_resistances_[i];
            const double frac = (i == 0) ? parameters.abdominal_native_resistance_fraction
                                         : parameters.pulmonary_native_resistance_fraction;
            set(path, path.GetNextResistance(resistance) * frac, Element::Resistance);
        }
        if (model.dynamic_valves_) {
            for (unsigned i = 0; i < model.valves_.size(); ++i) {
                const auto& valve = model.valves_[i];
                auto& gate = *valve.gated_path;
                const auto& upstream = i < 2 ? gate.GetSourceNode() : valve.loss_path->GetSourceNode();
                const auto& downstream = i < 2 ? valve.loss_path->GetTargetNode() : gate.GetTargetNode();
                const double gradient = upstream.GetPressure(mmHg) - downstream.GetPressure(mmHg);
                if (!std::isfinite(gradient))
                    throw std::runtime_error("Nonfinite valve pressure gradient.");
                const double open_r = parameters.dynamic_valve_open_resistance[i];
                const double before = valve_opening(open_r, gate.GetResistance(resistance));
                const double target = std::clamp(gradient / parameters.dynamic_valve_gradient_scale_mmHg, 0.0, 1.0);
                const double tau = target > before ? parameters.dynamic_valve_opening_s[i]
                                                   : parameters.dynamic_valve_closing_s[i];
                const double opening = target + (before - target) * std::exp(-dt_s / tau);
                set(gate, valve_resistance(open_r, opening), Element::Resistance);
            }
        }
        for (unsigned i = 0; i < walls_.size(); ++i) {
            const auto& segment = model.segments_[i];
            const bool systemic = i != walls_.size() - 1;
            double native_c = model.native_aortic_compliance_->GetNextCompliance(compliance);
            if (!systemic)
                native_c = model.native_pa_compliances_[0]->GetNextCompliance(compliance) +
                    model.native_pa_compliances_[1]->GetNextCompliance(compliance);
            const double ref_c = native_c * segment.fraction /
                (systemic ? parameters.systemic_stiffness : parameters.pulmonary_stiffness);
            if (!(std::isfinite(ref_c) && ref_c > 0))
                throw std::runtime_error("Invalid regulated arterial compliance.");
            set(*segment.storage, segment.storage->GetNextCompliance(compliance), Element::Compliance);
            set(*segment.offset, segment.offset->GetNextPressureSource(mmHg), Element::PressureSource);
            walls_[i] = {segment, segment.node->GetVolume(mL), ref_c};
        }
    } catch (...) {
        rollback();
        throw;
    }
}

ArterialMechanics::Step::~Step()
{
    if (!accepted_)
        rollback();
}

void ArterialMechanics::Step::stamp_storage() const
{
    for (const auto& w : walls_) {
        const auto& s = w.segment;
        const double vref = s.reference_mL;
        const auto law = arterial_wall(w.guess, vref, s.offset->GetPressureSourceBaseline(mmHg), w.compliance, nonlinearity_gain_);
        ValueOverride(s.storage->GetNextCompliance(), 1 / law.elastance_mmHg_per_mL, compliance);
        ValueOverride(s.offset->GetNextPressureSource(),
                      law.pressure_mmHg - law.elastance_mmHg_per_mL * (w.guess - vref), mmHg);
    }
}

bool ArterialMechanics::Step::check_storage(double dt_s)
{
    sample = {};
    bool converged = true;
    for (auto& w : walls_) {
        const auto& s = w.segment;
        const double actual = s.node->GetNextVolume(mL);
        if (!std::isfinite(actual))
            throw std::runtime_error("Nonfinite advanced arterial storage: " + s.node->GetName());
        if (actual > 0) {
            const double vref = s.reference_mL;
            const double p = s.node->GetNextPressure(mmHg);
            const double external = s.offset->GetSourceNode().GetNextPressure(mmHg);
            const double affine = s.offset->GetTargetNode().GetNextPressure(mmHg);
            const auto law = arterial_wall(actual, vref, s.offset->GetPressureSourceBaseline(mmHg), w.compliance, nonlinearity_gain_);
            const double residual = std::abs(p - external - law.pressure_mmHg);
            const double charge = std::abs(s.storage->GetNextCompliance(compliance) * (p - affine) - (actual - vref));
            double net_flow = 0;
            const auto* connected = model_.circuit_.GetConnectedPaths(*s.node);
            for (const auto* path : *connected) {
                if (path == s.storage)
                    continue;
                const double q = path->GetNextFlow(flow);
                net_flow += (&path->GetTargetNode() == s.node) ? q : -q;
            }
            const double continuity = std::abs(actual - s.node->GetVolume(mL) - dt_s * net_flow);
            sample.wall_error_mmHg = std::max(sample.wall_error_mmHg, residual);
            sample.charge_error_mL = std::max(sample.charge_error_mL, charge);
            sample.continuity_error_mL = std::max(sample.continuity_error_mL, continuity);
            if (residual <= 1e-8 && charge <= 1e-7 && continuity <= 1e-7)
                continue;
        }
        w.guess = std::clamp(actual, 0.3 * w.guess, 1.8 * w.guess);
        converged = false;
    }
    for (unsigned i = 0; i < model_.valves_.size(); ++i) {
        const auto& valve = model_.valves_[i];
        const auto& gate = *valve.gated_path;
        const auto& upstream = i < 2 ? gate.GetSourceNode() : valve.loss_path->GetSourceNode();
        const auto& downstream = i < 2 ? valve.loss_path->GetTargetNode() : gate.GetTargetNode();
        const double gradient = upstream.GetNextPressure(mmHg) - downstream.GetNextPressure(mmHg);
        const double q = gate.GetNextFlow(flow);
        const double valve_r = model_.dynamic_valves_ ? gate.GetNextResistance(resistance) : 0.0;
        const double opening = model_.dynamic_valves_ ? valve_opening(valve.open_resistance, valve_r) :
            (gate.GetNextValve() == eGate::Closed ? 1.0 : 0.0);
        sample.valves[i] = {opening, gradient, q, gradient * q};
        if (converged && (!std::isfinite(gradient * q) || gradient * q < -1e-7 ||
            std::abs(q - valve.loss_path->GetNextFlow(flow)) > 1e-7))
            throw std::runtime_error("Invalid passive series valve solution: " + gate.GetName());
    }
    return converged;
}

void ArterialMechanics::Step::set(SEFluidCircuitPath& path, double v, Element element)
{
    auto& record = changes_.at(changes_count_);
    switch (element) {
    case Element::PressureSource:
        record = {&path, path.GetNextPressureSource(mmHg), element};
        ValueOverride(path.GetNextPressureSource(), v, mmHg);
        break;
    case Element::Resistance:
        record = {&path, path.GetNextResistance(resistance), element};
        ValueOverride(path.GetNextResistance(), v, resistance);
        break;
    case Element::Compliance:
        record = {&path, path.GetNextCompliance(compliance), element};
        ValueOverride(path.GetNextCompliance(), v, compliance);
        break;
    }
    ++changes_count_;
}

void ArterialMechanics::Step::rollback()
{
    while (changes_count_) {
        const auto& record = changes_[--changes_count_];
        auto& path = *record.path;
        switch (record.element) {
        case Element::PressureSource: ValueOverride(path.GetNextPressureSource(), record.previous, mmHg); break;
        case Element::Resistance: ValueOverride(path.GetNextResistance(), record.previous, resistance); break;
        case Element::Compliance: ValueOverride(path.GetNextCompliance(), record.previous, compliance); break;
        }
    }
}

} // namespace hemolab::cardiac
