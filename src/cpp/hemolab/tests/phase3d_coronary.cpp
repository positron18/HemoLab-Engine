#include "hemolab/cardiac_mechanics/PulseBiventricular.h"
#include "engine/common/Engine.h"
#include "engine/common/controller/Controller.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"

#include <array>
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
}

int main(int argc, char** argv)
try {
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
            near(a.inflow_mL_s, b.inflow_mL_s, 1e-7, "Coronary restart flow");
            near(a.volume_mL, b.volume_mL, 1e-7, "Coronary restart volume");
            near(a.demand_mL_s, b.demand_mL_s, 1e-9, "Coronary restart demand");
            const double oxygen_difference = std::abs(a.consumed_mL_s - b.consumed_mL_s);
            if (step == 0)
                near(oxygen_difference, 0, 1e-10, "First accepted restart oxygen command");
            max_oxygen_difference = std::max(max_oxygen_difference, oxygen_difference);
        }
    }
    std::cout << "Maximum restarted oxygen use difference mL/s, " << max_oxygen_difference << '\n';
    require(max_oxygen_difference < 1e-4, "Recovered oxygen trajectory diverged beyond native gas replay envelope");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
