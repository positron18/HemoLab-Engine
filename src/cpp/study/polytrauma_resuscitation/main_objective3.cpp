/* Distributed under the Apache License, Version 2.0. See accompanying NOTICE file for details.*/
// main_objective3.cpp - DRIVER for Objective 3: Biological Variability via Sensitivity Analysis

#include "engine/PulseEngineThreadController.h"
#include "Objective3Config.h"
#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEEngineTracker.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/patient/actions/SEHemorrhage.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarAmountPerVolume.h"
#include "cdm/utils/FileUtils.h"
#include <sstream>

constexpr const char* OUTPUT_DIR = "./test_results/studies/polytrauma_resuscitation/objective3";
constexpr const char* INITIAL_STATE = "./states/StandardMale@0s.json";
constexpr double SIM_STEP_S = 30.0;
constexpr double MAX_TIME_S = 14400.0;

bool AdvanceTime(PhysiologyEngine& eng, double t_s = -1);

class Obj3Sim : public PulseEngineThreadController::Simulation {
public:
    Obj3Sim(const Objective3::eFASTSample& smp, const std::string& dir, Logger& log);
    bool Execute() override;
protected:
    void StopCheck() override;
private:
    void ConfigData();
    void ApplyParams();
    bool RunHem();
    bool Mon();
    
    Objective3::eFASTSample m_Smp;
    std::string m_Dir;
    double m_TDec = -1.0;
};

int main(int argc, char* argv[]) {
    if (!CreatePath(OUTPUT_DIR)) {
        std::cerr << "Cannot create: " << OUTPUT_DIR << std::endl;
        return 1;
    }
    
    PulseEngineThreadController ctrl(std::string(OUTPUT_DIR) + "/Objective3.log");
    ctrl.GetLogger()->LogToConsole(true);
    ctrl.GetLogger()->Info("==========================================");
    ctrl.GetLogger()->Info("OBJECTIVE 3: SENSITIVITY ANALYSIS (eFAST)");
    ctrl.GetLogger()->Info("==========================================");
    
    auto samples = Objective3::GenerateeFASTSamples();
    Objective3::SaveSampleManifest(samples, std::string(OUTPUT_DIR) + "/manifest.csv");
    
    ctrl.GetLogger()->Info("Generated " + std::to_string(samples.size()) + " eFAST samples");
    ctrl.GetLogger()->Info("Fixed injury: 40% total (20% + 20% bi-phasic)");
    
    std::vector<PulseEngineThreadController::Simulation*> sims;
    for (const auto& smp : samples) {
        sims.push_back(new Obj3Sim(smp, OUTPUT_DIR, *ctrl.GetLogger()));
    }
    
    ctrl.GetLogger()->Info("Starting " + std::to_string(sims.size()) + " simulations...");
    ctrl.Run(sims);
    ctrl.GetLogger()->Info("Complete. Post-process CSVs to compute Sobol indices.");
    return 0;
}

bool AdvanceTime(PhysiologyEngine& eng, double t_s) {
    if (t_s <= 0) {
        if (!eng.AdvanceModelTime()) return false;
        eng.GetEngineTracker()->TrackData(eng.GetSimulationTime(TimeUnit::s));
    } else {
        double dT = eng.GetTimeStep(TimeUnit::s);
        for (int i = 0; i < static_cast<int>(t_s/dT); i++) {
            if (!eng.AdvanceModelTime()) return false;
            eng.GetEngineTracker()->TrackData(eng.GetSimulationTime(TimeUnit::s));
        }
    }
    return true;
}

Obj3Sim::Obj3Sim(const Objective3::eFASTSample& smp, const std::string& dir, Logger& log)
    : PulseEngineThreadController::Simulation(log), m_Smp(smp), m_Dir(dir) {
    m_BaseName = "Obj3_Sample" + std::to_string(smp.sample_id);
}

bool Obj3Sim::Execute() {
    m_csvFilename = m_Dir + "/" + m_BaseName + ".csv";
    m_logFilename = m_Dir + "/" + m_BaseName + ".log";
    m_Pulse = CreatePulseEngine();
    m_Pulse->GetLogger()->LogToConsole(false);
    m_Pulse->GetLogger()->SetLogFile(m_logFilename);
    
    if (!m_Pulse->SerializeFromFile(INITIAL_STATE)) return false;
    ApplyParams();
    ConfigData();
    AdvanceTime(*m_Pulse);
    if (!m_Pulse->SerializeFromFile(INITIAL_STATE)) return false;
    ApplyParams();
    m_Pulse->AdvanceModelTime();
    
    if (!RunHem()) return false;
    if (!Mon()) return false;
    return true;
}

void Obj3Sim::StopCheck() {
    if (m_Pulse->GetEventManager().IsEventActive(eEvent::CardiovascularCollapse) ||
        m_Pulse->GetEventManager().IsEventActive(eEvent::IrreversibleState)) {
        m_StopRequested = true;
    }
}

void Obj3Sim::ConfigData() {
    auto& drm = m_Pulse->GetEngineTracker()->GetDataRequestManager();
    drm.Clear();
    drm.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
    drm.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
    drm.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::L_Per_min);
    drm.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("CentralVenousPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("TotalHemorrhageRate", VolumePerTimeUnit::mL_Per_s);
    drm.CreatePhysiologyDataRequest("TotalHemorrhagedVolume", VolumeUnit::mL);
    drm.CreatePhysiologyDataRequest("OxygenSaturation");
    drm.CreatePhysiologyDataRequest("ArterialOxygenPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("ArterialCarbonDioxidePressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);
    drm.CreatePhysiologyDataRequest("HemoglobinContent", MassUnit::g);
    drm.CreatePhysiologyDataRequest("BloodPH");
    drm.CreatePhysiologyDataRequest("BaseExcess", AmountPerVolumeUnit::mEq_Per_L);
    drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Potassium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Sodium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Calcium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Chloride", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Glucose", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Lactate", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Bicarbonate", "Molarity", AmountPerVolumeUnit::mEq_Per_L);
    drm.SetResultsFilename(m_csvFilename);
}

void Obj3Sim::ApplyParams() {
    // TODO: Implement parameter modification using Pulse API
    // This requires accessing cardiovascular parameters and applying multipliers
    // Parameter multipliers are in m_Smp.parameter_values
    m_Pulse->GetLogger()->Warning("ApplyParams: TODO - requires Pulse API for parameter modification");
}

bool Obj3Sim::RunHem() {
    double bv0 = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
    double p1_ml = 0.20 * bv0;
    double p1_rate = p1_ml / 10.0;
    double p1_tgt = bv0 - p1_ml;
    
    SEHemorrhage hem;
    hem.SetCompartment(eHemorrhage_Compartment::VenaCava);
    hem.GetFlowRate().SetValue(p1_rate, VolumePerTimeUnit::mL_Per_min);
    if (!m_Pulse->ProcessAction(hem)) return false;
    
    double curr = bv0;
    while (curr > p1_tgt) {
        if (!AdvanceTime(*m_Pulse, SIM_STEP_S)) return false;
        curr = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        if (m_StopRequested) return true;
    }
    
    double p2_ml = 0.20 * bv0;
    double p2_rate = p2_ml / 30.0;
    double p2_tgt = curr - p2_ml;
    
    hem.GetFlowRate().SetValue(p2_rate, VolumePerTimeUnit::mL_Per_min);
    if (!m_Pulse->ProcessAction(hem)) return false;
    
    while (curr > p2_tgt) {
        if (!AdvanceTime(*m_Pulse, SIM_STEP_S)) return false;
        curr = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        if (m_StopRequested) return true;
    }
    
    hem.GetFlowRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_min);
    m_Pulse->ProcessAction(hem);
    return true;
}

bool Obj3Sim::Mon() {
    double t = m_Pulse->GetSimulationTime(TimeUnit::s);
    while (!m_StopRequested && t < MAX_TIME_S) {
        if (!AdvanceTime(*m_Pulse, SIM_STEP_S)) return false;
        t = m_Pulse->GetSimulationTime(TimeUnit::s);
        double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        if (map < 65.0 && m_TDec < 0) m_TDec = t;
        if (m_StopRequested) break;
        if (map < 20.0) { m_StopRequested = true; break; }
    }
    return true;
}
