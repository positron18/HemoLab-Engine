/* Distributed under the Apache License, Version 2.0. See accompanying NOTICE file for details.*/
// main_objective2.cpp - DRIVER for Objective 2: Injury Diversity Parameter Space Exploration

#include "engine/PulseEngineThreadController.h"
#include "Objective2Config.h"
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

constexpr const char* OUTPUT_DIR = "./test_results/studies/polytrauma_resuscitation/objective2";
constexpr const char* INITIAL_STATE = "./states/StandardMale@0s.json";
constexpr double SIM_STEP_S = 30.0;
constexpr double MAX_TIME_S = 14400.0;

class Obj2Sim : public PulseEngineThreadController::Simulation {
public:
    Obj2Sim(const Objective2::InjuryScenario& sc, const std::string& dir, Logger& log);
    bool Execute() override;
protected:
    void StopCheck() override;
private:
    void ConfigData();
    bool RunHem();
    bool RunPhase(const char* lbl, double rate, double vol);
    bool Mon();
    void Calc();
    void LogF();
    
    Objective2::InjuryScenario m_Sc;
    std::string m_Dir, m_Reason = "Unknown";
    double m_BV0=0, m_MAP0=90, m_HemT=0, m_OutT=0, m_TDec=-1, m_MAPmin=999, m_TMAPmin=0;
    double m_HRmax=0, m_THRmax=0, m_CR=0, m_DC=0, m_MAPf=0, m_HRf=0, m_COf=0, m_BVf=0;
    bool m_Surv=false;
};

int main(int argc, char* argv[]) {
    if (!CreatePath(OUTPUT_DIR)) {
        std::cerr << "Cannot create: " << OUTPUT_DIR << std::endl;
        return 1;
    }
    
    PulseEngineThreadController ctrl(std::string(OUTPUT_DIR) + "/Objective2.log");
    ctrl.GetLogger()->LogToConsole(true);
    ctrl.GetLogger()->Info("==========================================");
    ctrl.GetLogger()->Info("OBJECTIVE 2: INJURY DIVERSITY (LHS)");
    ctrl.GetLogger()->Info("==========================================");
    
    auto scenarios = Objective2::GenerateScenarios();
    Objective2::SaveScenarioManifest(scenarios, std::string(OUTPUT_DIR) + "/manifest.csv");
    
    int valid = 0;
    for (const auto& sc : scenarios) if (sc.is_valid) valid++;
    ctrl.GetLogger()->Info("Total: " + std::to_string(scenarios.size()) + " | Valid: " + std::to_string(valid));
    
    std::vector<PulseEngineThreadController::Simulation*> sims;
    for (const auto& sc : scenarios) {
        if (sc.is_valid) sims.push_back(new Obj2Sim(sc, OUTPUT_DIR, *ctrl.GetLogger()));
    }
    
    ctrl.GetLogger()->Info("Starting " + std::to_string(sims.size()) + " simulations...");
    ctrl.Run(sims);
    ctrl.GetLogger()->Info("Complete.");
    return 0;
}

Obj2Sim::Obj2Sim(const Objective2::InjuryScenario& sc, const std::string& dir, Logger& log)
    : PulseEngineThreadController::Simulation(log), m_Sc(sc), m_Dir(dir) {
    m_BaseName = "Obj2_" + sc.label;
}

bool Obj2Sim::Execute() {
    if (!m_Sc.is_valid) return false;
    m_csvFilename = m_Dir + "/" + m_BaseName + ".csv";
    m_logFilename = m_Dir + "/" + m_BaseName + ".log";
    m_Pulse = CreatePulseEngine();
    m_Pulse->GetLogger()->LogToConsole(false);
    m_Pulse->GetLogger()->SetLogFile(m_logFilename);
    std::stringstream ss;
    ss << "=== #" << m_Sc.scenario_id << " ===\\nTotal: " << (m_Sc.total_loss_pct*100) << "% | P1F: " << (m_Sc.phase1_fraction*100) << "%";
    m_Pulse->GetLogger()->Info(ss.str());
    if (!m_Pulse->SerializeFromFile(INITIAL_STATE)) return false;
    ConfigData();
    m_Pulse->AdvanceModelTime();
    m_Pulse->GetEngineTracker()->TrackData(m_Pulse->GetSimulationTime(TimeUnit::s));
    if (!m_Pulse->SerializeFromFile(INITIAL_STATE)) return false;
    m_Pulse->AdvanceModelTime();
    m_BV0 = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
    m_MAP0 = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
    if (!RunHem()) return false;
    if (!Mon()) return false;
    Calc();
    LogF();
    return true;
}

void Obj2Sim::StopCheck() {
    if (m_Pulse->GetEventManager().IsEventActive(eEvent::CardiovascularCollapse) ||
        m_Pulse->GetEventManager().IsEventActive(eEvent::IrreversibleState)) {
        m_StopRequested = true;
        m_Reason = "Collapse";
    }
}

void Obj2Sim::ConfigData() {
    auto& drm = m_Pulse->GetEngineTracker()->GetDataRequestManager();
    drm.Clear();
    drm.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
    drm.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
    drm.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::L_Per_min);
    drm.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("CentralVenousPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("OxygenSaturation");
    drm.CreatePhysiologyDataRequest("ArterialOxygenPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("ArterialCarbonDioxidePressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("HemoglobinContent", MassUnit::g);
    drm.CreatePhysiologyDataRequest("BloodPH");
    drm.CreatePhysiologyDataRequest("BaseExcess", AmountPerVolumeUnit::mEq_Per_L);

    //drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Potassium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    //drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Potassium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    //drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Sodium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    //drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Calcium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    //drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Chloride", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    //drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Glucose", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    //drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Lactate", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
    //drm.CreateLiquidCompartmentDataRequest(pulse::VascularCompartment::Aorta, "Bicarbonate", "Molarity", AmountPerVolumeUnit::mmol_Per_L);

    drm.SetResultsFilename(m_csvFilename);
}

bool Obj2Sim::RunHem() {
    if (!RunPhase("P1", m_Sc.phase1_rate_ml_min, m_Sc.phase1_loss_ml)) return false;
    if (!RunPhase("P2", m_Sc.phase2_rate_ml_min, m_Sc.phase2_loss_ml)) return false;
    SEHemorrhage stop;
    stop.SetCompartment(eHemorrhage_Compartment::VenaCava);
    stop.GetFlowRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_min);
    m_Pulse->ProcessAction(stop);
    m_HemT = m_Pulse->GetSimulationTime(TimeUnit::s);
    return true;
}

bool Obj2Sim::RunPhase(const char* lbl, double rate, double vol) {
    double curr = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
    double tgt = curr - vol;
    SEHemorrhage hem;
    hem.SetCompartment(eHemorrhage_Compartment::VenaCava);
    hem.GetFlowRate().SetValue(rate, VolumePerTimeUnit::mL_Per_min);
    if (!m_Pulse->ProcessAction(hem)) return false;
    while (curr > tgt) {
        if (!AdvanceAndTrackTime_s(SIM_STEP_S)) return false;
        curr = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
        if (map < 65.0 && m_TDec < 0) m_TDec = m_Pulse->GetSimulationTime(TimeUnit::s);
        if (map < m_MAPmin) { m_MAPmin = map; m_TMAPmin = m_Pulse->GetSimulationTime(TimeUnit::s); }
        if (hr > m_HRmax) { m_HRmax = hr; m_THRmax = m_Pulse->GetSimulationTime(TimeUnit::s); }
        if (m_StopRequested) { m_OutT = m_Pulse->GetSimulationTime(TimeUnit::s); return true; }
    }
    return true;
}

bool Obj2Sim::Mon() {
    double t = m_HemT;
    while (!m_StopRequested && t < MAX_TIME_S) {
        if (!AdvanceAndTrackTime_s(SIM_STEP_S)) return false;
        t = m_Pulse->GetSimulationTime(TimeUnit::s);
        double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
        if (map < 65.0 && m_TDec < 0) m_TDec = t;
        if (map < m_MAPmin) { m_MAPmin = map; m_TMAPmin = t; }
        if (hr > m_HRmax) { m_HRmax = hr; m_THRmax = t; }
        if (m_StopRequested) { m_OutT = t; break; }
        if (map < 20.0 || hr < 20.0) { m_Reason = "Severe"; m_OutT = t; m_StopRequested = true; break; }
    }
    if (t >= MAX_TIME_S) { m_Reason = "Survived"; m_OutT = t; }
    return true;
}

void Obj2Sim::Calc() {
    m_Surv = (m_MAPmin > 50.0);
    m_CR = ((m_MAP0 - m_MAPmin) / m_MAP0) * 100.0;
    m_DC = (m_TDec > 0) ? (m_TDec/60.0) : (m_OutT/60.0);
    m_MAPf = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
    m_HRf = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
    m_COf = m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min);
    m_BVf = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
}

void Obj2Sim::LogF() {
    std::stringstream ss;
    ss << "\\n=== FINAL ===\\nOutcome: " << m_Reason << "\\nTime: " << (m_OutT/60.0) << " min\\n"
       << "Survived: " << (m_Surv?"Yes":"No") << "\\nDecomp: " << (m_TDec>0?std::to_string(m_TDec/60.0):"Never") << " min\\n"
       << "NadirMAP: " << m_MAPmin << " mmHg\\nPeakHR: " << m_HRmax << " bpm\\n"
       << "CompReserve: " << m_CR << "%\\nFinal: MAP=" << m_MAPf << " HR=" << m_HRf << "\\n============";
    m_Pulse->GetLogger()->Info(ss.str());
    m_Status.Info(ss.str());
}
