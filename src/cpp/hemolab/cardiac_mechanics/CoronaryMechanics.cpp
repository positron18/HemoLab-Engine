#include "CoronaryMechanics.h"

#include "engine/common/controller/CircuitManager.h"
#include "cdm/circuit/fluid/SEFluidCircuit.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/compartment/fluid/SELiquidCompartmentGraph.h"
#include "cdm/compartment/fluid/SELiquidCompartmentLink.h"
#include "engine/common/controller/CompartmentManager.h"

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
constexpr double minimum_tone = 0.22;
constexpr double maximum_tone = 2.7;

double approach(double state, double target, double dt, double tau)
{
    return state + (target - state) * -std::expm1(-dt / tau);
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
                                     SEFluidCircuit& circuit, bool restored)
{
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
    auto& cava = required(compartments.GetLiquidCompartment("VenaCava"), "VenaCava");
    auto& existing_in = required(compartments.GetLiquidLink("AortaToMyocardium"), "AortaToMyocardium");
    auto& existing_out = required(compartments.GetLiquidLink("MyocardiumToVenaCava"), "MyocardiumToVenaCava");

    const double current = lv.GetVolume(volume);
    const double pending = lv.GetNextVolume(volume);
    const double baseline = lv.GetVolumeBaseline(volume);
    auto& rv = added_node("HemoLabRVCoronaryBed", lv.GetPressure(pressure));
    constexpr std::array fractions{0.76, 0.24};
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
        if (!restored) {
            const double whole_bed = old_in.GetResistance(resistance) + old_micro.GetResistance(resistance);
            seed_resistance(inlet, 0.22 * whole_bed / fractions[i]);
            seed_resistance(outlet, 0.78 * whole_bed / fractions[i]);
            const double c = std::min(0.13 * fractions[i], bed.GetVolume(volume) / 180.0);
            if (!(c > 0))
                throw std::runtime_error("Nonpositive myocardial volume during coronary attachment.");
            storage.GetComplianceBaseline().SetValue(c, compliance);
            storage.GetCompliance().SetValue(c, compliance);
            storage.GetNextCompliance().SetValue(c, compliance);
            source.GetPressureSourceBaseline().SetValue(0, pressure);
            source.GetPressureSource().SetValue(0, pressure);
            source.GetNextPressureSource().SetValue(0, pressure);

            auto& in_link = i == 0 ? existing_in : compartments.CreateLiquidLink(aorta, blood, name + "InletLink");
            auto& out_link = i == 0 ? existing_out : compartments.CreateLiquidLink(blood, cava, name + "OutletLink");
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
        compartments.GetCardiovascularGraph().StateChange();
        active_graph.StateChange();
        compartments.UpdateLinks(active_graph);
    }
}

void CoronaryMechanics::validate(const CoronaryParameters& p)
{
    for (const double x : p.inlet_resistance_multiplier)
        if (!(std::isfinite(x) && x >= 1 && x <= 1000))
            throw std::invalid_argument("Coronary inlet resistance multipliers must be in [1, 1000].");
}

CoronaryMechanics::Step::Step(CoronaryMechanics& model, const CoronaryParameters& parameters,
                              const std::array<double, 2>& envelope_mmHg,
                              const std::array<double, 2>& cavity_mmHg)
    : model_(model)
{
    constexpr std::array compression_fraction{0.80, 0.52};
    for (std::size_t i = 0; i < model_.territories_.size(); ++i) {
        const auto& t = model_.territories_[i];
        previous_source_[i] = t.external->GetNextPressureSource(pressure);
        previous_feed_[i] = t.inlet->GetNextResistance(resistance);
        previous_micro_[i] = t.outlet->GetNextResistance(resistance);
        const double external = parameters.compression
            ? envelope_mmHg[i] + compression_fraction[i] * std::max(0.0, cavity_mmHg[i] - envelope_mmHg[i])
            : 0.0;
        t.external->GetNextPressureSource().SetValue(external, pressure);
        t.inlet->GetNextResistance().SetValue(
            parameters.inlet_resistance_multiplier[i] * t.inlet->GetResistanceBaseline(resistance), resistance);
        const double tone = parameters.autoregulation ? model_.pressure_tone_[i] : 1.0;
        t.outlet->GetNextResistance().SetValue(tone * t.outlet->GetResistanceBaseline(resistance), resistance);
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

void CoronaryMechanics::advance_tone(const CoronaryParameters& p, CoronarySample& sample, double dt)
{
    for (std::size_t i = 0; i < sample.size(); ++i) {
        const auto& t = territories_[i];
        auto& s = sample[i];
        const double driving = s.arterial_mmHg - s.venous_mmHg;
        filtered_pressure_mmHg_[i] = approach(filtered_pressure_mmHg_[i], driving, dt, 1.0);
        const double normalized = filtered_pressure_mmHg_[i] / 90.0;
        const double target = (normalized - 0.22 * p.inlet_resistance_multiplier[i]) / 0.78;
        pressure_tone_[i] = approach(pressure_tone_[i],
            std::clamp(target, minimum_tone, maximum_tone), dt, 3.0);
        s.filtered_perf_pressure_mmHg = filtered_pressure_mmHg_[i];
        s.resistance_fraction = s.micro_resistance / t.outlet->GetResistanceBaseline(resistance);
    }
}

void CoronaryMechanics::write(std::ostream& out) const
{
    for (std::size_t i = 0; i < territories_.size(); ++i)
        out << ' ' << filtered_pressure_mmHg_[i] << ' ' << pressure_tone_[i];
}

void CoronaryMechanics::read(std::istream& in)
{
    for (std::size_t i = 0; i < territories_.size(); ++i) {
        if (!(in >> filtered_pressure_mmHg_[i] >> pressure_tone_[i]) ||
            !std::isfinite(filtered_pressure_mmHg_[i]) ||
            !(pressure_tone_[i] >= minimum_tone && pressure_tone_[i] <= maximum_tone))
            throw std::runtime_error("Invalid coronary pressure controller state.");
    }
}

}
