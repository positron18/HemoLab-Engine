#include "CardiopulmonaryMechanics.h"

#include "engine/common/controller/CircuitManager.h"
#include "cdm/circuit/fluid/SEFluidCircuit.h"
#include "cdm/compartment/SECompartmentManager.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/compartment/fluid/SELiquidCompartmentLink.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace hemolab::cardiac {
namespace {

const auto& pressure = PressureUnit::mmHg;
const auto& resistance = PressureTimePerVolumeUnit::mmHg_s_Per_mL;
const auto& volume = VolumeUnit::mL;
const auto& compliance = VolumePerPressureUnit::mL_Per_mmHg;
constexpr const char* sides[] = {"Left", "Right"};

template<class T>
T& required(T* pointer, const std::string& name)
{
    if (!pointer)
        throw std::runtime_error("Missing native node, path or compartment for cardiopulmonary mechanics: " + name);
    return *pointer;
}

SEFluidCircuitPath& add_pressure_reference(SEFluidCircuit& circuit, SEFluidCircuitNode& parent,
                                           const std::string& name, bool restored)
{
    const auto path_name = name + "Source";
    if (restored) {
        auto& ref = required(circuit.GetNode(name), name);
        auto& source = required(circuit.GetPath(path_name), path_name);
        if (&source.GetSourceNode() != &parent || &source.GetTargetNode() != &ref || ref.HasVolume())
            throw std::runtime_error("Invalid cardiopulmonary pressure-reference topology: " + name);
        return source;
    }

    auto& ref = circuit.CreateNode(name);
    ref.GetPressure().SetValue(parent.GetPressure(pressure), pressure);
    ref.GetNextPressure().SetValue(parent.GetNextPressure(pressure), pressure);
    auto& source = circuit.CreatePath(parent, ref, path_name);
    source.GetPressureSourceBaseline().SetValue(0, pressure);
    source.GetPressureSource().SetValue(0, pressure);
    source.GetNextPressureSource().SetValue(0, pressure);
    return source;
}

std::pair<SEFluidCircuitPath*, SEFluidCircuitPath*> relocate_storage(pulse::CircuitManager& manager, SEFluidCircuit& circuit, const std::string& name,
                      SEFluidCircuitNode& reference, bool restored)
{
    auto& old = required(manager.GetFluidPath(name), name);
    auto& cavity = old.GetSourceNode();
    const auto new_name = "HemoLabRespiratory" + name;
    if (restored) {
        auto& storage = required(circuit.GetPath(new_name), new_name);
        if (&storage.GetSourceNode() != &cavity || &storage.GetTargetNode() != &reference || circuit.GetPath(name))
            throw std::runtime_error("Invalid relocated vascular storage topology: " + name);
        return {&old, &storage};
    }
    auto& path = circuit.CreatePath(cavity, reference, new_name);
    path.GetCompliance().Copy(old.GetCompliance());
    path.GetNextCompliance().Copy(old.GetNextCompliance());
    path.GetComplianceBaseline().Copy(old.GetComplianceBaseline());
    circuit.RemovePath(old);
    return {&old, &path};
}

double pressure_at(const SEFluidCircuitNode& node, double reference)
{
    const double value = node.GetPressure(pressure) - reference;
    if (!std::isfinite(value))
        throw std::runtime_error("Nonfinite pressure in cardiopulmonary mechanics.");
    return value;
}

} // namespace

double waterfall_conductance(double source, double target, double external)
{
    constexpr double leak = 0.10;
    const auto [low, high] = std::minmax(source, target);
    const double gradient = high - low;
    if (external <= low)
        return 1.0;
    if (external >= high)
        return leak;
    return leak + (1.0 - leak) * (high - external) / gradient;
}

PulmonaryFactors pulmonary_volume_factors(double ratio)
{
    if (!std::isfinite(ratio) || ratio <= 0)
        throw std::runtime_error("Nonpositive or nonfinite relative native lung volume.");
    // Finite model domain at extreme collapse/inflation; these are coefficients,
    // not limits on the respiratory or vascular state.
    const double bounded = std::clamp(ratio, 0.35, 3.0);
    return {1.0 / bounded, bounded * bounded};
}

CardiopulmonaryMechanics::CardiopulmonaryMechanics(pulse::CircuitManager& manager,
    SECompartmentManager& compartments, SEFluidCircuit& circuit, bool restored) : manager_(manager)
{
    auto node = [&](const std::string& name) -> SEFluidCircuitNode& {
        return required(circuit.GetNode(name), name);
    };
    auto path = [&](const std::string& name) -> SEFluidCircuitPath& {
        return required(circuit.GetPath(name), name);
    };

    auto& ground = node("Ground");
    aortic_ref_ = &add_pressure_reference(circuit, node("Aorta4"), "HemoLabAorticThoracicReference", restored);
    unsigned storage_index = 0;
    relocated_storage_[storage_index++] =
        relocate_storage(manager, circuit, "Aorta1ToAorta4", aortic_ref_->GetTargetNode(), restored);

    for (unsigned i = 0; i != lung_.size(); ++i) {
        const std::string side = sides[i];
        auto& lung = lung_[i];
        lung.pleural_ref = &add_pressure_reference(circuit, ground, "HemoLab" + side + "PleuralVascularReference", restored);
        lung.alveolar_ref = &add_pressure_reference(circuit, ground, "HemoLab" + side + "AlveolarVascularReference", restored);
        for (const char* segment : {"Arteries", "Veins"})
            relocated_storage_[storage_index++] =
                relocate_storage(manager, circuit, side + "Pulmonary" + segment + "1ToGround",
                                 lung.pleural_ref->GetTargetNode(), restored);
        relocated_storage_[storage_index++] =
            relocate_storage(manager, circuit, side + "PulmonaryCapillaries1ToGround",
                             lung.alveolar_ref->GetTargetNode(), restored);
        lung.extra_arterial = &path(side + "IntermediatePulmonaryArteries1To" + side + "PulmonaryArteries1");
        lung.capillary[0] = &path(side + "PulmonaryArteries1To" + side + "PulmonaryCapillaries1");
        lung.capillary[1] = &path(side + "PulmonaryCapillaries1To" + side + "PulmonaryVeins1");
        lung.venous = &path(side + "PulmonaryVeins1To" + side + "IntermediatePulmonaryVeins1");
        // The native respiratory disease damper requires its own previous
        // pre-mechanical resistance. This inactive path stores that scalar
        // through native checkpoint serialization and never carries flow.
        auto& distal = *lung.capillary[1];
        const auto history_name = "HemoLab" + side + "NativeCapillaryResistanceHistory";
        if (restored) {
            lung.capillary_history = &required(manager.GetFluidPath(history_name), history_name);
            if (circuit.GetPath(history_name) || !lung.capillary_history->HasResistance())
                throw std::runtime_error("Invalid native capillary resistance history.");
        } else {
            lung.capillary_history = &manager.CreateFluidPath(distal.GetSourceNode(), distal.GetTargetNode(), history_name);
            lung.capillary_history->GetResistance().Copy(distal.GetResistance());
        }
    }

    constexpr const char* cava_name = "HemoLabThoracicVenaCava";
    constexpr const char* cava_in_name = "HemoLabExtrathoracicToThoracicVenaCava";
    constexpr const char* cava_out_name = "HemoLabThoracicVenaCavaToRightAtrium";
    constexpr const char* cava_storage_name = "HemoLabThoracicVenaCavaStorage";
    auto& upstream = node("VenaCava1");
    auto& ra = node("RightHeart2");
    auto& cava_compartment = required(compartments.GetLiquidCompartment("VenaCava"), "VenaCava");
    auto& venous_link = required(compartments.GetLiquidLink("VenaCavaToRightHeart"), "VenaCavaToRightHeart");
    cava_native_ = &required(manager.GetFluidPath("VenaCava1ToRightHeart2"), "VenaCava1ToRightHeart2");
    cava_ref_ = &add_pressure_reference(circuit, ground, "HemoLabCavalThoracicReference", restored);

    if (restored) {
        auto& cava = node(cava_name);
        cava_in_ = &path(cava_in_name);
        cava_out_ = &path(cava_out_name);
        auto& storage = path(cava_storage_name);
        if (&cava_in_->GetSourceNode() != &upstream || &cava_in_->GetTargetNode() != &cava ||
            &cava_out_->GetSourceNode() != &cava || &cava_out_->GetTargetNode() != &ra ||
            &storage.GetSourceNode() != &cava || &storage.GetTargetNode() != &cava_ref_->GetTargetNode() ||
            circuit.GetPath(cava_native_->GetName()))
            throw std::runtime_error("Invalid thoracic venous checkpoint topology.");
        return;
    }

    constexpr double allocation_mL = 35.0;
    if (upstream.GetVolume(volume) <= allocation_mL || upstream.GetNextVolume(volume) <= allocation_mL ||
        upstream.GetVolumeBaseline(volume) <= allocation_mL)
        throw std::runtime_error("Cannot conservatively allocate thoracic vena cava storage.");

    auto& cava = circuit.CreateNode(cava_name);
    cava.GetPressure().SetValue(upstream.GetPressure(pressure), pressure);
    cava.GetNextPressure().SetValue(upstream.GetNextPressure(pressure), pressure);
    for (auto scalars : {std::pair{&upstream.GetVolume(), &cava.GetVolume()},
                         std::pair{&upstream.GetNextVolume(), &cava.GetNextVolume()},
                         std::pair{&upstream.GetVolumeBaseline(), &cava.GetVolumeBaseline()}}) {
        IncrementOverride(*scalars.first, -allocation_mL, volume);
        scalars.second->SetValue(allocation_mL, volume);
    }

    cava_in_ = &circuit.CreatePath(upstream, cava, cava_in_name);
    cava_out_ = &circuit.CreatePath(cava, ra, cava_out_name);
    const double native_r = cava_native_->GetResistanceBaseline(resistance);
    for (auto* connection : {cava_in_, cava_out_}) {
        connection->GetResistanceBaseline().SetValue(0.5 * native_r, resistance);
        connection->GetResistance().SetValue(0.5 * native_r, resistance);
        connection->GetNextResistance().SetValue(0.5 * native_r, resistance);
    }
    constexpr double caval_compliance_mL_per_mmHg = 5.0;
    auto& store = circuit.CreatePath(cava, cava_ref_->GetTargetNode(), cava_storage_name);
    store.GetComplianceBaseline().SetValue(caval_compliance_mL_per_mmHg, compliance);
    store.GetCompliance().SetValue(caval_compliance_mL_per_mmHg, compliance);
    store.GetNextCompliance().SetValue(caval_compliance_mL_per_mmHg, compliance);

    circuit.RemovePath(*cava_native_);
    cava_compartment.MapNode(cava);
    cava_compartment.GetNodeMapping().StateChange();
    venous_link.MapPath(*cava_out_);
    circuit.StateChange();
}

void CardiopulmonaryMechanics::commit_native_controls()
{
    // Native PostProcess only visits active paths. Update the original
    // coefficients on behalf of the retired paths still used by Pulse control.
    for (const auto& pair : relocated_storage_) {
        auto& native = *pair.first;
        ValueOverride(native.GetCompliance(), native.GetNextCompliance(compliance), compliance);
        ValueOverride(native.GetNextCompliance(), native.GetComplianceBaseline(compliance), compliance);
    }
    ValueOverride(cava_native_->GetResistance(), cava_native_->GetNextResistance(resistance), resistance);
    ValueOverride(cava_native_->GetNextResistance(), cava_native_->GetResistanceBaseline(resistance), resistance);
}

void CardiopulmonaryMechanics::verify_pending_storage() const
{
    const auto check = [](const SEFluidCircuitNode& node) {
        const double stored = node.GetNextVolume(volume);
        if (!std::isfinite(stored) || stored <= 0)
            throw std::runtime_error("Nonpositive vascular storage after respiratory loading at " + node.GetName());
    };
    for (const auto& pair : relocated_storage_)
        check(pair.second->GetSourceNode());
    check(cava_in_->GetTargetNode());
}

double CardiopulmonaryMechanics::native_capillary_resistance(const SEFluidCircuitPath& path) const
{
    for (const auto& lung : lung_)
        if (&path == lung.capillary[1])
            return lung.capillary_history->GetResistance(resistance);
    return path.GetResistance(resistance);
}

CardiopulmonaryMechanics::Step::Step(CardiopulmonaryMechanics& model, SEFluidCircuitPath& left_heart,
                                    SEFluidCircuitPath& right_heart)
{
    try {
        auto& respiratory = model.manager_.GetActiveRespiratoryCircuit();
        auto gas_node = [&](const std::string& name) -> const SEFluidCircuitNode& {
            return required(respiratory.GetNode(name), name);
        };
        const double ambient = gas_node("Ambient").GetPressure(pressure);
        const double cardiovascular_ground = model.cava_ref_->GetSourceNode().GetPressure(pressure);
        auto base_r = [](const SEFluidCircuitPath& p) { return p.GetNextResistance(resistance); };
        auto conductance = [&](const SEFluidCircuitPath& p, double load) {
            return waterfall_conductance(pressure_at(p.GetSourceNode(), cardiovascular_ground),
                                         pressure_at(p.GetTargetNode(), cardiovascular_ground), load);
        };

        for (const auto& [native, active] : model.relocated_storage_)
            set(*active, native->GetNextCompliance(compliance), Element::Compliance);

        for (unsigned i = 0; i != model.lung_.size(); ++i) {
            const std::string side = sides[i];
            auto& out = sample.lung[i];
            const auto& lung = model.lung_[i];
            const auto& alveoli = gas_node(side + "Alveoli");
            const auto& dead_space = gas_node(side + "AlveolarDeadSpace");
            out.pleural_mmHg = pressure_at(gas_node(side + "Pleural"), ambient);
            out.alveolar_mmHg = pressure_at(alveoli, ambient);
            out.volume_mL = alveoli.GetVolume(volume) + dead_space.GetVolume(volume);
            out.volume_ratio = out.volume_mL / (alveoli.GetVolumeBaseline(volume) + dead_space.GetVolumeBaseline(volume));
            const auto factors = pulmonary_volume_factors(out.volume_ratio);
            out.extra_alveolar_multiplier = factors.extra_alveolar;
            out.alveolar_multiplier = factors.alveolar;

            set(*lung.pleural_ref, out.pleural_mmHg, Element::PressureSource);
            set(*lung.alveolar_ref, out.alveolar_mmHg, Element::PressureSource);
            set(*lung.extra_arterial, base_r(*lung.extra_arterial) * factors.extra_alveolar, Element::Resistance);
            native_history_[i] = {lung.capillary_history, base_r(*lung.capillary[1])};
            for (unsigned j = 0; j != lung.capillary.size(); ++j) {
                auto& capillary = *lung.capillary[j];
                out.capillary_conductance[j] = conductance(capillary, out.alveolar_mmHg);
                set(capillary, base_r(capillary) * factors.alveolar / out.capillary_conductance[j], Element::Resistance);
            }
            out.venous_conductance = conductance(*lung.venous, out.pleural_mmHg);
            set(*lung.venous, base_r(*lung.venous) * factors.extra_alveolar / out.venous_conductance, Element::Resistance);
        }
        const double thorax = 0.5 * (sample.lung[0].pleural_mmHg + sample.lung[1].pleural_mmHg);
        sample.mediastinal_mmHg = thorax;
        for (auto* heart : {&left_heart, &right_heart})
            set(*heart, heart->GetNextPressureSource(pressure) + thorax, Element::PressureSource);
        set(*model.aortic_ref_, thorax, Element::PressureSource);
        set(*model.cava_ref_, thorax, Element::PressureSource);
        sample.vena_cava_conductance = conductance(*model.cava_in_, thorax);
        const double half_r = 0.5 * model.cava_native_->GetNextResistance(resistance);
        set(*model.cava_in_, half_r / sample.vena_cava_conductance, Element::Resistance);
        set(*model.cava_out_, half_r, Element::Resistance);
    } catch (...) {
        rollback();
        throw;
    }
}

void CardiopulmonaryMechanics::Step::accept()
{
    for (const auto& [history, native_r] : native_history_)
        ValueOverride(history->GetResistance(), native_r, resistance);
    accepted_ = true;
}

CardiopulmonaryMechanics::Step::~Step()
{
    if (!accepted_)
        rollback();
}

void CardiopulmonaryMechanics::Step::set(SEFluidCircuitPath& path, double value, Element element)
{
    if (!std::isfinite(value))
        throw std::runtime_error("Nonfinite coefficient for cardiopulmonary path " + path.GetName());
    auto& change = changes_.at(count_);
    switch (element) {
    case Element::PressureSource:
        change = {&path, path.GetNextPressureSource(pressure), element};
        ValueOverride(path.GetNextPressureSource(), value, pressure);
        break;
    case Element::Resistance:
        change = {&path, path.GetNextResistance(resistance), element};
        ValueOverride(path.GetNextResistance(), value, resistance);
        break;
    case Element::Compliance:
        change = {&path, path.GetNextCompliance(compliance), element};
        ValueOverride(path.GetNextCompliance(), value, compliance);
        break;
    }
    ++count_;
}

void CardiopulmonaryMechanics::Step::rollback()
{
    while (count_) {
        const auto& item = changes_[--count_];
        switch (item.element) {
        case Element::PressureSource:
            ValueOverride(item.path->GetNextPressureSource(), item.previous, pressure);
            break;
        case Element::Resistance:
            ValueOverride(item.path->GetNextResistance(), item.previous, resistance);
            break;
        case Element::Compliance:
            ValueOverride(item.path->GetNextCompliance(), item.previous, compliance);
            break;
        }
    }
}

} // namespace hemolab::cardiac
