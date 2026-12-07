#include "hemolab/cardiac_mechanics/PulseBiventricular.h"
#include "engine/common/Engine.h"
#include "engine/common/controller/Controller.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/circuit/SECircuitManager.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>

using namespace hemolab::cardiac;

namespace {
void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void near(double actual, double expected, double tolerance, const char* message)
{
    require(std::isfinite(actual) && std::abs(actual - expected) <= tolerance, message);
}
void pressure_sweep()
{
    const auto& mmHg = PressureUnit::mmHg;
    const auto& mL = VolumeUnit::mL;
    const auto& flow = VolumePerTimeUnit::mL_Per_s;
    const auto& resistance = PressureTimePerVolumeUnit::mmHg_s_Per_mL;
    const auto& compliance = VolumePerPressureUnit::mL_Per_mmHg;
    Logger logger;
    logger.LogToConsole(false);
    SECircuitManager circuits(&logger);
    auto& circuit = circuits.CreateFluidCircuit("Phase3DCoronaryPressure");
    auto& zero = circuit.CreateNode("Drain");
    zero.SetAsReferenceNode();
    zero.GetPressure().SetValue(0, mmHg);
    auto& root = circuit.CreateNode("ArterialSupply");
    root.GetPressure().SetValue(90, mmHg);
    auto& bed = circuit.CreateNode("CoronaryBed");
    bed.GetVolumeBaseline().SetValue(40, mL);
    bed.GetPressure().SetValue(70.2, mmHg);
    auto& driver = circuit.CreatePath(zero, root, "PerfusionPressure");
    driver.GetPressureSourceBaseline().SetValue(90, mmHg);
    constexpr double feeder = 5, micro = 5 * 0.78 / 0.22, dt = 0.005;
    auto& inlet = circuit.CreatePath(root, bed, "Feeder");
    inlet.GetResistanceBaseline().SetValue(feeder, resistance);
    auto& out = circuit.CreatePath(bed, zero, "Microvasculature");
    out.GetResistanceBaseline().SetValue(micro, resistance);
    circuit.CreatePath(bed, zero, "MyocardialStorage").GetComplianceBaseline().SetValue(0.10, compliance);
    circuit.SetNextAndCurrentFromBaselines();
    circuit.StateChange();
    SEFluidCircuitCalculator solver{compliance, flow, PressureTimeSquaredPerVolumeUnit::mmHg_s2_Per_mL,
        mmHg, mL, resistance, &logger};
    std::cout << "pressure_mmHg,regulated,flow_mL_s,tone,available_mL_O2_s,supply_gap_mL_O2_s\n";
    for (bool regulated : {false, true}) {
        for (double perfusion : {110., 90., 70., 50., 35., 20., 10.}) {
            const double target = regulated ? coronary_pressure_tone_target(perfusion, 1) : 1;
            double tone = out.GetResistance(resistance) / micro;
            double filtered = driver.GetPressureSource(mmHg);
            for (int step = 0; step < 6000; ++step) {
                driver.GetNextPressureSource().SetValue(perfusion, mmHg);
                if (regulated) {
                    filtered += (perfusion - filtered) * -std::expm1(-dt);
                    tone += (coronary_pressure_tone_target(filtered, 1) - tone) * -std::expm1(-dt / 3);
                } else {
                    tone = 1;
                }
                out.GetNextResistance().SetValue(tone * micro, resistance);
                solver.Process(circuit, dt);
                solver.PostProcess(circuit);
            }
            const double q = out.GetFlow(flow);
            near(inlet.GetFlow(flow), q, 0.002, "Pressure sweep must reach hydraulic steady state");
            near(q, perfusion / (feeder + target * micro), 0.002, "Pressure sweep analytical reference");
            if (regulated && perfusion >= 50)
                near(q, 90 / (feeder + micro), 0.002, "Finite-reserve flow plateau");
            const double delivery = 0.20 * q;
            std::cout << perfusion << ',' << regulated << ',' << q << ',' << tone << ','
                      << delivery << ',' << std::max(0.0, 0.25 - 0.90 * delivery) << '\n';
        }
    }
}
}

int main(int argc, char** argv)
try {
    if (argc == 2 && std::string(argv[1]) == "--sweep") {
        pressure_sweep();
        return 0;
    }
    require(argc == 3, "Expected a stabilized state and checkpoint output path");
    auto engine = CreatePulseEngine();
    engine->GetLogger()->LogToConsole(false);
    require(engine->SerializeFromFile(argv[1]), "Native fixture load failed");
    auto& data = dynamic_cast<pulse::Engine&>(*engine).GetController().GetData();
    auto& compartments = data.GetCompartments();
    auto* myocardium = compartments.GetLiquidCompartment(pulse::VascularCompartment::Myocardium);
    require(myocardium != nullptr, "Myocardium vascular compartment absent");
    const auto volume = [&] { return myocardium->GetVolume(VolumeUnit::mL); };
    const double original = volume();
    const auto before = inventory(compartments.GetActiveCardiovascularGraph());
    BiventricularParameters p;
    p.coupling = CouplingMode::SeptumAndPericardium;
    p.arterial.dynamic_valves = true;
    PulseBiventricular model(*engine, CardiacMode::Coronary, p);
    near(volume(), original, 1e-10, "Coronary attachment changed myocardial blood volume");
    const auto after = inventory(compartments.GetActiveCardiovascularGraph());
    near(after.sodium_mg, before.sodium_mg, 1e-10, "Coronary attachment changed sodium");
    near(after.hemoglobin_mg, before.hemoglobin_mg, 1e-8, "Coronary attachment changed hemoglobin");
    std::array<double, 2> integrated{};
    const double dt = engine->GetTimeStep(TimeUnit::s);
    for (int step = 0; step < 800; ++step) {
        require(engine->AdvanceModelTime(), "Coronary hydraulic step failed");
        const auto& d = model.diagnostics();
        near(d.circuit_storage_error_mL, 0, 1e-7, "Aggregate storage");
        near(d.sodium_transport_delta_mg, 0, 1e-7, "Sodium advection ledger");
        near(d.hemoglobin_transport_delta_mg, 0, 1e-5, "Hemoglobin advection ledger");
        for (std::size_t i = 0; i < d.coronary.size(); ++i) {
            near(d.coronary[i].continuity_error_mL, 0, 1e-7, "Coronary continuity");
            require(d.coronary[i].volume_mL > 0, "Negative coronary blood volume");
            integrated[i] += d.coronary[i].inflow_mL_s * dt;
        }
    }
    require(integrated[0] > integrated[1] && integrated[1] > 0, "Both territories must carry net perfusion");
    std::cout << std::setprecision(9) << "Net coronary inflow mL, " << integrated[0] << ", " << integrated[1] << '\n';
    auto regulated = p.coronary;
    regulated.autoregulation = true;
    regulated.inlet_resistance_multiplier[0] = 4;
    model.set_coronary_parameters(regulated);
    for (int step = 0; step < 400; ++step)
        require(engine->AdvanceModelTime(), "Regulated coronary step failed");
    const auto& regulated_sample = model.diagnostics().coronary;
    require(regulated_sample[0].resistance_fraction < regulated_sample[1].resistance_fraction,
            "Selective coronary restriction must recruit local pressure reserve");
    require(regulated_sample[0].resistance_fraction >= 0.22, "Coronary tone reserve bound");
    std::cout << "Restricted and contralateral tone, " << regulated_sample[0].resistance_fraction
              << ", " << regulated_sample[1].resistance_fraction << '\n';
    regulated.energetics = true;
    regulated.inlet_resistance_multiplier[0] = 30;
    model.set_coronary_parameters(regulated);
    for (int step = 0; step < 1200; ++step) {
        require(engine->AdvanceModelTime(), "Myocardial energetics step failed");
        near(model.diagnostics().oxygen_transport_delta_mmol, 0, 1e-8, "Advection oxygen ledger");
        near(model.diagnostics().myocardial_oxygen_sink_residual_g, 0, 1e-10, "Native myocardial oxygen sink ledger");
        for (const auto& s : model.diagnostics().coronary) {
            require(s.demand_mL_s > 0 && s.delivery_mL_s >= 0, "Oxygen content and demand bounds");
            require(s.extraction >= 0 && s.extraction <= 0.90000000001, "Oxygen extraction bounds");
            near(s.demand_mL_s, s.consumed_mL_s + s.unmet_mL_s, 1e-12, "Myocardial oxygen demand ledger");
        }
    }
    const auto& oxygen = model.diagnostics().coronary;
    require(oxygen[0].arterial_oxygen_mL_per_mL > 0.1, "Native oxygen content must include bound hemoglobin");
    require(oxygen[0].energetic_area_mmHg_mL > 0, "Accepted beat work did not enter the demand");
    require(oxygen[0].unmet_mL_s > oxygen[1].unmet_mL_s, "Left coronary restriction must reduce left oxygen availability");
    std::cout << "Left coronary demand/supply/consumption, " << oxygen[0].demand_mL_s << ", "
              << oxygen[0].delivery_mL_s << ", " << oxygen[0].consumed_mL_s << '\n';
    require(oxygen[0].contractility_modifier == 1, "Open-loop mismatch must not depress contractility");
    regulated.contractility_feedback = true;
    model.set_coronary_parameters(regulated);
    for (int step = 0; step < 400; ++step)
        require(engine->AdvanceModelTime(), "Closed-loop coronary step failed");
    const double restricted_gain = model.diagnostics().coronary[0].contractility_modifier;
    require(restricted_gain < 0.9 && restricted_gain >= 0.35 &&
            restricted_gain < model.diagnostics().coronary[1].contractility_modifier,
            "Selective oxygen deficit must depress the left contractile gain");
    model.save(argv[2]);
    auto restarted = CreatePulseEngine();
    restarted->GetLogger()->LogToConsole(false);
    auto restored = PulseBiventricular::restore(*restarted, argv[2]);
    double max_oxygen_difference = 0;
    for (int step = 0; step < 80; ++step) {
        require(engine->AdvanceModelTime() && restarted->AdvanceModelTime(), "Checkpoint continuation failed");
        for (std::size_t i = 0; i < 2; ++i) {
            const auto& a = model.diagnostics().coronary[i];
            const auto& b = restored->diagnostics().coronary[i];
            near(a.inflow_mL_s, b.inflow_mL_s, step == 0 ? 1e-7 : 1e-3, "Coronary restart flow");
            near(a.volume_mL, b.volume_mL, step == 0 ? 1e-7 : 1e-3, "Coronary restart volume");
            near(a.demand_mL_s, b.demand_mL_s, step == 0 ? 1e-9 : 1e-4, "Coronary restart demand");
            const double oxygen_difference = std::abs(a.consumed_mL_s - b.consumed_mL_s);
            if (step == 0)
                near(oxygen_difference, 0, 1e-10, "First accepted restart oxygen command");
            max_oxygen_difference = std::max(max_oxygen_difference, oxygen_difference);
        }
    }
    std::cout << "Maximum restarted oxygen use difference mL/s, " << max_oxygen_difference << '\n';
    require(max_oxygen_difference < 1e-4, "Recovered oxygen trajectory diverged beyond native gas replay envelope");
    regulated.inlet_resistance_multiplier[0] = 1;
    model.set_coronary_parameters(regulated);
    for (int step = 0; step < 1800; ++step)
        require(engine->AdvanceModelTime(), "Closed-loop recovery failed");
    const double recovered_gain = model.diagnostics().coronary[0].contractility_modifier;
    require(recovered_gain > restricted_gain, "Restored perfusion must improve contractile gain");
    std::cout << "Restricted and recovered left gain, " << restricted_gain << ", " << recovered_gain << '\n';

    auto gauge_a = CreatePulseEngine();
    auto gauge_b = CreatePulseEngine();
    gauge_a->GetLogger()->LogToConsole(false);
    gauge_b->GetLogger()->LogToConsole(false);
    const auto model_a = PulseBiventricular::restore(*gauge_a, argv[2]);
    const auto model_b = PulseBiventricular::restore(*gauge_b, argv[2]);
    auto gauge = [](PhysiologyEngine& patient) -> SEFluidCircuit& {
        return dynamic_cast<pulse::Engine&>(patient).GetController().GetData().GetCircuits().GetActiveCardiovascularCircuit();
    };
    for (auto* node : gauge(*gauge_b).GetNodes()) {
        if (node->HasPressure())
            IncrementOverride(node->GetPressure(), 8, PressureUnit::mmHg);
        if (node->HasNextPressure())
            IncrementOverride(node->GetNextPressure(), 8, PressureUnit::mmHg);
    }
    const auto trial = [&](PhysiologyEngine& patient, SEFluidCircuit& network) {
        SEFluidCircuitCalculator solver{VolumePerPressureUnit::mL_Per_mmHg, VolumePerTimeUnit::mL_Per_s,
            PressureTimeSquaredPerVolumeUnit::mmHg_s2_Per_mL, PressureUnit::mmHg, VolumeUnit::mL,
            PressureTimePerVolumeUnit::mmHg_s_Per_mL, patient.GetLogger()};
        PulseBiventricular::solve(network, solver, dt, 0.88, 1, 1);
    };
    trial(*gauge_a, gauge(*gauge_a));
    trial(*gauge_b, gauge(*gauge_b));
    for (std::size_t i = 0; i < 2; ++i) {
        const auto& a = model_a->diagnostics().coronary[i];
        const auto& b = model_b->diagnostics().coronary[i];
        near(a.inflow_mL_s, b.inflow_mL_s, 1e-8, "Coronary gauge-invariant flow");
        near(a.external_mmHg, b.external_mmHg, 1e-8, "Coronary gauge-invariant external load");
    }

    auto& circuit = data.GetCircuits().GetActiveCardiovascularCircuit();
    auto& leak = circuit.CreatePath(*circuit.GetNode("LeftHeart2"), *circuit.GetNode("Ground"), "RejectedPhase3DTestLeak");
    leak.GetNextFlowSource().SetValue(1, VolumePerTimeUnit::mL_Per_s);
    circuit.StateChange();
    auto header = [&](const char* path) {
        model.save(path);
        std::ifstream in(path);
        std::string tag, state;
        std::getline(in, tag);
        std::getline(in, state);
        return state;
    };
    const auto committed = header(argv[2]);
    bool rejected = false;
    try {
        trial(*engine, circuit);
    } catch (const std::runtime_error& error) {
        rejected = std::string(error.what()).starts_with("Integrated circuit balance failed: LA");
    }
    require(rejected, "Force an accepted-trial gate to reject unmatched hydraulic efflux");
    require(committed == header(argv[2]), "A rejected trial changed the coronary checkpoint state");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
