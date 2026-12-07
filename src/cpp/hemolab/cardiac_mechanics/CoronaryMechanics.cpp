#include "CoronaryMechanics.h"

#include "engine/common/controller/CircuitManager.h"
#include "cdm/circuit/fluid/SEFluidCircuit.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/compartment/fluid/SELiquidCompartmentGraph.h"
#include "cdm/compartment/fluid/SELiquidCompartmentLink.h"
#include "engine/common/controller/CompartmentManager.h"
#include "engine/common/controller/SubstanceManager.h"
#include "cdm/compartment/substances/SELiquidSubstanceQuantity.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarAmountPerVolume.h"
#include "cdm/properties/SEScalarMassPerAmount.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/substance/SESubstance.h"

#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <string>

namespace hemolab::cardiac {
namespace {

const auto& pressure = PressureUnit::mmHg;
const auto& volume = VolumeUnit::mL;
const auto& flow = VolumePerTimeUnit::mL_Per_s;
const auto& resistance = PressureTimePerVolumeUnit::mmHg_s_Per_mL;
const auto& compliance = VolumePerPressureUnit::mL_Per_mmHg;

double approach(double state, double target, double dt, double tau)
{
    return state + (target - state) * -std::expm1(-dt / tau);
}

double oxygen_content(SELiquidCompartment& blood, pulse::SubstanceManager& substances)
{
    const auto molarity = [&](const SESubstance& substance) {
        return blood.GetSubstanceQuantity(substance)->GetMolarity(AmountPerVolumeUnit::mmol_Per_L);
    };
    const auto& oxygen = substances.GetO2();
    const double dissolved_and_bound = molarity(oxygen) + 4 *
        (molarity(substances.GetHbO2()) + molarity(substances.GetHbO2CO2()));
    return dissolved_and_bound * oxygen.GetMolarMass(MassPerAmountUnit::g_Per_mmol) /
        oxygen.GetDensity(MassPerVolumeUnit::g_Per_mL) / 1000;
}

template<class T>
T& required(T* pointer, const std::string& name)
{
    if (!pointer)
        throw std::runtime_error("Missing native coronary attachment element: " + name);
    return *pointer;
}

void seed_resistance(SEFluidCircuitPath& path, double value)
{
    path.GetResistanceBaseline().SetValue(value, resistance);
    path.GetResistance().SetValue(value, resistance);
    path.GetNextResistance().SetValue(value, resistance);
}

void seed_pressure(SEFluidCircuitNode& node, double value)
{
    node.GetPressure().SetValue(value, pressure);
    node.GetNextPressure().SetValue(value, pressure);
}

}

CoronaryMechanics::CoronaryMechanics(pulse::CircuitManager& manager, pulse::CompartmentManager& compartments,
                                     pulse::SubstanceManager& substances, SEFluidCircuit& circuit, bool restored,
                                     const CoronaryParameters& parameters)
    : substances_(&substances)
{
    validate(parameters);
    auto node = [&](const std::string& name) -> SEFluidCircuitNode& {
        return required(circuit.GetNode(name), name);
    };
    auto added_node = [&](const std::string& name, double value) -> SEFluidCircuitNode& {
        if (restored)
            return node(name);
        auto& created = circuit.CreateNode(name);
        seed_pressure(created, value);
        return created;
    };
    auto path = [&](const std::string& name, SEFluidCircuitNode& from, SEFluidCircuitNode& to) -> SEFluidCircuitPath& {
        if (!restored)
            return circuit.CreatePath(from, to, name);
        auto& existing = required(circuit.GetPath(name), name);
        if (&existing.GetSourceNode() != &from || &existing.GetTargetNode() != &to)
            throw std::runtime_error("Invalid saved coronary path: " + name);
        return existing;
    };

    auto& lv = node("Myocardium1");
    auto& root = node("HemoLabAorticRoot");
    auto& drain = node("VenaCava1");
    ground_ = &node("Ground");
    exchange_ = circuit.GetPath("Myocardium1ToMyocardiumT2");
    auto& old_in = required(manager.GetFluidPath("Aorta1ToMyocardium1"), "Aorta1ToMyocardium1");
    auto& old_micro = required(manager.GetFluidPath("Myocardium1ToMyocardium2"), "Myocardium1ToMyocardium2");
    auto& old_store = required(manager.GetFluidPath("Myocardium1ToGround"), "Myocardium1ToGround");

    auto& blood = required(compartments.GetLiquidCompartment(pulse::VascularCompartment::Myocardium), pulse::VascularCompartment::Myocardium);
    auto& aorta = required(compartments.GetLiquidCompartment("Aorta"), "Aorta");
    arterial_blood_ = &aorta;
    mixed_blood_ = &blood;
    auto& cava = required(compartments.GetLiquidCompartment("VenaCava"), "VenaCava");
    auto& existing_in = required(compartments.GetLiquidLink("AortaToMyocardium"), "AortaToMyocardium");
    auto& existing_out = required(compartments.GetLiquidLink("MyocardiumToVenaCava"), "MyocardiumToVenaCava");

    const double current = lv.GetVolume(volume);
    const double pending = lv.GetNextVolume(volume);
    const double baseline = lv.GetVolumeBaseline(volume);
    auto& rv = added_node("HemoLabRVCoronaryBed", lv.GetPressure(pressure));
    const std::array fractions{parameters.lv_territory_fraction, 1.0 - parameters.lv_territory_fraction};
    energetics_[0].demand_mL_s = parameters.demand_reference_mL_per_s[0];
    energetics_[1].demand_mL_s = parameters.demand_reference_mL_per_s[1];
    auto& active_graph = compartments.GetActiveCardiovascularGraph();
    if (!restored) {
        for (auto* disabled : {&old_in, &old_micro, &old_store})
            circuit.RemovePath(*disabled);
        rv.GetVolume().SetValue(fractions[1] * current, volume);
        rv.GetNextVolume().SetValue(fractions[1] * pending, volume);
        rv.GetVolumeBaseline().SetValue(fractions[1] * baseline, volume);
        IncrementOverride(lv.GetVolume(), -fractions[1] * current, volume);
        IncrementOverride(lv.GetNextVolume(), -fractions[1] * pending, volume);
        IncrementOverride(lv.GetVolumeBaseline(), -fractions[1] * baseline, volume);
        blood.MapNode(rv);
        blood.GetNodeMapping().StateChange();
    }

    for (std::size_t i = 0; i < territories_.size(); ++i) {
        const std::string name = i == 0 ? "HemoLabLVCoronary" : "HemoLabRVCoronary";
        auto& bed = i == 0 ? lv : rv;
        auto& reference = added_node(name + "External", ground_->GetPressure(pressure));
        auto& source = path(name + "Pressure", *ground_, reference);
        auto& storage = path(name + "Storage", bed, reference);
        auto& inlet = path(name + "Inlet", root, bed);
        auto& outlet = path(name + "Outlet", bed, drain);
        territories_[i] = {&bed, &inlet, &outlet, &source, &storage};
        const auto inlet_link = i == 0 ? existing_in.GetName() : name + "InletLink";
        const auto outlet_link = i == 0 ? existing_out.GetName() : name + "OutletLink";
        if (restored) {
            auto& in_link = required(active_graph.GetLink(inlet_link), inlet_link);
            auto& out_link = required(active_graph.GetLink(outlet_link), outlet_link);
            if (in_link.GetPath() != &inlet || out_link.GetPath() != &outlet ||
                &in_link.GetSourceCompartment() != &aorta || &in_link.GetTargetCompartment() != &blood ||
                &out_link.GetSourceCompartment() != &blood || &out_link.GetTargetCompartment() != &cava)
                throw std::runtime_error("Invalid restored coronary transport topology: " + name);
        } else {
            const double whole_bed = old_in.GetResistance(resistance) + old_micro.GetResistance(resistance);
            seed_resistance(inlet, parameters.feeder_fraction * whole_bed / fractions[i]);
            seed_resistance(outlet, (1 - parameters.feeder_fraction) * whole_bed / fractions[i]);
            const double c = std::min(parameters.storage_compliance_mL_per_mmHg * fractions[i], bed.GetVolume(volume) / 180.0);
            if (!(c > 0))
                throw std::runtime_error("Nonpositive myocardial volume during coronary attachment.");
            storage.GetComplianceBaseline().SetValue(c, compliance);
            storage.GetCompliance().SetValue(c, compliance);
            storage.GetNextCompliance().SetValue(c, compliance);
            source.GetPressureSourceBaseline().SetValue(0, pressure);
            source.GetPressureSource().SetValue(0, pressure);
            source.GetNextPressureSource().SetValue(0, pressure);

            auto& in_link = i == 0 ? existing_in : compartments.CreateLiquidLink(aorta, blood, inlet_link);
            auto& out_link = i == 0 ? existing_out : compartments.CreateLiquidLink(blood, cava, outlet_link);
            in_link.MapPath(inlet);
            out_link.MapPath(outlet);
            if (i != 0) {
                active_graph.AddLink(in_link);
                active_graph.AddLink(out_link);
                compartments.GetCardiovascularGraph().AddLink(in_link);
                compartments.GetCardiovascularGraph().AddLink(out_link);
            }
        }
    }

    if (!restored) {
        circuit.StateChange();
        // The native serializer enumerates the manager's cached link list.
        // Refresh it after creating the new transport links, including their graph memberships.
        compartments.StateChange();
    }
    compartments.UpdateLinks(active_graph);
}

void CoronaryMechanics::validate(const CoronaryParameters& p)
{
    if (p.contractility_feedback && !p.energetics)
        throw std::invalid_argument("Coronary contractility feedback requires myocardial energetics.");
    for (const double x : p.inlet_resistance_multiplier)
        if (!(std::isfinite(x) && x >= 1 && x <= 1000))
            throw std::invalid_argument("Coronary inlet resistance multipliers must be in [1, 1000].");
    if (!(std::isfinite(p.lv_territory_fraction) && p.lv_territory_fraction > 0.2 && p.lv_territory_fraction < 0.95) ||
        !(std::isfinite(p.resistance_scale) && p.resistance_scale > 0.05 && p.resistance_scale <= 20.0) ||
        !(std::isfinite(p.feeder_fraction) && p.feeder_fraction > 0.02 && p.feeder_fraction < 0.95) ||
        !(std::isfinite(p.minimum_tone) && p.minimum_tone > 0.02 && p.minimum_tone < 1.0) ||
        !(std::isfinite(p.maximum_tone) && p.maximum_tone >= 1.0 && p.maximum_tone <= 20.0) ||
        !(std::isfinite(p.storage_compliance_mL_per_mmHg) && p.storage_compliance_mL_per_mmHg > 0.0) ||
        !(std::isfinite(p.reference_perfusion_mmHg) && p.reference_perfusion_mmHg > 10.0) ||
        !(std::isfinite(p.pva_o2_slope_mL_per_mmHg_mL) && p.pva_o2_slope_mL_per_mmHg_mL >= 0.0) ||
        !(std::isfinite(p.metabolic_demand_gain) && p.metabolic_demand_gain >= 0.0) ||
        !(std::isfinite(p.metabolic_extraction_gain) && p.metabolic_extraction_gain >= 0.0) ||
        !(std::isfinite(p.extraction_setpoint) && p.extraction_setpoint > 0.0 && p.extraction_setpoint <= 1.0) ||
        !(std::isfinite(p.max_metabolic_dilation) && p.max_metabolic_dilation >= 0.0 && p.max_metabolic_dilation < 0.99) ||
        !(std::isfinite(p.max_extraction) && p.max_extraction > 0.1 && p.max_extraction <= 0.99) ||
        !(std::isfinite(p.deficit_threshold) && p.deficit_threshold >= 0.0 && p.deficit_threshold < 0.99) ||
        !(std::isfinite(p.max_contractility_reduction) && p.max_contractility_reduction >= 0.0 && p.max_contractility_reduction <= 0.95) ||
        !(std::isfinite(p.deficit_rise_tau_s) && p.deficit_rise_tau_s > 0.0) ||
        !(std::isfinite(p.deficit_recovery_tau_s) && p.deficit_recovery_tau_s > 0.0))
        throw std::invalid_argument("Coronary scalar parameters out of valid physical domain.");
    for (std::size_t i = 0; i < 2; ++i) {
        if (!(std::isfinite(p.compression_fraction[i]) && p.compression_fraction[i] >= 0.0 && p.compression_fraction[i] <= 2.0) ||
            !(std::isfinite(p.excitation_o2_per_beat_mL[i]) && p.excitation_o2_per_beat_mL[i] >= 0.0) ||
            !(std::isfinite(p.basal_o2_mL_per_s[i]) && p.basal_o2_mL_per_s[i] >= 0.0) ||
            !(std::isfinite(p.demand_reference_mL_per_s[i]) && p.demand_reference_mL_per_s[i] > 0.0))
            throw std::invalid_argument("Coronary territory parameters out of valid physical domain.");
    }
}

CoronaryMechanics::Step::Step(CoronaryMechanics& model, const CoronaryParameters& parameters,
                              const std::array<double, 2>& envelope_mmHg,
                              const std::array<double, 2>& cavity_mmHg)
    : model_(model)
{
    for (std::size_t i = 0; i < model_.territories_.size(); ++i) {
        const auto& t = model_.territories_[i];
        previous_source_[i] = t.external->GetNextPressureSource(pressure);
        previous_feed_[i] = t.inlet->GetNextResistance(resistance);
        previous_micro_[i] = t.outlet->GetNextResistance(resistance);
        const double external = parameters.compression
            ? envelope_mmHg[i] + parameters.compression_fraction[i] * std::max(0.0, cavity_mmHg[i] - envelope_mmHg[i])
            : 0.0;
        t.external->GetNextPressureSource().SetValue(external, pressure);
        t.inlet->GetNextResistance().SetValue(
            parameters.resistance_scale * parameters.inlet_resistance_multiplier[i] *
                t.inlet->GetResistanceBaseline(resistance),
            resistance);
        const double pressure_tone = parameters.autoregulation ? model_.pressure_tone_[i] : 1.0;
        const double dilation = parameters.energetics ? model_.energetics_[i].dilation : 0.0;
        const double tone = std::clamp(pressure_tone * (1 - dilation), parameters.minimum_tone, parameters.maximum_tone);
        t.outlet->GetNextResistance().SetValue(
            parameters.resistance_scale * tone * t.outlet->GetResistanceBaseline(resistance),
            resistance);
    }
}

CoronaryMechanics::Step::~Step()
{
    if (accepted_)
        return;
    for (std::size_t i = 0; i < model_.territories_.size(); ++i) {
        const auto& t = model_.territories_[i];
        t.external->GetNextPressureSource().SetValue(previous_source_[i], pressure);
        t.inlet->GetNextResistance().SetValue(previous_feed_[i], resistance);
        t.outlet->GetNextResistance().SetValue(previous_micro_[i], resistance);
    }
}

CoronarySample CoronaryMechanics::Step::inspect(double dt_s) const
{
    CoronarySample result;
    const double zero = model_.ground_->GetNextPressure(pressure);
    for (std::size_t i = 0; i < result.size(); ++i) {
        const auto& t = model_.territories_[i];
        auto& s = result[i];
        s.arterial_mmHg = t.inlet->GetSourceNode().GetNextPressure(pressure) - zero;
        s.storage_mmHg = t.bed->GetNextPressure(pressure) - zero;
        s.venous_mmHg = t.outlet->GetTargetNode().GetNextPressure(pressure) - zero;
        s.external_mmHg = t.external->GetNextPressureSource(pressure);
        s.inflow_mL_s = t.inlet->GetNextFlow(flow);
        s.outflow_mL_s = t.outlet->GetNextFlow(flow);
        s.volume_mL = t.bed->GetNextVolume(volume);
        s.micro_resistance = t.outlet->GetNextResistance(resistance);
        const double exchange = i == 0 && model_.exchange_ ? model_.exchange_->GetNextFlow(flow) : 0.0;
        s.continuity_error_mL = s.volume_mL - t.bed->GetVolume(volume) -
            dt_s * (s.inflow_mL_s - s.outflow_mL_s - exchange);
        if (!(std::isfinite(s.volume_mL) && s.volume_mL > 0 && std::abs(s.continuity_error_mL) < 1e-7))
            throw std::runtime_error("Coronary bed failed native volume continuity.");
    }
    return result;
}

double coronary_pressure_tone_target(double perfusion_mmHg, double feeder_multiplier,
                                     double feeder_fraction, double reference_perfusion_mmHg,
                                     double minimum_tone, double maximum_tone)
{
    const double target = (perfusion_mmHg / reference_perfusion_mmHg - feeder_fraction * feeder_multiplier) /
        (1 - feeder_fraction);
    return std::clamp(target, minimum_tone, maximum_tone);
}

void CoronaryMechanics::advance_tone(const CoronaryParameters& p, CoronarySample& sample, double dt)
{
    for (std::size_t i = 0; i < sample.size(); ++i) {
        const auto& t = territories_[i];
        auto& s = sample[i];
        const double driving = s.arterial_mmHg - s.venous_mmHg;
        filtered_pressure_mmHg_[i] = approach(filtered_pressure_mmHg_[i], driving, dt, 1.0);
        const double target = coronary_pressure_tone_target(
            filtered_pressure_mmHg_[i], p.inlet_resistance_multiplier[i],
            p.feeder_fraction, p.reference_perfusion_mmHg, p.minimum_tone, p.maximum_tone);
        pressure_tone_[i] = approach(pressure_tone_[i], target, dt, 3.0);
        s.filtered_perf_pressure_mmHg = filtered_pressure_mmHg_[i];
        s.resistance_fraction = s.micro_resistance / (p.resistance_scale * t.outlet->GetResistanceBaseline(resistance));
    }
}

void CoronaryMechanics::advance_energetics(const CoronaryParameters& p, CoronarySample& sample,
    const std::array<CoronaryMechanicalInput, 2>& mechanics, double phase, double dt)
{
    if (pending_oxygen_)
        throw std::logic_error("The previous myocardial oxygen sink was not finalized.");
    const bool boundary = phase + 0.5 < previous_phase_;
    const double arterial = oxygen_content(*arterial_blood_, *substances_);
    const double venous = oxygen_content(*mixed_blood_, *substances_);
    const double saturation = mixed_blood_->GetSubstanceQuantity(substances_->GetO2())->GetSaturation().GetValue();
    if (!(std::isfinite(arterial) && arterial >= 0 && std::isfinite(venous) && venous >= 0))
        throw std::runtime_error("Invalid native coronary oxygen content.");

    for (std::size_t i = 0; i < mechanics.size(); ++i) {
        auto& m = energetics_[i];
        const auto& input = mechanics[i];
        auto& s = sample[i];
        if (previous_phase_ >= 0)
            m.work_mmHg_mL -= 0.5 * (m.previous_pressure_mmHg + input.transmural_mmHg) *
                (input.cavity_mL - m.previous_volume_mL);
        if (boundary) {
            if (complete_beat_ && beat_elapsed_s_ > 0) {
                m.last_work_mmHg_mL = m.work_mmHg_mL;
                m.last_potential_mmHg_mL = m.potential_mmHg_mL;
                const double excitation = p.excitation_o2_per_beat_mL[i] * m.inotropy_peak * m.activation_peak;
                const double oxygen_per_beat = p.pva_o2_slope_mL_per_mmHg_mL *
                    (std::max(0.0, m.work_mmHg_mL) + m.potential_mmHg_mL) + excitation;
                m.demand_mL_s = p.basal_o2_mL_per_s[i] + oxygen_per_beat / beat_elapsed_s_;
            }
            m.work_mmHg_mL = 0;
            m.end_systolic_volume_mL = 0;
            m.potential_mmHg_mL = 0;
            m.activation_peak = 0;
            m.inotropy_peak = 0;
        }
        if (input.activation > 0.05 &&
            (m.end_systolic_volume_mL == 0 || input.cavity_mL < m.end_systolic_volume_mL)) {
            m.end_systolic_volume_mL = input.cavity_mL;
            m.potential_mmHg_mL = input.active_potential_mmHg_mL;
        }
        m.activation_peak = std::max(m.activation_peak, input.activation);
        m.inotropy_peak = std::max(m.inotropy_peak, input.inotropy_gain);
        m.previous_volume_mL = input.cavity_mL;
        m.previous_pressure_mmHg = input.transmural_mmHg;

        // Use signed arterial flux. During flow reversal the source is the native mixed bed.
        const double flux = s.inflow_mL_s * (s.inflow_mL_s >= 0 ? arterial : venous);
        m.delivery_mL_s = approach(m.delivery_mL_s, flux, dt, 0.8);
        const double delivery = std::max(0.0, m.delivery_mL_s);
        const double extraction_needed = m.demand_mL_s / std::max(0.001, delivery);
        const double relative_demand = m.demand_mL_s / p.demand_reference_mL_per_s[i];
        const double dilation = std::clamp(
            p.metabolic_demand_gain * std::max(0.0, relative_demand - 1) +
                p.metabolic_extraction_gain * std::max(0.0, extraction_needed - p.extraction_setpoint),
            0.0, p.max_metabolic_dilation);
        m.dilation = approach(m.dilation, dilation, dt, 4.0);
        s.metabolic_dilation = m.dilation;
        s.arterial_oxygen_mL_per_mL = arterial;
        s.mixed_venous_oxygen_mL_per_mL = venous;
        s.mixed_venous_saturation = saturation;
        s.demand_mL_s = m.demand_mL_s;
        s.delivery_mL_s = delivery;
        s.stroke_work_mmHg_mL = m.last_work_mmHg_mL;
        s.potential_mmHg_mL = m.last_potential_mmHg_mL;
        s.energetic_area_mmHg_mL = std::max(0.0, m.last_work_mmHg_mL) + m.last_potential_mmHg_mL;
    }
    if (boundary) {
        complete_beat_ = true;
        beat_elapsed_s_ = 0;
    }
    previous_phase_ = phase;
    beat_elapsed_s_ += dt;
    pending_oxygen_ = true;
}

double CoronaryMechanics::consume_oxygen(const CoronaryParameters& p, CoronarySample& sample, double tissue_oxygen_g, double dt)
{
    if (!pending_oxygen_)
        throw std::logic_error("Myocardial oxygen sink has no accepted cardiovascular step.");
    const double oxygen_density = substances_->GetO2().GetDensity(MassPerVolumeUnit::g_Per_mL);
    std::array<double, 2> potential{};
    double total = 0;
    for (std::size_t i = 0; i < sample.size(); ++i) {
        potential[i] = std::min(sample[i].demand_mL_s, p.max_extraction * sample[i].delivery_mL_s);
        total += potential[i];
    }
    const double requested_g = total * dt * oxygen_density;
    const double consumed_g = std::min(requested_g, std::max(0.0, tissue_oxygen_g));
    const double fraction = requested_g > 0 ? consumed_g / requested_g : 0;
    for (std::size_t i = 0; i < sample.size(); ++i) {
        auto& s = sample[i];
        s.consumed_mL_s = fraction * potential[i];
        s.extraction = s.delivery_mL_s > 0 ? s.consumed_mL_s / s.delivery_mL_s : 0;
        s.unmet_mL_s = std::max(0.0, s.demand_mL_s - s.consumed_mL_s);
        auto& m = energetics_[i];
        const double unmet_fraction = s.demand_mL_s > 0 ? s.unmet_mL_s / s.demand_mL_s : 0;
        const double denom = std::max(1e-6, 1.0 - p.deficit_threshold);
        const double target = std::clamp((unmet_fraction - p.deficit_threshold) / denom, 0.0, 1.0);
        const double tau = target > m.oxygen_deficit ? p.deficit_rise_tau_s : p.deficit_recovery_tau_s;
        m.oxygen_deficit = approach(m.oxygen_deficit, target, dt, tau);
        s.oxygen_deficit = m.oxygen_deficit;
        s.contractility_modifier = p.contractility_feedback
            ? contractility_modifier(i, p.max_contractility_reduction)
            : 1.0;
    }
    pending_oxygen_ = false;
    return consumed_g;
}

double CoronaryMechanics::contractility_modifier(std::size_t i, double max_contractility_reduction) const
{
    return 1.0 - max_contractility_reduction * energetics_.at(i).oxygen_deficit;
}

void CoronaryMechanics::write(std::ostream& out) const
{
    if (pending_oxygen_)
        throw std::logic_error("Save the coronary state after native tissue consumption.");
    out << ' ' << previous_phase_ << ' ' << beat_elapsed_s_ << ' ' << complete_beat_;
    for (std::size_t i = 0; i < territories_.size(); ++i) {
        const auto& m = energetics_[i];
        out << ' ' << filtered_pressure_mmHg_[i] << ' ' << pressure_tone_[i];
        for (double value : {m.demand_mL_s, m.delivery_mL_s, m.dilation, m.previous_volume_mL,
                             m.previous_pressure_mmHg, m.work_mmHg_mL, m.end_systolic_volume_mL,
                             m.potential_mmHg_mL, m.activation_peak, m.inotropy_peak,
                             m.last_work_mmHg_mL, m.last_potential_mmHg_mL, m.oxygen_deficit})
            out << ' ' << value;
    }
}

void CoronaryMechanics::read(std::istream& in)
{
    if (!(in >> previous_phase_ >> beat_elapsed_s_ >> complete_beat_) ||
        !(previous_phase_ >= -1 && previous_phase_ <= 1 && beat_elapsed_s_ >= 0 && std::isfinite(beat_elapsed_s_)))
        throw std::runtime_error("Invalid coronary cycle state.");
    for (std::size_t i = 0; i < territories_.size(); ++i) {
        if (!(in >> filtered_pressure_mmHg_[i] >> pressure_tone_[i]) ||
            !std::isfinite(filtered_pressure_mmHg_[i]) ||
            !(pressure_tone_[i] > 0.0 && std::isfinite(pressure_tone_[i])))
            throw std::runtime_error("Invalid coronary pressure controller state.");
        auto& m = energetics_[i];
        for (auto* value : {&m.demand_mL_s, &m.delivery_mL_s, &m.dilation, &m.previous_volume_mL,
                            &m.previous_pressure_mmHg, &m.work_mmHg_mL, &m.end_systolic_volume_mL,
                            &m.potential_mmHg_mL, &m.activation_peak, &m.inotropy_peak,
                            &m.last_work_mmHg_mL, &m.last_potential_mmHg_mL, &m.oxygen_deficit}) {
            if (!(in >> *value) || !std::isfinite(*value))
                throw std::runtime_error("Invalid coronary energetics state.");
        }
        if (!(m.dilation >= 0 && m.dilation < 1.0 && m.demand_mL_s >= 0 &&
              m.oxygen_deficit >= 0 && m.oxygen_deficit <= 1))
            throw std::runtime_error("Out-of-range coronary energetics state.");
    }
}

}
