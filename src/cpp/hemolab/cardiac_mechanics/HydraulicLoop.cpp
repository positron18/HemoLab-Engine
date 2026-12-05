#include "HydraulicLoop.h"

#include "engine/PulseEngine.h"
#include "cdm/circuit/SECircuitManager.h"
#include "cdm/circuit/fluid/SEFluidCircuit.h"
#include "cdm/circuit/fluid/SEFluidCircuitCalculator.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

namespace hemolab::cardiac {
namespace {

const auto& pressure = PressureUnit::mmHg;
const auto& volume = VolumeUnit::mL;
const auto& flow = VolumePerTimeUnit::mL_Per_s;
const auto& compliance = VolumePerPressureUnit::mL_Per_mmHg;
const auto& resistance = PressureTimePerVolumeUnit::mmHg_s_Per_mL;
const auto& inertance = PressureTimeSquaredPerVolumeUnit::mmHg_s2_Per_mL;

} // namespace

struct HydraulicLoop::NativeCircuit {
    Logger logger;
    SECircuitManager manager{&logger};
    SEFluidCircuit& circuit = manager.CreateFluidCircuit("HemoLab single ventricle");
    SEFluidCircuitCalculator solver{compliance, flow, inertance, pressure, volume, resistance, &logger};
    Ventricle chamber;
    double dt;
    double inlet_R, outlet_R, systemic_R;
    bool open;
    bool failed = false;
    unsigned long long steps = 0;
    double initial_total = 0.0;
    double boundary_exchange = 0.0;
    std::vector<SEFluidCircuitNode*> stores;
    SEFluidCircuitNode *ventricle, *external, *storage_reference, *arterial, *venous;
    SEFluidCircuitPath *external_source, *offset_source, *storage, *inlet, *outlet;
    SEFluidCircuitPath *systemic = nullptr, *inlet_source = nullptr, *outlet_source = nullptr;

    NativeCircuit(double timestep, const LoopParameters& p, std::optional<BoundaryPressures> boundaries)
        : chamber(p.ventricle), dt(timestep), inlet_R(p.inlet_resistance_mmHg_s_per_mL),
          outlet_R(p.outlet_resistance_mmHg_s_per_mL), systemic_R(p.systemic_resistance_mmHg_s_per_mL),
          open(boundaries.has_value())
    {
        for (double value : {dt, p.inlet_resistance_mmHg_s_per_mL, p.outlet_resistance_mmHg_s_per_mL,
                             p.systemic_resistance_mmHg_s_per_mL, p.venous_compliance_mL_per_mmHg,
                             p.arterial_compliance_mL_per_mmHg})
            if (!(value > 0) || !std::isfinite(value))
                throw std::invalid_argument("Timestep, vascular compliance and resistance must be positive and finite.");

        logger.LogToConsole(false);
        auto& ground = node("ground", 0);
        ground.SetAsReferenceNode();
        const auto initial = chamber.evaluate(0, p.initial_ventricular_mL);
        const double initial_offset = initial.pressure_mmHg - initial.derivative_mmHg_per_mL *
            (p.initial_ventricular_mL - chamber.reference_volume_mL());

        external = &node("physical external pressure", p.initial_external_mmHg);
        external_source = &source(ground, *external, "external load", p.initial_external_mmHg);
        storage_reference = &node("affine storage reference", p.initial_external_mmHg + initial_offset);
        offset_source = &source(*external, *storage_reference, "affine constitutive offset", initial_offset);
        ventricle = &node("ventricle", p.initial_external_mmHg + initial.pressure_mmHg, p.initial_ventricular_mL);
        storage = &store(*ventricle, *storage_reference, "ventricular storage", 1 / initial.derivative_mmHg_per_mL);

        const double venous_pressure = open ? boundaries->inlet_mmHg : p.initial_venous_mmHg;
        const double arterial_pressure = open ? boundaries->outlet_mmHg : p.initial_arterial_mmHg;
        venous = &node("venous inlet", venous_pressure, open ? std::nullopt :
            std::optional{p.venous_reference_mL + p.venous_compliance_mL_per_mmHg * venous_pressure});
        arterial = &node("arterial outlet", arterial_pressure, open ? std::nullopt :
            std::optional{p.arterial_reference_mL + p.arterial_compliance_mL_per_mmHg * arterial_pressure});
        if (open) {
            inlet_source = &source(ground, *venous, "prescribed inlet", venous_pressure);
            outlet_source = &source(ground, *arterial, "prescribed outlet", arterial_pressure);
        } else {
            store(*venous, ground, "venous storage", p.venous_compliance_mL_per_mmHg);
            store(*arterial, ground, "arterial storage", p.arterial_compliance_mL_per_mmHg);
            systemic = &resistor(*arterial, *venous, "systemic resistance", p.systemic_resistance_mmHg_s_per_mL);
        }

        auto& inlet_junction = node("inlet junction", venous_pressure);
        auto& outlet_junction = node("outlet junction", arterial_pressure);
        resistor(*venous, inlet_junction, "inlet resistance", p.inlet_resistance_mmHg_s_per_mL);
        resistor(outlet_junction, *arterial, "outlet resistance", p.outlet_resistance_mmHg_s_per_mL);
        inlet = &circuit.CreatePath(inlet_junction, *ventricle, "inlet valve");
        outlet = &circuit.CreatePath(*ventricle, outlet_junction, "outlet valve");
        inlet->SetNextValve(eGate::Open);
        outlet->SetNextValve(eGate::Open);
        circuit.SetNextAndCurrentFromBaselines();
        circuit.StateChange();

        for (auto* reservoir : stores)
            initial_total += reservoir->GetVolume(volume);
    }

    SEFluidCircuitNode& node(const char* name, double p, std::optional<double> v = std::nullopt)
    {
        if (!std::isfinite(p) || (v && (!std::isfinite(*v) || *v <= 0)))
            throw std::invalid_argument("Invalid initial pressure or reservoir volume.");
        auto& n = circuit.CreateNode(name);
        n.GetPressure().SetValue(p, pressure);
        if (v) {
            n.GetVolumeBaseline().SetValue(*v, volume);
            stores.push_back(&n);
        }
        return n;
    }

    SEFluidCircuitPath& source(SEFluidCircuitNode& from, SEFluidCircuitNode& to, const char* name, double value)
    {
        auto& path = circuit.CreatePath(from, to, name);
        path.GetPressureSourceBaseline().SetValue(value, pressure);
        return path;
    }

    SEFluidCircuitPath& store(SEFluidCircuitNode& from, SEFluidCircuitNode& to, const char* name, double value)
    {
        auto& path = circuit.CreatePath(from, to, name);
        path.GetComplianceBaseline().SetValue(value, compliance);
        return path;
    }

    SEFluidCircuitPath& resistor(SEFluidCircuitNode& from, SEFluidCircuitNode& to, const char* name, double value)
    {
        auto& path = circuit.CreatePath(from, to, name);
        path.GetResistanceBaseline().SetValue(value, resistance);
        return path;
    }

    Sample step(double load, std::optional<BoundaryPressures> boundaries)
    {
        if (failed)
            throw std::logic_error("Cannot reuse a circuit after a failed step.");
        if (!std::isfinite(load) || boundaries.has_value() != open ||
            (boundaries && (!std::isfinite(boundaries->inlet_mmHg) || !std::isfinite(boundaries->outlet_mmHg))))
            throw std::invalid_argument("Step requires finite pressures and the boundary mode selected at construction.");

        failed = true;
        const double t = (steps + 1) * dt;
        const double prior_volume = ventricle->GetVolume(volume);
        const double reference_volume = chamber.reference_volume_mL();
        double trial_volume = prior_volume;
        external_source->GetNextPressureSource().SetValue(load, pressure);
        if (open) {
            inlet_source->GetNextPressureSource().SetValue(boundaries->inlet_mmHg, pressure);
            outlet_source->GetNextPressureSource().SetValue(boundaries->outlet_mmHg, pressure);
        }

        for (int attempt = 1; attempt <= 24; ++attempt) {
            const auto tangent = chamber.evaluate(t, trial_volume);
            const double tangent_compliance = 1 / tangent.derivative_mmHg_per_mL;
            const double offset = tangent.pressure_mmHg -
                tangent.derivative_mmHg_per_mL * (trial_volume - reference_volume);
            storage->GetNextCompliance().SetValue(tangent_compliance, compliance);
            offset_source->GetNextPressureSource().SetValue(offset, pressure);

            // Pulse adds trial storage changes to NextVolume. Start each trial at the
            // last committed inventory while keeping the current pressure and stamp.
            for (auto* reservoir : stores)
                reservoir->GetNextVolume().SetValue(reservoir->GetVolume(volume), volume);
            solver.Process(circuit, dt);

            Sample s{};
            s.time_s = t;
            s.volume_mL = ventricle->GetNextVolume(volume);
            s.ventricular_mmHg = ventricle->GetNextPressure(pressure);
            s.external_mmHg = external->GetNextPressure(pressure);
            s.storage_reference_mmHg = storage_reference->GetNextPressure(pressure);
            const auto exact = chamber.evaluate(t, s.volume_mL);
            s.transmural_mmHg = s.ventricular_mmHg - s.external_mmHg;
            s.law_error_mmHg = s.transmural_mmHg - exact.pressure_mmHg;
            if (!std::isfinite(s.law_error_mmHg))
                throw std::runtime_error("Native circuit returned a nonfinite pressure residual.");
            if (std::abs(s.law_error_mmHg) > 1e-10) {
                trial_volume = s.volume_mL;
                continue;
            }

            s.venous_mmHg = venous->GetNextPressure(pressure);
            s.arterial_mmHg = arterial->GetNextPressure(pressure);
            s.inlet_mL_per_s = inlet->GetNextFlow(flow);
            s.outlet_mL_per_s = outlet->GetNextFlow(flow);
            s.systemic_mL_per_s = systemic ? systemic->GetNextFlow(flow) : 0;
            s.inlet_conducting = inlet->GetNextValve() == eGate::Closed;
            s.outlet_conducting = outlet->GetNextValve() == eGate::Closed;
            s.activation = exact.activation;
            s.passive_mmHg = exact.passive_mmHg;
            s.differential_mL_per_mmHg = 1 / exact.derivative_mmHg_per_mL;
            const double stressed_volume = s.volume_mL - reference_volume;
            s.secant_mL_per_mmHg = exact.pressure_mmHg == 0 ? s.differential_mL_per_mmHg :
                stressed_volume / exact.pressure_mmHg;
            s.charge_error_mL = tangent_compliance * (s.ventricular_mmHg - s.storage_reference_mmHg) - stressed_volume;
            const double transferred = dt * (s.inlet_mL_per_s - s.outlet_mL_per_s);
            s.continuity_error_mL = s.volume_mL - prior_volume - transferred;
            s.boundary_exchange_mL = open ? boundary_exchange + transferred : 0;
            for (const auto* reservoir : stores)
                s.total_mL += reservoir->GetNextVolume(volume);
            s.inventory_error_mL = s.total_mL - initial_total - s.boundary_exchange_mL;
            // End-of-step nodal pressure times transported volume is the
            // discrete circuit work. This checks hydraulic power accounting.
            const double resistor_work = dt * (inlet_R * s.inlet_mL_per_s * s.inlet_mL_per_s +
                outlet_R * s.outlet_mL_per_s * s.outlet_mL_per_s +
                systemic_R * s.systemic_mL_per_s * s.systemic_mL_per_s);
            double storage_work = 0;
            for (const auto* reservoir : stores)
                storage_work += reservoir->GetNextPressure(pressure) *
                    (reservoir->GetNextVolume(volume) - reservoir->GetVolume(volume));
            const double boundary_work = open ?
                dt * (s.venous_mmHg * s.inlet_mL_per_s - s.arterial_mmHg * s.outlet_mL_per_s) : 0;
            s.hydraulic_work_error_mmHg_mL = storage_work + resistor_work - boundary_work;
            s.trials = attempt;

            for (double residual : {s.charge_error_mL, s.continuity_error_mL, s.inventory_error_mL})
                if (!std::isfinite(residual) || std::abs(residual) > 1e-7)
                    throw std::runtime_error("Native circuit storage or continuity residual exceeded 1e-7 mL.");
            solver.PostProcess(circuit);
            boundary_exchange = s.boundary_exchange_mL;
            ++steps;
            failed = false;
            return s;
        }

        throw std::runtime_error("Constitutive iteration failed at t=" + std::to_string(t));
    }
};

HydraulicLoop::HydraulicLoop(double dt, LoopParameters parameters, std::optional<BoundaryPressures> boundaries)
    : native_(std::make_unique<NativeCircuit>(dt, parameters, boundaries))
{
}

HydraulicLoop::~HydraulicLoop() = default;

Sample HydraulicLoop::step(double external, std::optional<BoundaryPressures> boundaries)
{
    return native_->step(external, boundaries);
}

} // namespace hemolab::cardiac
