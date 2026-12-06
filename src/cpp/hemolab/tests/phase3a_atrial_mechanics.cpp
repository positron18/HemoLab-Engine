#include "hemolab/cardiac_mechanics/PulseBiventricular.h"
#include "engine/common/Engine.h"
#include "engine/common/controller/Controller.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace hemolab::cardiac;

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

int main(int argc, char** argv)
try {
    require(argc == 3 || argc == 5, "Provide the stock state and a checkpoint path, or a rollback snapshot pair.");
    auto engine = CreatePulseEngine();
    engine->GetLogger()->LogToConsole(false);
    require(engine->SerializeFromFile(argv[1]), "Stock checkpoint load failed");
    auto& data = dynamic_cast<pulse::Engine&>(*engine).GetController().GetData();
    auto& circuit = data.GetCircuits().GetActiveCardiovascularCircuit();
    auto& compartments = data.GetCompartments();
    const auto& unit = VolumeUnit::mL;
    auto volume = [&](const char* n) { return circuit.GetNode(n)->GetVolume(unit); };
    auto mixed = [&](const char* n) { return compartments.GetLiquidCompartment(n)->GetVolume(unit); };
    const auto& graph = compartments.GetActiveCardiovascularGraph();
    const auto initial_mass = inventory(graph);
    const double initial_lv = volume("LeftHeart1");
    const double initial_rv = volume("RightHeart1");
    const double initial_left = mixed("LeftHeart");
    const double initial_right = mixed("RightHeart");

    BiventricularParameters p;
    p.coupling = CouplingMode::SeptumAndPericardium;
    PulseBiventricular model(*engine, CardiacMode::FourChamber, p);
    require(volume("LeftHeart2") == 24 && volume("RightHeart2") == 24, "Missing atrial storage");
    require(std::abs(volume("LeftHeart1") + volume("LeftHeart2") - initial_lv) < 1e-12 &&
            std::abs(volume("RightHeart1") + volume("RightHeart2") - initial_rv) < 1e-12,
            "Attachment changed circulating volume");
    require(std::abs(mixed("LeftHeart") - initial_left) < 1e-12 &&
            std::abs(mixed("RightHeart") - initial_right) < 1e-12,
            "Native liquid mapping does not include atrial storage");
    const auto after_mass = inventory(graph);
    require(after_mass.sodium_mg == initial_mass.sodium_mg && after_mass.hemoglobin_mg == initial_mass.hemoglobin_mg,
            "Attachment changed native tracer inventory");

    bool atrial_contraction = false;
    for (int j = 0; j < 220; ++j) {
        require(engine->AdvanceModelTime(), "Four-chamber startup failed");
        const auto& d = model.diagnostics();
        atrial_contraction |= d.la.activation > 0.9 && d.ra.activation > 0.9;
        const double total = volume("LeftHeart1") + volume("RightHeart1") + volume("LeftHeart2") +
            volume("RightHeart2") + d.v_effusion_mL;
        const auto& pc = p.four_chamber_pericardium;
        require(std::abs(total - d.v_pcd_mL) < 1e-10 &&
                std::abs(d.p_pcd_mmHg -
                    pc.pressure_scale_mmHg * std::expm1(pc.stiffness_per_mL * (total - pc.reference_volume_mL))) < 1e-10,
                "Four-chamber envelope reference mismatch");
        require(std::abs(d.la.continuity_error_mL) < 1e-8 &&
                std::abs(d.ra.continuity_error_mL) < 1e-8, "Atrial continuity");
        require(std::abs(d.sodium_transport_delta_mg) < 1e-7 &&
                std::abs(d.hemoglobin_transport_delta_mg) < 1e-5, "Native graph advection is not conservative");
    }
    require(atrial_contraction, "No coordinated atrial activation");

    if (argc == 5) {
        require(std::string(argv[2]) == "--rollback", "Unknown test mode");
        auto& missing = circuit.CreatePath(*circuit.GetNode("LeftHeart2"), *circuit.GetNode("Ground"),
                                           "Test unmatched atrial efflux");
        missing.GetNextFlowSource().SetValue(1.0, VolumePerTimeUnit::mL_Per_s);
        circuit.StateChange();
        auto snapshot = [&](const char* path) {
            std::string blob;
            require(engine->SerializeToString(blob, eSerializationFormat::JSON), "Snapshot serialization failed");
            std::ofstream out(path);
            out << blob;
            out.close();
            require(static_cast<bool>(out), "Snapshot write failed");
        };
        SEFluidCircuitCalculator calculator{VolumePerPressureUnit::mL_Per_mmHg, VolumePerTimeUnit::mL_Per_s,
            PressureTimeSquaredPerVolumeUnit::mmHg_s2_Per_mL, PressureUnit::mmHg, unit,
            PressureTimePerVolumeUnit::mmHg_s_Per_mL, engine->GetLogger()};
        snapshot(argv[3]);
        bool rejected = false;
        try {
            PulseBiventricular::solve(circuit, calculator, engine->GetTimeStep(TimeUnit::s), .88, 1, 1);
        } catch (const std::runtime_error& error) {
            rejected = std::string(error.what()).starts_with("Integrated circuit balance failed: LA");
        }
        require(rejected, "Unmatched atrial efflux was not rejected by the atrial ledger");
        snapshot(argv[4]);
        return 0;
    }

    auto atrium = p.la;
    atrium.contraction_fraction = 0;
    model.set_atrial_parameters(true, atrium);
    model.save(argv[2]);
    auto restored_engine = CreatePulseEngine();
    restored_engine->GetLogger()->LogToConsole(false);
    auto restored = PulseBiventricular::restore(*restored_engine, argv[2]);
    std::filesystem::remove(argv[2]);
    require(restored->mode() == CardiacMode::FourChamber &&
            restored->parameters().la.contraction_fraction == 0, "Atrial checkpoint parameters changed");
    for (int j = 0; j < 120; ++j) {
        require(engine->AdvanceModelTime() && restored_engine->AdvanceModelTime(), "Checkpoint continuation failed");
        const auto& a = model.diagnostics();
        const auto& b = restored->diagnostics();
        require(a.la.activation == 0 && b.la.activation == 0 && a.phase == b.phase &&
                std::abs(a.p_tm_la_mmHg - b.p_tm_la_mmHg) < 1e-8 &&
                std::abs(a.p_tm_ra_mmHg - b.p_tm_ra_mmHg) < 1e-8 &&
                std::abs(a.p_pcd_mmHg - b.p_pcd_mmHg) < 1e-8, "Checkpoint changed atrial or envelope dynamics");
    }
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
