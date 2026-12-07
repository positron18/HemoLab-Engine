#include "hemolab/cardiac_mechanics/ParameterConfig.h"
#include "hemolab/cardiac_mechanics/PulseBiventricular.h"
#include "hemolab/cardiac_mechanics/PulseInventory.h"
#include "engine/PulseConfiguration.h"
#include "engine/common/Engine.h"
#include "engine/common/controller/Controller.h"
#include "cdm/compartment/fluid/SELiquidCompartment.h"
#include "cdm/engine/SEPatientConfiguration.h"
#include "cdm/engine/SETimedStabilization.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"

#include <cmath>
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

void near(double actual, double expected, double tolerance, const char* message)
{
    require(std::isfinite(actual) && std::abs(actual - expected) <= tolerance, message);
}

CalibrationConfig custom_test_config()
{
    CalibrationConfig cfg;
    cfg.mode = CardiacMode::Coronary;
    auto& p = cfg.parameters;
    p.coupling = CouplingMode::SeptumAndPericardium;
    p.lv.end_systolic_elastance_mmHg_per_mL = 2.55;
    p.lv.passive_scale_mmHg = 0.62;
    p.lv.passive_curvature_per_mL = 0.023;
    p.lv.passive_law = PassiveLaw::MatchedLinear;
    p.rv.end_systolic_elastance_mmHg_per_mL = 0.68;
    p.septum.end_systolic_elastance_mmHg_per_mL = 46.5;
    p.pericardium.reference_volume_mL = 210.0;
    p.four_chamber_pericardium.reference_volume_mL = 265.0;
    p.la.contraction_fraction = 0.92;
    p.ra.wall.end_systolic_elastance_mmHg_per_mL = 0.34;
    p.cardiopulmonary.collapse_weight = 0.28;
    p.cardiopulmonary.waterfall_leak = 0.08;
    p.cardiopulmonary.caval_compliance_mL_per_mmHg = 5.4;
    p.cardiopulmonary.caval_allocation_mL = 33.0;
    p.cardiopulmonary.extra_alveolar_exponent = 1.1;
    p.cardiopulmonary.alveolar_exponent = 1.9;
    p.arterial.systemic_stiffness = 1.08;
    p.arterial.pulmonary_stiffness = 0.94;
    p.arterial.dynamic_valves = true;
    p.arterial.aortic_valve_resistance = 0.011;
    p.arterial.dynamic_valve_open_resistance = {0.0022, 0.0021, 0.0031, 0.0029};
    p.arterial.dynamic_valve_opening_s = {0.0055, 0.0052, 0.0085, 0.0082};
    p.arterial.dynamic_valve_closing_s = {0.0022, 0.0021, 0.0032, 0.0031};
    p.arterial.dynamic_valve_gradient_scale_mmHg = 0.72;
    p.arterial.systemic_axial_resistance_scale = 0.85;
    p.arterial.abdominal_native_resistance_fraction = 0.42;
    p.arterial.pulmonary_native_resistance_fraction = 0.68;
    p.arterial.systemic_inertance_scale = 0.90;
    p.arterial.pulmonary_inertance_scale = 1.05;
    p.arterial.systemic_compliance_fractions = {0.19, 0.20, 0.26, 0.31, 0.04};
    p.arterial.pulmonary_trunk_compliance_fraction = 0.14;
    p.arterial.wall_nonlinearity_gain = 0.18;
    p.coronary.compression = true;
    p.coronary.autoregulation = true;
    p.coronary.energetics = true;
    p.coronary.contractility_feedback = false;
    p.coronary.lv_territory_fraction = 0.75;
    p.coronary.resistance_scale = 1.10;
    p.coronary.feeder_fraction = 0.24;
    p.coronary.minimum_tone = 0.24;
    p.coronary.maximum_tone = 2.6;
    p.coronary.compression_fraction = {0.78, 0.50};
    p.coronary.storage_compliance_mL_per_mmHg = 0.14;
    p.coronary.reference_perfusion_mmHg = 88.0;
    p.coronary.pva_o2_slope_mL_per_mmHg_mL = 1.70e-5;
    p.coronary.excitation_o2_per_beat_mL = {0.019, 0.0065};
    p.coronary.basal_o2_mL_per_s = {0.026, 0.011};
    p.coronary.demand_reference_mL_per_s = {0.23, 0.065};
    p.coronary.metabolic_demand_gain = 0.38;
    p.coronary.metabolic_extraction_gain = 0.82;
    p.coronary.extraction_setpoint = 0.64;
    p.coronary.max_metabolic_dilation = 0.78;
    p.coronary.max_extraction = 0.89;
    p.coronary.deficit_threshold = 0.09;
    p.coronary.max_contractility_reduction = 0.62;
    p.coronary.deficit_rise_tau_s = 3.2;
    p.coronary.deficit_recovery_tau_s = 11.5;
    p.native_vascular.systemic_resistance_scale = 1.07;
    p.native_vascular.pulmonary_resistance_scale = 0.96;
    p.native_vascular.venous_compliance_scale = 1.04;
    return cfg;
}

int run_config_roundtrip()
{
    const CalibrationConfig original = custom_test_config();
    const std::string json_a = serialize_calibration_config(original);
    const CalibrationConfig parsed = parse_calibration_config(json_a);
    const std::string json_b = serialize_calibration_config(parsed);
    require(json_a == json_b, "Canonical JSON config round-trip must be byte-identical");

    // Partial override must preserve unmodified Phase 3D defaults.
    const CalibrationConfig partial = parse_calibration_config(R"({
      "mode": "coronary",
      "parameters": {
        "coupling": "septum_and_pericardium",
        "lv": { "end_systolic_elastance_mmHg_per_mL": 2.1 },
        "native_vascular": { "systemic_resistance_scale": 1.12 }
      }
    })");
    near(partial.parameters.lv.end_systolic_elastance_mmHg_per_mL, 2.1, 1e-12, "Partial LV Ees");
    near(partial.parameters.rv.end_systolic_elastance_mmHg_per_mL, 0.60, 1e-12, "Default RV Ees preserved");
    near(partial.parameters.native_vascular.systemic_resistance_scale, 1.12, 1e-12, "Partial SVR scale");
    near(partial.parameters.native_vascular.venous_compliance_scale, 1.0, 1e-12, "Default venous scale preserved");

    auto must_throw = [](const char* bad_json, const char* msg) {
        bool threw = false;
        try {
            (void)parse_calibration_config(bad_json);
        } catch (const std::exception&) {
            threw = true;
        }
        require(threw, msg);
    };
    must_throw(R"({"mode":"coronary","unknown_key":1})", "Unknown top-level key must be rejected");
    must_throw(R"({"mode":"coronary","parameters":{"lv":{"made_up":1.0}}})", "Unknown nested key must be rejected");
    must_throw(R"({"mode":"coronary"} trailing)", "Trailing JSON garbage must be rejected");
    must_throw(R"({"mode":"coronary","parameters":{"arterial":{"systemic_compliance_fractions":[0.5,0.5]}}})",
               "Wrong array length must be rejected");
    must_throw(R"({"mode":"coronary","parameters":{"native_vascular":{"systemic_resistance_scale":-0.5}}})",
               "Non-positive resistance scale must be rejected");
    must_throw(R"({"mode":"coronary","parameters":{"lv":{"systolic_fraction":1.2}}})",
               "Out-of-range systolic fraction must be rejected");
    std::cout << "Config round-trip verified\n";
    return 0;
}

int run_v7_checkpoint(const char* state_path, const char* ckpt_path)
{
    auto engine = CreatePulseEngine();
    engine->GetLogger()->LogToConsole(false);
    require(engine->SerializeFromFile(state_path), "State load failed for v7 checkpoint test");
    const CalibrationConfig cfg = custom_test_config();
    PulseBiventricular model(*engine, cfg.mode, cfg.parameters);
    for (int i = 0; i < 60; ++i)
        require(engine->AdvanceModelTime(), "Pre-save step failed");
    model.save(ckpt_path);

    auto restored_engine = CreatePulseEngine();
    restored_engine->GetLogger()->LogToConsole(false);
    auto restored = PulseBiventricular::restore(*restored_engine, ckpt_path);
    require(restored->mode() == cfg.mode, "Restored CardiacMode mismatch");
    require(serialize_biventricular_parameters(restored->parameters()) ==
            serialize_biventricular_parameters(model.parameters()),
            "Restored v7 parameters did not match saved parameters");

    for (int i = 0; i < 60; ++i) {
        require(engine->AdvanceModelTime() && restored_engine->AdvanceModelTime(), "Post-restore step failed");
        const auto& a = model.diagnostics();
        const auto& b = restored->diagnostics();
        near(a.p_tm_lv_mmHg, b.p_tm_lv_mmHg, 1e-9, "v7 checkpoint LV transmural divergence");
        near(a.p_tm_rv_mmHg, b.p_tm_rv_mmHg, 1e-9, "v7 checkpoint RV transmural divergence");
        near(a.coronary[0].inflow_mL_s, b.coronary[0].inflow_mL_s, 1e-9, "v7 checkpoint LCA flow divergence");
        near(a.respiratory.vena_cava_conductance, b.respiratory.vena_cava_conductance, 1e-9,
             "v7 checkpoint IVC conductance divergence");
    }
    std::cout << "v7 checkpoint round-trip verified\n";
    return 0;
}

int run_fresh_init(const char* ckpt_path)
{
    auto engine = CreatePulseEngine();
    engine->GetLogger()->LogToConsole(false);
    PulseConfiguration pulse_cfg(engine->GetLogger());
    pulse_cfg.GetTimeStep().SetValue(0.005, TimeUnit::s);
    pulse_cfg.GetTimedStabilization().GetConvergenceCriteria("Resting").SetValue(45.0, TimeUnit::s);
    pulse_cfg.GetTimedStabilization().GetConvergenceCriteria("Feedback").SetValue(30.0, TimeUnit::s);
    require(engine->SetConfigurationOverride(&pulse_cfg), "PulseConfiguration override failed");

    SEPatientConfiguration patient_cfg(engine->GetLogger());
    patient_cfg.SetDataRoot(".");
    patient_cfg.SetPatientFile("patients/StandardMale.json");

    BiventricularParameters params;
    params.coupling = CouplingMode::SeptumAndPericardium;
    params.arterial.dynamic_valves = true;
    params.coronary.autoregulation = true;
    params.coronary.energetics = true;

    auto model = PulseBiventricular::initialize_fresh(*engine, patient_cfg, CardiacMode::Coronary, params);
    auto& data = dynamic_cast<pulse::Engine&>(*engine).GetController().GetData();
    auto& circuit = data.GetCircuits().GetActiveCardiovascularCircuit();
    require(PulseBiventricular::attached(circuit), "Fresh init must leave PulseBiventricular attached");
    require(PulseBiventricular::owns_lv(circuit) && PulseBiventricular::owns_rv(circuit),
            "Fresh init must own LV and RV");
    require(PulseBiventricular::owns_pericardium(circuit), "Fresh init must own pericardium");
    require(PulseBiventricular::owns_cardiopulmonary(circuit), "Fresh init must own cardiopulmonary");
    require(PulseBiventricular::owns_advanced_arteries(circuit), "Fresh init must own advanced arteries");
    require(PulseBiventricular::owns_myocardial_oxygen(circuit), "Fresh init must own myocardial oxygen");

    const double dt = engine->GetTimeStep(TimeUnit::s);
    const int steps = static_cast<int>(std::llround(6.0 / dt));
    const auto inv0 = inventory(data.GetCompartments().GetActiveCardiovascularGraph(), true);
    auto* aorta = data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::Aorta);
    auto* lv = data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::LeftHeart);
    auto* rv = data.GetCompartments().GetLiquidCompartment(pulse::VascularCompartment::RightHeart);
    require(aorta && lv && rv, "Required cardiovascular compartments missing");

    double lv_edv = 0.0, rv_edv = 0.0;
    for (int i = 0; i < steps; ++i) {
        require(engine->AdvanceModelTime(), "Fresh init post-stabilization step failed");
        const auto& d = model->diagnostics();
        near(d.circuit_storage_error_mL, 0.0, 1e-6, "Fresh init aggregate circuit storage error");
        near(d.sodium_transport_delta_mg, 0.0, 1e-6, "Fresh init sodium conservation error");
        near(d.hemoglobin_transport_delta_mg, 0.0, 1e-4, "Fresh init hemoglobin conservation error");
        near(d.oxygen_transport_delta_mmol, 0.0, 1e-7, "Fresh init oxygen advection error");
        lv_edv = std::max(lv_edv, lv->GetVolume(VolumeUnit::mL));
        rv_edv = std::max(rv_edv, rv->GetVolume(VolumeUnit::mL));
    }
    const auto& cv = data.GetCardiovascular();
    const double map = cv.GetMeanArterialPressure(PressureUnit::mmHg);
    const double co = cv.GetCardiacOutput(VolumePerTimeUnit::L_Per_min);
    const double hr = cv.GetHeartRate(FrequencyUnit::Per_min);
    require(map > 55.0 && map < 130.0, "Fresh init MAP outside physiological sanity bounds");
    require(co > 2.5 && co < 9.5, "Fresh init CO outside physiological sanity bounds");
    require(hr > 40.0 && hr < 120.0, "Fresh init HR outside physiological sanity bounds");
    require(lv_edv > 60.0 && rv_edv > 60.0, "Fresh init ventricular filling too small");
    const auto inv1 = inventory(data.GetCompartments().GetActiveCardiovascularGraph(), true);
    const double hb_diff_mg = std::abs(inv1.hemoglobin_mg - inv0.hemoglobin_mg);
    const double na_diff_mg = std::abs(inv1.sodium_mg - inv0.sodium_mg);
    std::cout << "Hb0=" << inv0.hemoglobin_mg << " Hb1=" << inv1.hemoglobin_mg << " dHb=" << hb_diff_mg
              << " Na0=" << inv0.sodium_mg << " Na1=" << inv1.sodium_mg << " dNa=" << na_diff_mg << '\n';
    require(hb_diff_mg <= std::max(1.0, 1e-5 * inv0.hemoglobin_mg),
            "Fresh init net intravascular hemoglobin drift exceeds tolerance");

    model->save(ckpt_path);
    auto restarted = CreatePulseEngine();
    restarted->GetLogger()->LogToConsole(false);
    auto restored = PulseBiventricular::restore(*restarted, ckpt_path);
    for (int i = 0; i < 40; ++i) {
        require(engine->AdvanceModelTime() && restarted->AdvanceModelTime(), "Fresh checkpoint replay failed");
        near(model->diagnostics().p_tm_lv_mmHg, restored->diagnostics().p_tm_lv_mmHg, 1e-9,
             "Fresh init checkpoint LV transmural divergence");
    }
    std::cout << "Fresh init verified: HR=" << hr << " MAP=" << map << " CO=" << co
              << " LV_EDV=" << lv_edv << " RV_EDV=" << rv_edv << '\n';
    return 0;
}

} // namespace

int main(int argc, char** argv)
try {
    if (argc == 2 && std::string(argv[1]) == "--config-roundtrip")
        return run_config_roundtrip();
    if (argc == 4 && std::string(argv[1]) == "--v7-checkpoint")
        return run_v7_checkpoint(argv[2], argv[3]);
    if (argc == 3 && std::string(argv[1]) == "--fresh-init")
        return run_fresh_init(argv[2]);
    std::cerr << "Invalid arguments\n";
    return 2;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
