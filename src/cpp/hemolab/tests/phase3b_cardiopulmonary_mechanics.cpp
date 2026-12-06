#include "hemolab/cardiac_mechanics/PulseBiventricular.h"
#include "engine/common/Engine.h"
#include "engine/common/controller/Controller.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/compartment/fluid/SELiquidCompartmentLink.h"
#include "cdm/patient/actions/SERespiratoryMechanicsConfiguration.h"
#include "cdm/patient/actions/SEHemorrhage.h"
#include "cdm/system/physiology/SERespiratoryMechanics.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/system/equipment/mechanical_ventilator/actions/SEMechanicalVentilatorPressureControl.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace hemolab::cardiac;

namespace {

const auto& pressure = PressureUnit::mmHg;
const auto& volume = VolumeUnit::mL;
const auto& flow = VolumePerTimeUnit::mL_Per_s;

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void near(double actual, double expected, double tolerance, const char* message)
{
    require(std::isfinite(actual) && std::abs(actual - expected) <= tolerance, message);
}

void verify_laws()
{
    auto q = [](double upstream, double downstream, double load) {
        return (upstream - downstream) * waterfall_conductance(upstream, downstream, load);
    };
    near(q(12, 8, 4), 4, 1e-14, "Patent regime");
    near(q(12, 2, 8), 4.6, 1e-14, "Partially collapsed regime");
    near(q(12, 2, 13), 1.0, 1e-14, "Residual lumen");
    near(q(2, 12, 8), -q(12, 2, 8), 1e-14, "Reverse gradient sign");
    near(q(112, 102, 108), q(12, 2, 8), 1e-14, "Common pressure shift");
    require(std::abs(q(12, 0, 8) - q(12, 4, 8)) < 0.1 * (q(12, 0, -1) - q(12, 4, -1)) + 1e-14,
            "Downstream pressure must have reduced influence below the waterfall");
    for (double x : {0.5, 1.0, 1.7}) {
        const auto f = pulmonary_volume_factors(x);
        near(f.extra_alveolar, 1 / x, 1e-14, "Extra-alveolar radial traction");
        near(f.alveolar, x * x, 1e-14, "Alveolar stretch");
    }
}

void write_snapshot(PhysiologyEngine& engine, const char* path)
{
    std::string blob;
    require(engine.SerializeToString(blob, eSerializationFormat::JSON), "Snapshot serialization failed");
    std::ofstream out(path);
    out << blob;
    out.close();
    require(static_cast<bool>(out), "Snapshot write failed");
}

} // namespace

int main(int argc, char** argv)
try {
    if (argc == 2 && std::string(argv[1]) == "--laws") {
        verify_laws();
        return 0;
    }
    require(argc == 3 || argc == 5, "Provide the stock state and a checkpoint path, or a rollback snapshot pair.");
    auto engine = CreatePulseEngine();
    engine->GetLogger()->LogToConsole(false);
    require(engine->SerializeFromFile(argv[1]), "Stock checkpoint load failed");
    auto& data = dynamic_cast<pulse::Engine&>(*engine).GetController().GetData();
    auto& circuit = data.GetCircuits().GetActiveCardiovascularCircuit();
    auto& compartments = data.GetCompartments();
    auto& cava = *compartments.GetLiquidCompartment("VenaCava");
    auto& venous_link = *compartments.GetLiquidLink("VenaCavaToRightHeart");
    const auto& graph = compartments.GetActiveCardiovascularGraph();
    const auto initial_mass = inventory(graph);
    const double initial_cava = cava.GetVolume(volume);

    BiventricularParameters p;
    p.coupling = CouplingMode::SeptumAndPericardium;
    PulseBiventricular model(*engine, CardiacMode::Cardiopulmonary, p);
    near(cava.GetVolume(volume), initial_cava, 1e-12, "Attachment changed mapped venous volume");
    require(venous_link.GetPath()->GetName() == "HemoLabThoracicVenaCavaToRightAtrium",
            "Native venous transport bypasses the intrathoracic segment");
    const auto after_mass = inventory(graph);
    require(after_mass.sodium_mg == initial_mass.sodium_mg && after_mass.hemoglobin_mg == initial_mass.hemoglobin_mg,
            "Attachment changed native tracer inventory");

    SERespiratoryMechanicsConfiguration effort;
    effort.SetAppliedRespiratoryCycle(eAppliedRespiratoryCycle::Instantaneous);
    effort.GetSettings().SetActive(eSwitch::On);
    effort.GetSettings().GetInspiratoryPeakPressure().SetValue(-8, PressureUnit::cmH2O);
    require(engine->ProcessAction(effort), "Native breathing action rejected");
    double lowest = 0, highest = -100;
    for (int step = 0; step < 450; ++step) {
        auto& lungs = data.GetCircuits().GetActiveRespiratoryCircuit();
        const double ambient = lungs.GetNode("Ambient")->GetPressure(pressure);
        const double pleural = 0.5 * (lungs.GetNode("LeftPleural")->GetPressure(pressure) +
                                    lungs.GetNode("RightPleural")->GetPressure(pressure)) - ambient;
        require(engine->AdvanceModelTime(), "Cardiopulmonary step failed");
        const auto& d = model.diagnostics();
        near(d.respiratory.mediastinal_mmHg, pleural, 1e-11, "Committed respiratory time level");
        near(d.p_ext_lv_mmHg, pleural, 1e-10, "Left cardiac external reference");
        near(d.p_ext_rv_mmHg, pleural, 1e-10, "Right cardiac external reference");
        for (auto c : {d.lv, d.rv, d.la, d.ra}) {
            near(c.law_error_mmHg, 0, 1e-8, "Chamber wall law");
            near(c.continuity_error_mL, 0, 1e-8, "Chamber continuity");
        }
        near(d.circuit_storage_error_mL, 0, 1e-7, "Circulation storage ledger");
        near(d.sodium_transport_delta_mg, 0, 1e-7, "Native sodium advection");
        near(d.hemoglobin_transport_delta_mg, 0, 1e-5, "Native hemoglobin advection");
        lowest = std::min(lowest, pleural);
        highest = std::max(highest, pleural);
    }
    require(highest - lowest > 0.3, "Did not exercise active pleural pressure transmission");

    if (argc == 5) {
        require(std::string(argv[2]) == "--rollback", "Unknown test mode");
        auto& missing = circuit.CreatePath(*circuit.GetNode("LeftHeart2"), *circuit.GetNode("Ground"),
                                           "Test unmatched atrial efflux");
        missing.GetNextFlowSource().SetValue(1.0, flow);
        circuit.StateChange();
        SEFluidCircuitCalculator calculator{VolumePerPressureUnit::mL_Per_mmHg, flow,
            PressureTimeSquaredPerVolumeUnit::mmHg_s2_Per_mL, pressure, volume,
            PressureTimePerVolumeUnit::mmHg_s_Per_mL, engine->GetLogger()};
        write_snapshot(*engine, argv[3]);
        bool rejected = false;
        try {
            PulseBiventricular::solve(circuit, calculator, engine->GetTimeStep(TimeUnit::s), .88, 1, 1);
        } catch (const std::runtime_error& error) {
            rejected = std::string(error.what()).starts_with("Integrated circuit balance failed: LA");
        }
        require(rejected, "Unmatched atrial efflux was not rejected by the atrial ledger");
        write_snapshot(*engine, argv[4]);
        return 0;
    }

    SEMechanicalVentilatorPressureControl ventilation;
    ventilation.SetConnection(eSwitch::On);
    ventilation.SetMode(eMechanicalVentilator_PressureControlMode::AssistedControl);
    ventilation.SetInspirationWaveform(eDriverWaveform::Square);
    ventilation.GetFractionInspiredOxygen().SetValue(0.21);
    ventilation.GetInspiratoryPeriod().SetValue(1.1, TimeUnit::s);
    ventilation.GetInspiratoryPressure().SetValue(15, PressureUnit::cmH2O);
    ventilation.GetPositiveEndExpiratoryPressure().SetValue(5, PressureUnit::cmH2O);
    ventilation.GetRespirationRate().SetValue(12, FrequencyUnit::Per_min);
    ventilation.GetInspirationPatientTriggerFlow().SetValue(1000, VolumePerTimeUnit::L_Per_min);
    require(engine->ProcessAction(ventilation), "Native ventilation action rejected");
    for (int step = 0; step < 1700; ++step)
        require(engine->AdvanceModelTime(), "Ventilator run-in failed");
    model.save(argv[2]);
    auto restored_engine = CreatePulseEngine();
    restored_engine->GetLogger()->LogToConsole(false);
    auto restored = PulseBiventricular::restore(*restored_engine, argv[2]);
    std::filesystem::remove(argv[2]);
    require(restored->mode() == CardiacMode::Cardiopulmonary, "Cardiopulmonary ownership lost across restart");
    for (int step = 0; step < 1150; ++step) {
        require(engine->AdvanceModelTime() && restored_engine->AdvanceModelTime(), "Checkpoint continuation failed");
        const auto& a = model.diagnostics();
        const auto& b = restored->diagnostics();
        near(a.phase, b.phase, 0, "Restart phase");
        near(a.p_pcd_mmHg, b.p_pcd_mmHg, 1e-8, "Restart pericardial constraint");
        near(a.p_tm_la_mmHg, b.p_tm_la_mmHg, 1e-8, "Restart atrial pressure");
        near(a.p_tm_lv_mmHg, b.p_tm_lv_mmHg, 1e-8, "Restart ventricular pressure");
        near(a.respiratory.mediastinal_mmHg, b.respiratory.mediastinal_mmHg, 1e-8, "Restart respiratory pressure");
    }

    auto& shifted = dynamic_cast<pulse::Engine&>(*restored_engine).GetController().GetData().GetCircuits();
    auto& shifted_cv = shifted.GetActiveCardiovascularCircuit();
    auto offset_pressures = [](SEFluidCircuit& network, double offset) {
        for (auto* node : network.GetNodes()) {
            if (node->HasPressure())
                IncrementOverride(node->GetPressure(), offset, pressure);
            if (node->HasNextPressure())
                IncrementOverride(node->GetNextPressure(), offset, pressure);
        }
    };
    offset_pressures(shifted_cv, 7.0);
    offset_pressures(shifted.GetActiveRespiratoryCircuit(), 13.0);

    auto isolated_step = [&](PhysiologyEngine& patient, SEFluidCircuit& cardiovascular) {
        SEFluidCircuitCalculator calculator{VolumePerPressureUnit::mL_Per_mmHg, flow,
            PressureTimeSquaredPerVolumeUnit::mmHg_s2_Per_mL, pressure, volume,
            PressureTimePerVolumeUnit::mmHg_s_Per_mL, patient.GetLogger()};
        PulseBiventricular::solve(cardiovascular, calculator, patient.GetTimeStep(TimeUnit::s), .88, 1, 1);
    };
    isolated_step(*engine, circuit);
    isolated_step(*restored_engine, shifted_cv);
    for (const char* name : {"LeftHeart1", "RightHeart1", "LeftHeart2", "RightHeart2", "HemoLabThoracicVenaCava"}) {
        const auto& a = *circuit.GetNode(name);
        const auto& b = *shifted_cv.GetNode(name);
        near(b.GetNextPressure(pressure) - a.GetNextPressure(pressure), 7.0, 1e-8, "Pressure gauge");
        near(a.GetNextVolume(volume), b.GetNextVolume(volume), 1e-8, "Gauge shift changed storage");
    }

    auto bleeding_engine = CreatePulseEngine();
    bleeding_engine->GetLogger()->LogToConsole(false);
    require(bleeding_engine->SerializeFromFile(argv[1]), "Hemorrhage fixture load failed");
    PulseBiventricular bleeding_model(*bleeding_engine, CardiacMode::Cardiopulmonary, p);
    for (int step = 0; step < 140; ++step)
        require(bleeding_engine->AdvanceModelTime(), "Hemorrhage run-in failed");
    SEHemorrhage hemorrhage;
    hemorrhage.SetCompartment(eHemorrhage_Compartment::VenaCava);
    hemorrhage.SetType(eHemorrhage_Type::External);
    hemorrhage.GetFlowRate().SetValue(8, flow);
    require(bleeding_engine->ProcessAction(hemorrhage), "Native caval hemorrhage rejected");
    require(bleeding_engine->AdvanceModelTime(), "Native caval hemorrhage step failed");
    auto& bleeding_circuit = dynamic_cast<pulse::Engine&>(*bleeding_engine).GetController().
        GetData().GetCircuits().GetActiveCardiovascularCircuit();
    require(bleeding_circuit.HasPath("VenaCava1Hemorrhage") &&
            !bleeding_circuit.HasPath("HemoLabThoracicVenaCavaHemorrhage"),
            "Native hemorrhage created duplicate hydraulic drains");
    near(bleeding_circuit.GetPath("VenaCava1Hemorrhage")->GetFlow(flow), 8, 1e-9, "Caval blood loss rate");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
