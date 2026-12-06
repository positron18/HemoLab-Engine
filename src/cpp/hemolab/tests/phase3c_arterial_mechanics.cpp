#include "hemolab/cardiac_mechanics/PulseBiventricular.h"
#include "engine/common/Engine.h"
#include "engine/common/controller/Controller.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/circuit/SECircuitManager.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace hemolab::cardiac;

namespace {
const auto& mmHg = PressureUnit::mmHg;
const auto& mL = VolumeUnit::mL;
const auto& flow = VolumePerTimeUnit::mL_Per_s;
const auto& c_unit = VolumePerPressureUnit::mL_Per_mmHg;
const auto& r_unit = PressureTimePerVolumeUnit::mmHg_s_Per_mL;
const auto& l_unit = PressureTimeSquaredPerVolumeUnit::mmHg_s2_Per_mL;

void expect(bool pass, const char* message)
{
    if (!pass)
        throw std::runtime_error(message);
}

void near(double actual, double expected, double tolerance, const char* message)
{
    expect(std::isfinite(actual) && std::abs(actual - expected) <= tolerance, message);
}

void verify_wall()
{
    near(arterial_wall(100, 100, 95, 1.4).pressure_mmHg, 95, 1e-12, "Reference pressure");
    near(arterial_wall(100, 100, 95, 1.4).elastance_mmHg_per_mL, 1 / 1.4, 1e-12, "Reference elastance");
    for (double v : {30., 80., 100., 120., 150.}) {
        const auto law = arterial_wall(v, 100, 95, 1.4);
        const double difference = (arterial_wall(v + 1e-4, 100, 95, 1.4).pressure_mmHg -
                                   arterial_wall(v - 1e-4, 100, 95, 1.4).pressure_mmHg) / 2e-4;
        near(law.elastance_mmHg_per_mL, difference, 5e-9, "Arterial tangent");
    }
    expect(arterial_wall(140, 100, 95, 1.4).elastance_mmHg_per_mL > 1 / 1.4, "Arterial stiffening");
}

double verify_rlc(double dt)
{
    Logger logger;
    logger.LogToConsole(false);
    SECircuitManager circuits(&logger);
    auto& circuit = circuits.CreateFluidCircuit("Phase3C_RLC");
    auto& ground = circuit.CreateNode("Ground");
    ground.SetAsReferenceNode();
    ground.GetPressure().SetValue(0, mmHg);
    auto& source = circuit.CreateNode("Source");
    source.GetPressure().SetValue(0, mmHg);
    auto& joint = circuit.CreateNode("Joint");
    joint.GetPressure().SetValue(0, mmHg);
    auto& reservoir = circuit.CreateNode("Reservoir");
    reservoir.GetPressure().SetValue(0, mmHg);
    reservoir.GetVolumeBaseline().SetValue(100, mL);
    auto& input = circuit.CreatePath(ground, source, "SourcePressure");
    input.GetPressureSourceBaseline().SetValue(0, mmHg);
    circuit.CreatePath(source, joint, "Resistance").GetResistanceBaseline().SetValue(0.2, r_unit);
    auto& inertial = circuit.CreatePath(joint, reservoir, "Inertance");
    inertial.GetInertanceBaseline().SetValue(0.1, l_unit);
    circuit.CreatePath(reservoir, ground, "Compliance").GetComplianceBaseline().SetValue(1, c_unit);
    circuit.SetNextAndCurrentFromBaselines();
    circuit.StateChange();

    SEFluidCircuitCalculator calculator{c_unit, flow, l_unit, mmHg, mL, r_unit, &logger};
    double integral = 0, rms_squared = 0, flow_squared = 0;
    const auto steps = static_cast<unsigned>(std::lround(5 / dt));
    for (unsigned i = 1; i <= steps; ++i) {
        const double t = i * dt;
        input.GetNextPressureSource().SetValue(10, mmHg);
        calculator.Process(circuit, dt);
        calculator.PostProcess(circuit);
        const double q = inertial.GetFlow(flow);
        integral += q * dt;
        const double p_ref = 10 * (1 - std::exp(-t) * (std::cos(3 * t) + std::sin(3 * t) / 3));
        const double q_ref = (10 / 0.3) * std::exp(-t) * std::sin(3 * t);
        rms_squared += std::pow(reservoir.GetPressure(mmHg) - p_ref, 2);
        flow_squared += std::pow(q - q_ref, 2);
        near(reservoir.GetVolume(mL) - integral, 100, 1e-10, "Closed RLC storage ledger");
    }
    const double p_error = std::sqrt(rms_squared / steps);
    const double q_error = std::sqrt(flow_squared / steps);
    std::cout << dt << ',' << p_error << ',' << q_error << '\n';
    expect(q_error < 20 * dt, "RLC flow error exceeds discrete reference envelope");
    return p_error;
}

void snapshot(PhysiologyEngine& engine, const char* file)
{
    std::string blob;
    expect(engine.SerializeToString(blob, eSerializationFormat::JSON), "Snapshot serialization failed");
    std::ofstream out(file);
    out << blob;
    out.close();
    expect(static_cast<bool>(out), "Snapshot write failed");
}
} // namespace

int main(int argc, char** argv)
try {
    if (argc == 2 && std::string(argv[1]) == "--laws") {
        verify_wall();
        std::cout << "dt_s,pressure_rms_mmHg,flow_rms_mL_s\n";
        const double coarse = verify_rlc(0.005);
        const double mid = verify_rlc(0.002);
        const double fine = verify_rlc(0.001);
        expect(coarse < 0.04 && mid < coarse && fine < mid, "RLC reference refinement");
        return 0;
    }
    expect(argc == 4 || argc == 6, "Provide state, finite|dynamic and a checkpoint or rollback snapshot pair.");
    const bool dynamic = std::string(argv[2]) == "dynamic";
    auto engine = CreatePulseEngine();
    engine->GetLogger()->LogToConsole(false);
    expect(engine->SerializeFromFile(argv[1]), "Fixture load failed");
    auto& data = dynamic_cast<pulse::Engine&>(*engine).GetController().GetData();
    auto& circuit = data.GetCircuits().GetActiveCardiovascularCircuit();
    auto& compartments = data.GetCompartments();
    const auto& graph = compartments.GetActiveCardiovascularGraph();
    const auto volume = [&](const char* name) { return compartments.GetLiquidCompartment(name)->GetVolume(mL); };
    const double aorta_before = volume("Aorta"), right_before = volume("RightHeart");
    const auto before = inventory(graph);
    BiventricularParameters p;
    p.coupling = CouplingMode::SeptumAndPericardium;
    p.arterial.dynamic_valves = dynamic;
    PulseBiventricular model(*engine, CardiacMode::AdvancedVascular, p);
    const auto after = inventory(graph);
    near(volume("Aorta"), aorta_before, 1e-11, "Attachment changed systemic blood volume");
    near(volume("RightHeart"), right_before, 1e-11, "Attachment changed right heart liquid volume");
    near(after.sodium_mg, before.sodium_mg, 1e-11, "Attachment changed sodium");
    near(after.hemoglobin_mg, before.hemoglobin_mg, 1e-9, "Attachment changed hemoglobin");

    bool fractional_opening = false;
    for (int step = 0; step < 420; ++step) {
        expect(engine->AdvanceModelTime(), "Advanced vascular step failed");
        const auto& d = model.diagnostics();
        near(d.arteries.wall_error_mmHg, 0, 1e-8, "Arterial wall residual");
        near(d.arteries.charge_error_mL, 0, 1e-7, "Arterial charge residual");
        near(d.arteries.continuity_error_mL, 0, 1e-7, "Arterial continuity residual");
        near(d.circuit_storage_error_mL, 0, 1e-7, "Aggregate storage residual");
        near(d.sodium_transport_delta_mg, 0, 1e-7, "Sodium advection ledger");
        near(d.hemoglobin_transport_delta_mg, 0, 1e-5, "Hemoglobin advection ledger");
        for (const auto& valve : d.arteries.valves) {
            expect(valve.opening >= 0 && valve.opening <= 1, "Valve opening bounds");
            expect(valve.dissipation_mmHg_mL_per_s >= -1e-7, "Valve must dissipate energy");
            fractional_opening |= valve.opening > 0.05 && valve.opening < 0.95;
        }
    }
    expect(fractional_opening == dynamic, "Valve opening state does not match selected mode");
    const double dt = engine->GetTimeStep(TimeUnit::s);
    auto evaluate = [&](PhysiologyEngine& patient, SEFluidCircuit& network) {
        SEFluidCircuitCalculator solver{c_unit, flow, l_unit, mmHg, mL, r_unit, patient.GetLogger()};
        PulseBiventricular::solve(network, solver, dt, 0.88, 1, 1);
    };
    if (argc == 6) {
        expect(std::string(argv[3]) == "--rollback", "Unknown rollback mode");
        auto& missing = circuit.CreatePath(*circuit.GetNode("LeftHeart2"), *circuit.GetNode("Ground"),
                                           "Test unmatched atrial efflux");
        missing.GetNextFlowSource().SetValue(1, flow);
        circuit.StateChange();
        snapshot(*engine, argv[4]);
        bool rejected = false;
        try {
            evaluate(*engine, circuit);
        } catch (const std::runtime_error& error) {
            rejected = std::string(error.what()).starts_with("Integrated circuit balance failed: LA");
        }
        expect(rejected, "Force an accepted-trial gate to reject unmatched hydraulic efflux");
        snapshot(*engine, argv[5]);
        return 0;
    }

    auto tuned = p.arterial;
    tuned.systemic_stiffness = 1.25;
    model.set_arterial_parameters(tuned);
    model.save(argv[3]);
    auto restored_engine = CreatePulseEngine();
    restored_engine->GetLogger()->LogToConsole(false);
    auto restored = PulseBiventricular::restore(*restored_engine, argv[3]);
    std::filesystem::remove(argv[3]);
    near(restored->parameters().arterial.systemic_stiffness, 1.25, 0, "Restored configured stiffness");
    expect(restored->parameters().arterial.dynamic_valves == dynamic, "Restored valve topology");
    for (int step = 0; step < 240; ++step) {
        expect(engine->AdvanceModelTime() && restored_engine->AdvanceModelTime(), "Continuation failed");
        const auto& a = model.diagnostics();
        const auto& b = restored->diagnostics();
        near(a.phase, b.phase, 0, "Restored native phase");
        near(a.p_tm_lv_mmHg, b.p_tm_lv_mmHg, 1e-7, "Restored ventricular mechanics");
        for (unsigned i = 0; i < a.arteries.valves.size(); ++i) {
            near(a.arteries.valves[i].opening, b.arteries.valves[i].opening, 1e-8, "Restored valve opening");
            near(a.arteries.valves[i].flow_mL_per_s, b.arteries.valves[i].flow_mL_per_s, 1e-7, "Restored valve flow");
        }
    }

    auto& shifted = dynamic_cast<pulse::Engine&>(*restored_engine).GetController().GetData().GetCircuits();
    auto& shifted_cv = shifted.GetActiveCardiovascularCircuit();
    auto shift = [](SEFluidCircuit& network, double amount) {
        for (auto* n : network.GetNodes()) {
            if (n->HasPressure())
                IncrementOverride(n->GetPressure(), amount, mmHg);
            if (n->HasNextPressure())
                IncrementOverride(n->GetNextPressure(), amount, mmHg);
        }
    };
    shift(shifted_cv, 7);
    shift(shifted.GetActiveRespiratoryCircuit(), 13);
    evaluate(*engine, circuit);
    evaluate(*restored_engine, shifted_cv);
    for (const char* name : {"HemoLabAorticRoot", "HemoLabDescendingThoracicAorta", "Aorta1",
                            "HemoLabPulmonaryTrunk", "HemoLabPeripheralArtery", "LeftHeart1"}) {
        const auto& x = *circuit.GetNode(name);
        const auto& y = *shifted_cv.GetNode(name);
        near(y.GetNextPressure(mmHg) - x.GetNextPressure(mmHg), 7, 1e-7, "Arterial gauge pressure");
        near(x.GetNextVolume(mL), y.GetNextVolume(mL), 1e-8, "Arterial gauge storage");
    }
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
