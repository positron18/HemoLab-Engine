#pragma once

#include "ArterialMechanics.h"
#include "BiventricularInterdependence.h"
#include "CardiopulmonaryMechanics.h"
#include "CoronaryMechanics.h"
#include "Ventricle.h"
#include "PulseInventory.h"
#include "engine/PulseEngine.h"
#include "cdm/circuit/fluid/SEFluidCircuitCalculator.h"

#include <filesystem>
#include <memory>

class PhysiologyEngine;
class SEDataRequestManager;
class SEFluidCircuit;
class SEPatientConfiguration;

namespace hemolab::cardiac {

enum class CardiacMode { LVOnly = 1, Biventricular = 2, FourChamber = 3, Cardiopulmonary = 4, AdvancedVascular = 5, Coronary = 6 };

struct AtrialParameters {
    VentricleParameters wall;
    double onset_before_ventricular_cycle = 0.18;
    double contraction_fraction = 1.0;
};

[[nodiscard]] AtrialParameters default_atrial_parameters(bool left);

struct NativeVascularParameters {
    double systemic_resistance_scale = 1.0;
    double pulmonary_resistance_scale = 1.0;
    double venous_compliance_scale = 1.0;
};

struct BiventricularParameters {
    VentricleParameters lv = default_lv_parameters();
    VentricleParameters rv = default_rv_parameters();
    CouplingMode coupling = CouplingMode::Uncoupled;
    SeptumParameters septum{};
    PericardiumParameters pericardium{};
    AtrialParameters la = default_atrial_parameters(true);
    AtrialParameters ra = default_atrial_parameters(false);
    // Four-chamber envelope reference includes both atria.
    PericardiumParameters four_chamber_pericardium{250.0, 0.5003, 0.030};
    CardiopulmonaryParameters cardiopulmonary;
    ArterialParameters arterial;
    CoronaryParameters coronary;
    NativeVascularParameters native_vascular;
};

struct ChamberStep {
    bool active = false;
    double activation = 0;
    double inotropy_gain = 1;
    double law_error_mmHg = 0;
    double charge_error_mL = 0;
    double continuity_error_mL = 0;
};

struct BiventricularStep {
    RespiratoryMechanicalSample respiratory;
    ArterialSample arteries;
    CoronarySample coronary;
    int trials = 0;
    double phase = 0;
    ChamberStep lv;
    ChamberStep rv;
    ChamberStep la;
    ChamberStep ra;
    double p_tm_la_mmHg = 0;
    double p_tm_ra_mmHg = 0;
    double atrioventricular_envelope_charge_error_mL = 0;
    double circuit_storage_error_mL = 0;
    double pre_solve_storage_delta_mL = 0;
    double sodium_transport_delta_mg = 0;
    double hemoglobin_transport_delta_mg = 0;
    double oxygen_transport_delta_mmol = 0;
    double myocardial_oxygen_sink_residual_g = 0;
    double solve_wall_s = 0;
    CouplingMode coupling = CouplingMode::Uncoupled;
    double v_spt_mL = 0;
    double v_lvf_mL = 0;
    double v_rvf_mL = 0;
    double p_spt_mmHg = 0;
    double septal_residual_mmHg = 0;
    int septal_iterations = 0;
    double v_effusion_mL = 0;
    double v_pcd_mL = 0;
    double p_pcd_mmHg = 0;
    double p_ext_lv_mmHg = 0;
    double p_ext_rv_mmHg = 0;
    double p_tm_lv_mmHg = 0;
    double p_tm_rv_mmHg = 0;
    double shared_charge_error_mL = 0;
    double j_ll_mmHg_per_mL = 0;
    double j_rr_mmHg_per_mL = 0;
    double j_lr_mmHg_per_mL = 0;
};

// Attach to a stabilized stock circuit or bind to a loaded integrated checkpoint.
// The engine must outlive the attachment and must be stepped on the owner thread.
class PulseBiventricular {
public:
    explicit PulseBiventricular(PhysiologyEngine& engine,
                                CardiacMode mode = CardiacMode::Biventricular,
                                BiventricularParameters parameters = {});
    ~PulseBiventricular();
    PulseBiventricular(const PulseBiventricular&) = delete;
    PulseBiventricular& operator=(const PulseBiventricular&) = delete;

    [[nodiscard]] CardiacMode mode() const;
    [[nodiscard]] CouplingMode coupling_mode() const;
    [[nodiscard]] const BiventricularStep& diagnostics() const;
    [[nodiscard]] const BiventricularParameters& parameters() const;
    void set_lv_parameters(VentricleParameters parameters);
    void set_rv_parameters(VentricleParameters parameters);
    void set_cardiopulmonary_parameters(CardiopulmonaryParameters parameters);
    void set_native_vascular_parameters(NativeVascularParameters parameters);
    void set_arterial_parameters(ArterialParameters parameters);
    void set_coronary_parameters(CoronaryParameters parameters);
    void set_atrial_parameters(bool left, AtrialParameters parameters);
    void set_septum_parameters(SeptumParameters parameters);
    void set_pericardium_parameters(PericardiumParameters parameters);
    void save(const std::filesystem::path& file) const;
    [[nodiscard]] static std::unique_ptr<PulseBiventricular> restore(PhysiologyEngine& engine,
                                                                      const std::filesystem::path& file);
    [[nodiscard]] static std::unique_ptr<PulseBiventricular> initialize_fresh(
        PhysiologyEngine& engine,
        const SEPatientConfiguration& patient_configuration,
        CardiacMode mode = CardiacMode::Coronary,
        BiventricularParameters parameters = {},
        const SEDataRequestManager* drMgr = nullptr);

    static bool attached(const SEFluidCircuit& circuit);
    static bool owns_lv(const SEFluidCircuit& circuit);
    static bool owns_rv(const SEFluidCircuit& circuit);
    static double systemic_resistance_scale(const SEFluidCircuit& circuit);
    static double pulmonary_resistance_scale(const SEFluidCircuit& circuit);
    static double venous_compliance_scale(const SEFluidCircuit& circuit);
    static double native_pulmonary_resistance(const SEFluidCircuit& circuit, const SEFluidCircuitPath& path);
    static void commit_cardiopulmonary_controls(const SEFluidCircuit& circuit);
    static bool owns_cardiopulmonary(const SEFluidCircuit& circuit);
    static bool owns_advanced_arteries(const SEFluidCircuit& circuit);
    static bool owns_myocardial_oxygen(const SEFluidCircuit& circuit);
    static void record_myocardial_oxygen_sink(const SEFluidCircuit& circuit, double residual_g);
    static double myocardial_oxygen_use_g(const SEFluidCircuit& circuit, double available_g, double dt_s);
    static bool owns_pericardium(const SEFluidCircuit& circuit);
    static void solve(SEFluidCircuit& circuit, SEFluidCircuitCalculator& calculator,
                      double dt_s, double phase,
                      double lv_inotropy_gain, double rv_inotropy_gain, bool arrested = false);
    static void record_transport(SEFluidCircuit& circuit, TracerInventory before, TracerInventory after);

private:
    struct Integration;
    PulseBiventricular(PhysiologyEngine& engine, CardiacMode mode,
                       BiventricularParameters parameters, bool restored);
    std::unique_ptr<Integration> integration_;
};

} // namespace hemolab::cardiac
