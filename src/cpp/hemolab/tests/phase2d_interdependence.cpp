#include "hemolab/cardiac_mechanics/BiventricularInterdependence.h"
#include "hemolab/cardiac_mechanics/PulseBiventricular.h"
#include "hemolab/cardiac_mechanics/Ventricle.h"

#include "engine/PulseEngine.h"
#include "engine/common/Engine.h"
#include "engine/common/controller/Controller.h"
#include "cdm/circuit/fluid/SEFluidCircuit.h"
#include "cdm/patient/actions/SEPericardialEffusion.h"
#include "cdm/properties/SEScalarVolumePerTime.h"

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace hemolab::cardiac;

namespace {

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

CouplingMode parse_coupling(const std::string& name)
{
    if (name == "Uncoupled")
        return CouplingMode::Uncoupled;
    if (name == "SeptumOnly")
        return CouplingMode::SeptumOnly;
    if (name == "SeptumAndPericardium")
        return CouplingMode::SeptumAndPericardium;
    if (name == "PericardiumOnly")
        return CouplingMode::PericardiumOnly;
    throw std::invalid_argument("Unknown CouplingMode: " + name);
}

void test_unit()
{
    const auto lv = default_lv_parameters();
    const auto rv = default_rv_parameters();

    // Verify all 4 modes across diastole, peak systole, leftward bowing (RV overload), and effusion.
    for (CouplingMode mode : {CouplingMode::Uncoupled, CouplingMode::PericardiumOnly,
                              CouplingMode::SeptumOnly, CouplingMode::SeptumAndPericardium}) {
        BiventricularMechanics mech(lv, rv, mode);
        const std::array<std::array<double, 4>, 4> cases{{
            {0.80, 125.0, 130.0, 0.0},
            {0.21, 80.0, 90.0, 0.0},
            {0.80, 75.0, 165.0, 20.0},  // RV overload causing leftward septal shift (v_spt < v0_spt)
            {0.18, 95.0, 115.0, 50.0}
        }};
        for (const auto& c : cases) {
            const double ph = c[0], v_lv = c[1], v_rv = c[2], v_eff = c[3];
            const auto ev = mech.evaluate(ph, v_lv, v_rv, v_eff, 1.0, 0.7);
            require(std::abs(ev.septal_residual_mmHg) < 1e-12, "Septal equilibrium residual >= 1e-12");
            require(ev.v_lvf_mL > 0.0 && ev.v_rvf_mL > 0.0, "Positive free-wall volumes required");
            require(std::abs((ev.v_lvf_mL + ev.v_rvf_mL) - (v_lv + v_rv)) < 1e-12, "Total cavity sum violated");
            require(ev.e_lv_branch > 0.0 && ev.e_rv_branch > 0.0, "Y-network branch elastances must be > 0");
            if (mode != CouplingMode::Uncoupled)
                require(ev.e_shared > 0.0, "Coupled Y-network shared elastance must be > 0");

            constexpr double h = 1e-5;
            const auto lv_p = mech.evaluate(ph, v_lv + h, v_rv, v_eff, 1.0, 0.7, ev.v_spt_mL);
            const auto lv_m = mech.evaluate(ph, v_lv - h, v_rv, v_eff, 1.0, 0.7, ev.v_spt_mL);
            const auto rv_p = mech.evaluate(ph, v_lv, v_rv + h, v_eff, 1.0, 0.7, ev.v_spt_mL);
            const auto rv_m = mech.evaluate(ph, v_lv, v_rv - h, v_eff, 1.0, 0.7, ev.v_spt_mL);

            const double j_ll_fd = (lv_p.p_lv_rel_mmHg - lv_m.p_lv_rel_mmHg) / (2.0 * h);
            const double j_rl_fd = (lv_p.p_rv_rel_mmHg - lv_m.p_rv_rel_mmHg) / (2.0 * h);
            const double j_lr_fd = (rv_p.p_lv_rel_mmHg - rv_m.p_lv_rel_mmHg) / (2.0 * h);
            const double j_rr_fd = (rv_p.p_rv_rel_mmHg - rv_m.p_rv_rel_mmHg) / (2.0 * h);

            auto rel_ok = [](double a, double b) {
                return std::abs(a - b) <= 1e-6 * std::max(1.0, std::abs(a));
            };
            require(rel_ok(ev.j_ll, j_ll_fd), "Jacobian J_LL mismatch against centered FD");
            require(rel_ok(ev.j_rr, j_rr_fd), "Jacobian J_RR mismatch against centered FD");
            require(rel_ok(ev.j_lr, j_lr_fd), "Jacobian J_LR mismatch against centered FD");
            require(rel_ok(ev.j_lr, j_rl_fd), "Jacobian J_LR == J_RL symmetry violated");
        }
    }

    // Physical monotonicity: RV distension shifts septum leftward (V_spt drops) and elevates P_tm,LV;
    // effusion fluid raises P_pcd strictly monotonically.
    BiventricularMechanics coupled(lv, rv, CouplingMode::SeptumAndPericardium);
    const auto base = coupled.evaluate(0.80, 110.0, 110.0, 0.0);
    const auto rv_load = coupled.evaluate(0.80, 110.0, 175.0, 0.0);
    require(rv_load.v_spt_mL < base.v_spt_mL, "RV distension must shift septum leftward");
    require(rv_load.p_tm_lv_mmHg > base.p_tm_lv_mmHg, "Leftward septal shift must raise LV transmural pressure");
    require(rv_load.p_pcd_mmHg > base.p_pcd_mmHg, "Higher RV volume must raise shared pericardial pressure");

    const auto eff = coupled.evaluate(0.80, 110.0, 110.0, 40.0);
    require(eff.p_pcd_mmHg > base.p_pcd_mmHg, "Pericardial effusion must increase P_pcd");
    require(std::abs(eff.p_tm_lv_mmHg - base.p_tm_lv_mmHg) < 1e-12,
            "At fixed cavity volumes, uniform effusion raises P_pcd without altering free-wall P_tm");

    // Validation guards
    {
        auto bad_s = coupled.septum();
        bad_s.end_systolic_elastance_mmHg_per_mL = -1.0;
        bool threw = false;
        try { BiventricularMechanics m(lv, rv, CouplingMode::SeptumOnly, bad_s); }
        catch (const std::invalid_argument&) { threw = true; }
        require(threw, "Invalid septum parameters must throw");
    }
    {
        auto bad_p = coupled.pericardium();
        bad_p.stiffness_per_mL = 0.0;
        bool threw = false;
        try { BiventricularMechanics m(lv, rv, CouplingMode::SeptumAndPericardium, {}, bad_p); }
        catch (const std::invalid_argument&) { threw = true; }
        require(threw, "Invalid pericardium parameters must throw");
    }
    std::cout << "Phase 2D interdependent constitutive unit tests passed.\n";
}

void test_rollback(const char* checkpoint, const char* coupling_name,
                   const char* chamber_side, const char* before_path, const char* after_path)
{
    const std::string side = chamber_side;
    if (side != "LV" && side != "RV")
        throw std::invalid_argument("Rollback target must be LV or RV.");

    auto engine = CreatePulseEngine();
    engine->GetLogger()->LogToConsole(false);
    require(engine->SerializeFromFile(checkpoint), "Checkpoint load failed");

    BiventricularParameters params;
    params.coupling = parse_coupling(coupling_name);
    PulseBiventricular biv(*engine, CardiacMode::Biventricular, params);
    for (int j = 0; j < 20; ++j)
        require(engine->AdvanceModelTime(), "Integrated coupled startup failed");

    auto& manager = dynamic_cast<pulse::Engine&>(*engine).GetController().GetData().GetCircuits();
    auto& circuit = manager.GetActiveCardiovascularCircuit();
    const char* cavity_name = side == "LV" ? "LeftHeart1" : "RightHeart1";
    auto& missing_from_ledger = circuit.CreatePath(*circuit.GetNode(cavity_name),
        *circuit.GetNode("Ground"), "Test deliberate unmatched efflux");
    missing_from_ledger.GetNextFlowSource().SetValue(1.0, VolumePerTimeUnit::mL_Per_s);
    circuit.StateChange();

    SEFluidCircuitCalculator solver{VolumePerPressureUnit::mL_Per_mmHg, VolumePerTimeUnit::mL_Per_s,
        PressureTimeSquaredPerVolumeUnit::mmHg_s2_Per_mL, PressureUnit::mmHg, VolumeUnit::mL,
        PressureTimePerVolumeUnit::mmHg_s_Per_mL, engine->GetLogger()};
    auto write_snapshot = [&](const char* path) {
        std::string serialized;
        require(engine->SerializeToString(serialized, eSerializationFormat::JSON), "Could not serialize state");
        std::ofstream out(path);
        out << serialized;
        out.close();
        require(static_cast<bool>(out), "Could not write snapshot");
    };
    write_snapshot(before_path);
    bool rejected = false;
    try {
        PulseBiventricular::solve(circuit, solver, engine->GetTimeStep(TimeUnit::s), 0.2, 1.0, 1.0);
    } catch (const std::runtime_error& error) {
        rejected = std::string(error.what()).starts_with("Integrated circuit balance failed");
        if (!rejected)
            std::cerr << "Unexpected rejection: " << error.what() << '\n';
    }
    require(rejected, "Unmatched efflux was not rejected by coupled continuity check");
    write_snapshot(after_path);
    std::cout << "Phase 2D rollback test (" << coupling_name << ", " << side << ") passed.\n";
}

void test_checkpoint_roundtrip(const char* stock_checkpoint, const char* tmp_dir)
{
    namespace fs = std::filesystem;
    fs::create_directories(tmp_dir);

    for (CouplingMode coupling : {CouplingMode::Uncoupled, CouplingMode::SeptumOnly,
                                  CouplingMode::SeptumAndPericardium}) {
        auto engine = CreatePulseEngine();
        engine->GetLogger()->LogToConsole(false);
        require(engine->SerializeFromFile(stock_checkpoint), "Stock checkpoint load failed");

        BiventricularParameters params;
        params.coupling = coupling;
        params.lv.end_systolic_elastance_mmHg_per_mL = 2.15;
        params.rv.end_systolic_elastance_mmHg_per_mL = 0.58;
        params.septum.end_systolic_elastance_mmHg_per_mL = 45.0;
        params.pericardium.stiffness_per_mL = 0.032;
        auto owner = std::make_unique<PulseBiventricular>(*engine, CardiacMode::Biventricular, params);

        for (int k = 0; k < 40; ++k)
            require(engine->AdvanceModelTime(), "Pre-save step failed");

        const fs::path ckpt = fs::path(tmp_dir) / ("phase2d_" + std::to_string(static_cast<int>(coupling)) + ".ckpt");
        owner->save(ckpt);

        auto restored_engine = CreatePulseEngine();
        restored_engine->GetLogger()->LogToConsole(false);
        auto restored = PulseBiventricular::restore(*restored_engine, ckpt);
        require(restored->mode() == CardiacMode::Biventricular, "Restored mode mismatch");
        require(restored->coupling_mode() == coupling, "Restored coupling mismatch");
        require(restored->parameters().septum.end_systolic_elastance_mmHg_per_mL == 45.0,
                "Restored septum parameter mismatch");
        require(restored->parameters().pericardium.stiffness_per_mL == 0.032,
                "Restored pericardium parameter mismatch");

        auto& orig_ckt = dynamic_cast<pulse::Engine&>(*engine).GetController().GetData().GetCircuits().GetActiveCardiovascularCircuit();
        auto& rest_ckt = dynamic_cast<pulse::Engine&>(*restored_engine).GetController().GetData().GetCircuits().GetActiveCardiovascularCircuit();
        for (int k = 0; k < 200; ++k) {
            require(engine->AdvanceModelTime(), "Original continuation failed");
            require(restored_engine->AdvanceModelTime(), "Restored continuation failed");
            const auto& d1 = owner->diagnostics();
            const auto& d2 = restored->diagnostics();
            require(std::abs(d1.v_spt_mL - d2.v_spt_mL) < 1e-12 &&
                    std::abs(d1.p_pcd_mmHg - d2.p_pcd_mmHg) < 1e-12,
                    "Restored coupled diagnostics diverged");
            for (const char* node : {"LeftHeart1", "RightHeart1", "Aorta1", "VenaCava1"}) {
                const double dp = std::abs(orig_ckt.GetNode(node)->GetPressure(PressureUnit::mmHg) -
                                           rest_ckt.GetNode(node)->GetPressure(PressureUnit::mmHg));
                const double dv = std::abs(orig_ckt.GetNode(node)->GetVolume(VolumeUnit::mL) -
                                           rest_ckt.GetNode(node)->GetVolume(VolumeUnit::mL));
                require(dp < 1e-12 && dv < 1e-12, "Restored trajectory diverged");
            }
        }
    }
    std::cout << "Phase 2D checkpoint roundtrip tests passed.\n";
}

void test_effusion_guard(const char* stock_checkpoint)
{
    auto engine = CreatePulseEngine();
    engine->GetLogger()->LogToConsole(false);
    require(engine->SerializeFromFile(stock_checkpoint), "Stock checkpoint load failed");

    BiventricularParameters params;
    params.coupling = CouplingMode::SeptumAndPericardium;
    PulseBiventricular owner(*engine, CardiacMode::Biventricular, params);
    const double dt = engine->GetTimeStep(TimeUnit::s);
    const long pre_steps = std::lround(2.0 / dt);
    for (long k = 0; k < pre_steps; ++k)
        require(engine->AdvanceModelTime(), "Baseline pre-effusion step failed");
    const double base_v_eff = owner.diagnostics().v_effusion_mL;
    const double base_p_pcd = owner.diagnostics().p_pcd_mmHg;

    SEPericardialEffusion eff;
    eff.GetEffusionRate().SetValue(0.8, VolumePerTimeUnit::mL_Per_s);
    require(engine->ProcessAction(eff), "Pericardial effusion action rejected");

    const auto& circuit = dynamic_cast<pulse::Engine&>(*engine).GetController().GetData().GetCircuits().GetActiveCardiovascularCircuit();
    const long eff_steps = std::lround(10.0 / dt);
    for (long k = 0; k < eff_steps; ++k) {
        require(engine->AdvanceModelTime(), "Effusion step failed");
        const double p_ext_lv = circuit.GetNode("LeftHeart3")->GetPressure(PressureUnit::mmHg);
        const double p_ext_rv = circuit.GetNode("RightHeart3")->GetPressure(PressureUnit::mmHg);
        const double s_ext_lv = circuit.GetPath("LeftHeart3ToGround")->GetPressureSource(PressureUnit::mmHg);
        const double s_ext_rv = circuit.GetPath("RightHeart3ToGround")->GetPressureSource(PressureUnit::mmHg);
        require(std::abs(p_ext_lv) < 1e-12 && std::abs(p_ext_rv) < 1e-12 &&
                std::abs(s_ext_lv) < 1e-12 && std::abs(s_ext_rv) < 1e-12,
                "Pulse native 0.4*P_pericardium pressure application was not suppressed");
    }
    const double end_v_eff = owner.diagnostics().v_effusion_mL;
    const double end_p_pcd = owner.diagnostics().p_pcd_mmHg;
    require(std::abs((end_v_eff - base_v_eff) - 8.0) < 1e-2,
            "Accumulated effusion volume did not match 0.8 mL/s * 10 s");
    require(end_p_pcd > base_p_pcd + 0.1, "HemoLab pericardial pressure did not rise under effusion");
    std::cout << "Phase 2D effusion double-counting guard test passed (delta_V_eff="
              << (end_v_eff - base_v_eff) << " mL, delta_P_pcd=" << (end_p_pcd - base_p_pcd) << " mmHg).\n";
}

} // namespace

int main(int argc, char** argv)
try {
    if (argc < 2)
        throw std::invalid_argument(
            "Usage: test_phase2d --unit | --rollback CKPT COUPLING LV|RV BEFORE AFTER | "
            "--checkpoint CKPT TMP_DIR | --effusion-guard CKPT");
    const std::string mode = argv[1];
    if (mode == "--unit" && argc == 2) {
        test_unit();
    } else if (mode == "--rollback" && argc == 7) {
        test_rollback(argv[2], argv[3], argv[4], argv[5], argv[6]);
    } else if (mode == "--checkpoint" && argc == 4) {
        test_checkpoint_roundtrip(argv[2], argv[3]);
    } else if (mode == "--effusion-guard" && argc == 3) {
        test_effusion_guard(argv[2]);
    } else {
        throw std::invalid_argument("Invalid arguments for test_phase2d.");
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
